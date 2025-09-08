#include <init.h>
#include <cpio.h>
#include <fs.h>
#include <video.h>
#include <string.h>
#include <devfs.h>
#include <elf.h>
#include <syscall.h>
#include <mmu.h>
#include <usermode.h>
#include <elf.h>
#include <msr.h>
#include <debug.h>
#include <modules.h>

static const char *init_script = "/init";

// Mount is done from userspace script; here we only ensure /dev nodes minimal
void init_stage_mount_from_userspace(void) {
        (void)init_script;
}

static void create_basic_dev_nodes(void) {
        devfs_add_chardev("console", 0020666);
        devfs_add_chardev("null", 0020666);
        devfs_add_chardev("zero", 0020666);
        devfs_add_chardev("random", 0020666);
}

static int run_shell(const char *cmdline) {
        (void)cmdline;
        kprintf("\n[init] exec /bin/sh (ELF)\n");
        elf_image_t img;
        // export for sys_brk
        elf_image_t *export_img = &img;
        extern elf_image_t current_image;
        // try several common locations (prefer busybox to show banner by default)
        const char *candidates[] = { "/bin/busybox", "bin/busybox", "/busybox", "busybox", "/bin/sh", "bin/sh", "/sbin/sh", "sbin/sh", NULL };
        const char *chosen = NULL;
        int ok = 0;
        for (int i = 0; candidates[i]; ++i) {
                if (elf64_load_from_initrd(candidates[i], &img) == 0) { ok = 1; chosen = candidates[i]; break; }
        }
        if (!ok) { kprintf("[init] shell not found in initrd\n"); return -1; }
        // switch to ring3 с корректной инициализацией стека argc/argv/envp/auxv
        // Map user stack high in canonical low half: 4MB (top-down to guarantee mapping of user_sp page)
        uint64_t user_sp = 0x00007fffffffe000ULL;
        uint64_t stack_size = 0x400000ULL; // 4 MiB
        uint64_t stack_start = (user_sp - (stack_size - 0x1000)) & ~0xFFFULL;
        if (mmu_map_alloc(stack_start, stack_size, PTE_W | PTE_U)) {
                kprintf("[init] failed to map user stack\n");
                return -1;
        }
        // Ensure the exact page containing user_sp is present (defensive)
        {
                uint64_t usp_page = user_sp & ~0xFFFULL;
                uint64_t pa = mmu_alloc_page();
                if (mmu_map(usp_page, pa, 0x1000, PTE_W | PTE_U)) {
                        kprintf("[init] failed to map user_sp page\n");
                        return -1;
                }
        }
        // Построить начальный стек по SysV ABI:
        // [low] argc, argv[0], NULL, envp=NULL, auxv=(AT_PAGESZ, AT_PHDR, AT_PHENT, AT_PHNUM, AT_ENTRY, AT_NULL) [high]
        const char *arg0 = "/bin/sh";
        const char *arg1 = NULL;
        if (chosen && strstr(chosen, "busybox") != NULL) {
                arg0 = "/bin/busybox"; // полный путь как в Linux
                arg1 = "--help";
        }
        size_t arg0_len = strlen(arg0) + 1;
        size_t arg1_len = arg1 ? (strlen(arg1) + 1) : 0;
        uint64_t sp = user_sp;
        // Все записи в память пользователя выполняем с включённым AC (SMAP)
        __asm__ __volatile__("stac" ::: "memory");
        // Положить строки аргументов (сначала arg1, потом arg0), затем env строки
        uint64_t arg1_user = 0;
        if (arg1) {
                sp -= arg1_len;
                arg1_user = sp;
                memcpy((void*)(uintptr_t)arg1_user, arg1, arg1_len);
        }
        sp -= arg0_len;
        uint64_t arg0_user = sp;
        memcpy((void*)(uintptr_t)arg0_user, arg0, arg0_len);
        // Минимальный env: PATH=/bin, TERM=linux
        const char *env1 = "PATH=/bin";
        const char *env2 = "TERM=linux";
        size_t env1_len = strlen(env1) + 1;
        size_t env2_len = strlen(env2) + 1;
        sp -= env2_len; uint64_t env2_user = sp; memcpy((void*)(uintptr_t)env2_user, env2, env2_len);
        sp -= env1_len; uint64_t env1_user = sp; memcpy((void*)(uintptr_t)env1_user, env1, env1_len);
        // Выравнивание до 16 байт
        sp &= ~0xFULL;
        // Auxv: расширенный набор как в solar (AT_PAGESZ, AT_PHDR, AT_PHENT, AT_PHNUM, AT_ENTRY,
        // AT_UID/EUID/GID/EGID, AT_SECURE, AT_CLKTCK, AT_RANDOM, AT_EXECFN)
        elf_image_t *imgp = &img;
        // Подготовим 16 байт для AT_RANDOM
        uint8_t rand16[16] = { 0x42,0x6f,0x6f,0x74,0x21,0x21,0x21,0x21,0xaa,0xbb,0xcc,0xdd,0x12,0x34,0x56,0x78 };
        sp -= 16; uint64_t at_random_ptr = sp; memcpy((void*)(uintptr_t)sp, rand16, 16);
        // AT_NULL (завершитель)
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = 0;             *(uint64_t*)(uintptr_t)sp = 0;
        // AT_EXECFN -> arg0 путь/имя (полный путь)
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = arg0_user;     *(uint64_t*)(uintptr_t)sp = 31;
        // AT_RANDOM -> указатель на 16 байт
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = at_random_ptr; *(uint64_t*)(uintptr_t)sp = 25;
        // AT_CLKTCK=100
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = 100;           *(uint64_t*)(uintptr_t)sp = 17;
        // AT_SECURE=0
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = 0;             *(uint64_t*)(uintptr_t)sp = 23;
        // AT_EGID/AT_GID/AT_EUID/AT_UID = 0
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = 0;             *(uint64_t*)(uintptr_t)sp = 14;
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = 0;             *(uint64_t*)(uintptr_t)sp = 13;
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = 0;             *(uint64_t*)(uintptr_t)sp = 12;
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = 0;             *(uint64_t*)(uintptr_t)sp = 11;
        // AT_ENTRY (для ET_DYN musl ожидает runtime entry = image_base + e_entry)
        {
                uint64_t at_entry = (uint64_t)(uintptr_t)imgp->entry;
                if (imgp->etype == ET_DYN && imgp->image_base)
                        at_entry = imgp->image_base + (uint64_t)(uintptr_t)imgp->entry;
                sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = at_entry; *(uint64_t*)(uintptr_t)sp = 9;
        }
        // AT_PHNUM
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = imgp->phnum;   *(uint64_t*)(uintptr_t)sp = 5;
        // AT_PHENT
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = imgp->phent_size; *(uint64_t*)(uintptr_t)sp = 4;
        // AT_PHDR: для ET_DYN это runtime адрес PHDR (image_base + оффсет до PHDR от p_vaddr)
        {
                uint64_t at_phdr = imgp->phdr_vaddr;
                if (imgp->etype == ET_DYN && imgp->image_base)
                        at_phdr = imgp->phdr_vaddr; // уже runtime vaddr из загрузчика
                sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = at_phdr; *(uint64_t*)(uintptr_t)sp = 3;
        }
        // AT_BASE: для статически слинкованного PIE должен быть 0
        {
                uint64_t at_base = 0;
                sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = at_base; *(uint64_t*)(uintptr_t)sp = 7; // AT_BASE=7
        }
        // AT_PAGESZ=4096
        sp -= 16; *(uint64_t*)(uintptr_t)(sp + 8) = 4096;          *(uint64_t*)(uintptr_t)sp = 6;
        // envp: NULL-terminated список указателей (env2, env1)
        sp -= 8;  *(uint64_t*)(uintptr_t)sp = 0;       // NULL
        sp -= 8;  *(uint64_t*)(uintptr_t)sp = env2_user;
        sp -= 8;  *(uint64_t*)(uintptr_t)sp = env1_user;
        // argv NULL-terminator
        sp -= 8;  *(uint64_t*)(uintptr_t)sp = 0;
        // argv[1] если есть
        if (arg1) { sp -= 8; *(uint64_t*)(uintptr_t)sp = arg1_user; }
        // argv[0]
        sp -= 8;  *(uint64_t*)(uintptr_t)sp = arg0_user;
        // argc
        sp -= 8;  *(uint64_t*)(uintptr_t)sp = (arg1 ? 2 : 1);
        user_sp = sp;
        __asm__ __volatile__("clac" ::: "memory");

        // Построить пользовательский трамплин, чтобы очистить RDX (=rtld_fini=0)
        const uint64_t tramp = 0x0000000000100000ULL; // вне областей ELF (текст ~0x0040xxxx)
        {
                uint64_t pa = mmu_alloc_page();
                if (mmu_map(tramp & ~0xFFFULL, pa, 0x1000, PTE_W | PTE_U | PTE_X)) {
                        kprintf("[init] failed to map trampoline page\n");
                        return -1;
                }
                uint8_t *code = (uint8_t*)(uintptr_t)tramp;
                __asm__ __volatile__("stac" ::: "memory");
                // xor edx,edx
                code[0] = 0x31; code[1] = 0xD2;
                // mov rax, imm64
                code[2] = 0x48; code[3] = 0xB8;
                uint64_t tgt = (uint64_t)(uintptr_t)img.entry;
                if (img.etype == ET_DYN && img.image_base)
                        tgt = img.image_base + (uint64_t)(uintptr_t)img.entry;
                for (int i = 0; i < 8; ++i) code[4+i] = (uint8_t)((tgt >> (8*i)) & 0xFF);
                // jmp rax
                code[12] = 0xFF; code[13] = 0xE0;
                __asm__ __volatile__("clac" ::: "memory");
        }
        // publish current image for sys_brk
        current_image = *export_img;
        // TLS/TCB как в solar: если у образа есть PT_TLS — развернуть tdata/tbss и сформировать TCB
        {
                const uint64_t tcb_size = 0x40;
                uint64_t tp = 0;
                if (img.tls_memsz) {
                        uint64_t tls_size = img.tls_memsz;
                        if (img.tls_align && (tls_size & (img.tls_align - 1)))
                                tls_size = (tls_size + img.tls_align - 1) & ~(img.tls_align - 1);
                        uint64_t total = tls_size + tcb_size;
                        // фиксированный базовый адрес для простоты
                        uint64_t tls_base = 0x00007fffff600000ULL;
                        // отмапить целиком
                        for (uint64_t off = 0; off < ((total + 0xFFFULL) & ~0xFFFULL); off += 0x1000) {
                                uint64_t pa = mmu_alloc_page();
                                if (mmu_map(tls_base + off, pa, 0x1000, PTE_U | PTE_W)) {
                                        kprintf("[init] failed to map TLS region\n");
                                        return -1;
                                }
                                mmu_mark_user_access(tls_base + off);
                        }
                        // нулим и копируем инициализированные данные
                        __asm__ __volatile__("stac" ::: "memory");
                        memset((void*)(uintptr_t)tls_base, 0, (size_t)tls_size);
                        if (img.tls_filesz && img.tls_offset + img.tls_filesz <= img.size) {
                                memcpy((void*)(uintptr_t)tls_base,
                                       (const void*)((const uint8_t*)img.base + img.tls_offset),
                                       (size_t)img.tls_filesz);
                        }
                        tp = tls_base + tls_size; // TP указывает на TCB (variant, совместимый с musl)
                        // минимальный TCB: self-pointer для совместимости
                        *(uint64_t*)(uintptr_t)(tp + 0x00) = tp;
                        *(uint64_t*)(uintptr_t)(tp + 0x10) = tp;
                        __asm__ __volatile__("clac" ::: "memory");
                        wrmsr(MSR_FS_BASE, tp);
                        qprintf("[init] TLS: base=%llx size=%llx align=%llx TP=%llx\n",
                                (unsigned long long)tls_base,
                                (unsigned long long)tls_size,
                                (unsigned long long)img.tls_align,
                                (unsigned long long)tp);
                }
        }
        extern void enter_usermode(uint64_t entry, uint64_t user_sp);
        kprintf("[init] entering usermode entry=0x%x usp=0x%x brk=0x%x\n", (uint64_t)(uintptr_t)img.entry, user_sp, img.brk_base);
        if (!img.entry) { kprintf("[init] ERROR: null entry, abort\n"); return -1; }
        enter_usermode(tramp, user_sp);
        return 0;
}

void init_parse_and_exec(void) {
        size_t size = 0;
        char *data = (char*)cpio_get_file("init", &size);
        if (!data || size == 0) {
                qprintf("[init] /init not in cpio index, trying to parse modules...\n");
                for (uint32_t i = 0; i < module_count; ++i) {
                        if (modules[i].size == 0) continue;
                        int n = cpio_parse((void*)(uintptr_t)modules[i].start_addr, modules[i].size);
                        if (n > 0) break;
                }
                data = (char*)cpio_get_file("init", &size);
        }
        if (!data || size == 0) {
                kprintf("[init] no /init found in initrd\n");
                run_shell(NULL);
                return;
        }
        // very simple shell: lines of commands
        kprintf("[init] parsing /init (%u bytes)\n", (unsigned)size);
        create_basic_dev_nodes();
        for (size_t i = 0; i < size; ) {
                size_t start = i;
                while (i < size && data[i] != '\n' && data[i] != '\r') i++;
                size_t len = i - start;
                while (i < size && (data[i] == '\n' || data[i] == '\r')) i++;
                if (len == 0) continue;
                // trim spaces
                while (len && (data[start] == ' ' || data[start] == '\t')) { start++; len--; }
                while (len && (data[start+len-1] == ' ' || data[start+len-1] == '\t')) len--;
                if (len == 0) continue;
                // comments
                if (data[start] == '#') continue;
                // recognize handful of commands: mount, mkdir, echo, exec, sh
                if (!memcmp(&data[start], "mount ", 6)) {
                        kprintf("[init] mount: %.*s\n", (int)len, &data[start]);
                } else if (!memcmp(&data[start], "mkdir ", 6)) {
                        kprintf("[init] mkdir: %.*s\n", (int)len, &data[start]);
                } else if (!memcmp(&data[start], "echo ", 5)) {
                        kprintf("%.*s\n", (int)(len-5), &data[start+5]);
                } else if (!memcmp(&data[start], "exec ", 5)) {
                        kprintf("[init] exec: %.*s\n", (int)len, &data[start]);
                        run_shell(NULL);
                        return;
                } else if (!memcmp(&data[start], "sh", 2)) {
                        run_shell(NULL);
                        return;
                } else {
                        kprintf("[init] unknown cmd: %.*s\n", (int)len, &data[start]);
                }
        }
        run_shell(NULL);
}

// Export current image for syscalls like brk
elf_image_t current_image;


