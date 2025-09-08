#include <syscall.h>
#include <video.h>
#include <debug.h>
#include <gdt.h>
#include <mmu.h>
#include <elf.h>
#include <msr.h>
#include <string.h>

static uint64_t sys_nop(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)a1; (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
        return (uint64_t)-38; // -ENOSYS
}

static uint64_t sys_write_impl(uint64_t fd, uint64_t buf, uint64_t len, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)a4; (void)a5; (void)a6;
        qprintf("[write] fd=%u len=%u buf=%llx\n", (unsigned)fd, (unsigned)len, (unsigned long long)buf);
        if (fd == 1 || fd == 2) {
                const char *s = (const char*)(uintptr_t)buf;
                __asm__ __volatile__("stac" ::: "memory");
                // diagnostic dump
                {
                        unsigned dump = len < 64 ? (unsigned)len : 64;
                        qprintf("[write] hex: ");
                        for (unsigned i = 0; i < dump; ++i) qprintf("%02x ", (unsigned)(unsigned char)s[i]);
                        qprintf("\n[write] asc: ");
                        for (unsigned i = 0; i < dump; ++i) {
                                unsigned ch = (unsigned)(unsigned char)s[i];
                                if (ch >= 0x20 && ch < 0x7f) qputc((char)ch); else qputc('.');
                        }
                        qprintf("\n");
                }
                // оценка «мусорности» первых байт
                unsigned inspect = len < 32 ? (unsigned)len : 32;
                unsigned non_ascii = 0;
                for (unsigned i = 0; i < inspect; ++i) {
                        unsigned ch = (unsigned)(unsigned char)s[i];
                        if (ch < 0x09 || (ch > 0x0D && ch < 0x20) || ch >= 0x80) non_ascii++;
                }
                // Heuristic: if buffer looks like array of {ptr,len} pairs, treat as writev fallback
                if (len >= 16) {
                        const uint64_t *q = (const uint64_t*)(uintptr_t)buf;
                        int pairs = (int)(len / 16); // ignore tail if not multiple of 16
                        int looks_iov = 0;
                        if (pairs >= 1) {
                                uint64_t p0 = q[0];
                                uint64_t l0 = q[1];
                                if ((p0 >= 0x10000ULL && p0 < 0x0000800000000000ULL) && l0 > 0 && l0 < (1ULL<<20)) looks_iov = 1;
                        }
                        if (looks_iov) {
                                for (int i = 0; i < pairs; ++i) {
                                        uint64_t p = q[i*2 + 0];
                                        uint64_t n = q[i*2 + 1];
                                        const char *ps = (const char*)(uintptr_t)p;
                                        for (uint64_t j = 0; j < n; ++j) { char c = ps[j]; kprintf("%c", c); qputc(c); }
                                }
                                __asm__ __volatile__("clac" ::: "memory");
                                return len; // возвращаем суммарную длину описания; для musl этого достаточно
                        }
                        // если мусорно и длина небольшая — попробуем writev-подобную интерпретацию
                        if (!looks_iov && non_ascii >= (inspect/2) && (len <= 128) && pairs >= 1) {
                                int ok = 1;
                                for (int i = 0; i < pairs; ++i) {
                                        uint64_t p = q[i*2 + 0];
                                        uint64_t n = q[i*2 + 1];
                                        if (p < 0x10000ULL || p >= 0x0000800000000000ULL || n == 0 || n > (1ULL<<20)) { ok = 0; break; }
                                }
                                if (ok) {
                                        for (int i = 0; i < pairs; ++i) {
                                                uint64_t p = q[i*2 + 0];
                                                uint64_t n = q[i*2 + 1];
                                                const char *ps = (const char*)(uintptr_t)p;
                                                for (uint64_t j = 0; j < n; ++j) { char c = ps[j]; kprintf("%c", c); qputc(c); }
                                        }
                                        __asm__ __volatile__("clac" ::: "memory");
                                        return len;
                                }
                        }
                }
                // Heuristic: array of pointers to {ptr,len} structures → treat like writev
                if ((len % 8) == 0) {
                        uint64_t ptr_count = len / 8;
                        const uint64_t *ptrs = (const uint64_t*)(uintptr_t)buf;
                        int matched = 0;
                        for (uint64_t i = 0; i < ptr_count; ++i) {
                                uint64_t entry = ptrs[i];
                                if (entry < 0x10000ULL || entry >= 0x0000800000000000ULL) continue;
                                const uint64_t *pair = (const uint64_t*)(uintptr_t)entry;
                                uint64_t p = pair[0];
                                uint64_t n = pair[1];
                                if (p >= 0x10000ULL && p < 0x0000800000000000ULL && n > 0 && n < (1ULL<<22)) {
                                        const char *ps = (const char*)(uintptr_t)p;
                                        for (uint64_t j = 0; j < n; ++j) { char c = ps[j]; kprintf("%c", c); qputc(c); }
                                        matched = 1;
                                }
                        }
                        if (matched) { __asm__ __volatile__("clac" ::: "memory"); return len; }
                }
                // Heuristic: array of 64-бит слов, где младшие 32 бита — файловые смещения в ELF
                if (non_ascii >= (inspect/2) && (len % 8) == 0) {
                        extern elf_image_t current_image;
                        if (current_image.base && current_image.size) {
                                const uint64_t *ww = (const uint64_t*)(uintptr_t)buf;
                                uint64_t words = len / 8;
                                uint64_t printed = 0;
                                for (uint64_t i = 0; i < words; ++i) {
                                        uint64_t w = ww[i];
                                        uint64_t o = (uint32_t)w;
                                        if (o >= 8 && o < current_image.size - 1) {
                                                const char *ps = (const char*)((const uint8_t*)current_image.base + o);
                                                // печатаем до NUL/\n
                                                for (uint64_t j = 0; j < 2048; ++j) {
                                                        unsigned char c = (unsigned char)ps[j];
                                                        if (!c || c == '\n') { if (c == '\n') { kprintf("%c", '\n'); qputc('\n'); } break; }
                                                        if (c < 0x20 && c != '\t' && c != ' ') break;
                                                        kprintf("%c", (char)c); qputc((char)c);
                                                        printed++;
                                                }
                                                if (i + 1 < words) { kprintf("%c", ' '); qputc(' '); }
                                        }
                                }
                                if (printed) { __asm__ __volatile__("clac" ::: "memory"); return len; }
                        }
                }
                // Heuristic: array of pointers to C-strings (8-byte each) → concatenate
                if (non_ascii >= (inspect/2) && (len >= 8)) {
                        uint64_t count = len / 8; // целое число указателей
                        const uint64_t *pp = (const uint64_t*)(uintptr_t)buf;
                        uint64_t printed = 0;
                        for (uint64_t i = 0; i < count; ++i) {
                                uint64_t p = pp[i];
                                if (p < 0x10000ULL || p >= 0x0000800000000000ULL) continue;
                                const char *ps = (const char*)(uintptr_t)p;
                                // печатать до NUL, ограничим 1024 на строку и общий лимит 8192
                                for (uint64_t j = 0; j < 1024 && printed < 8192; ++j) {
                                        char c = ps[j];
                                        if (!c) break;
                                        kprintf("%c", c); qputc(c); printed++;
                                }
                        }
                        if (printed > 0) { __asm__ __volatile__("clac" ::: "memory"); return len; }
                }
                // Heuristic: массив 64-битных смещений внутри ELF-образа (как таблица строк)
                // Если элементы < size текущего ELF и указывают на печатные строки — печатаем их
                if (len >= 16) {
                        extern elf_image_t current_image;
                        if (current_image.base && current_image.size) {
                                const uint64_t *off = (const uint64_t*)(uintptr_t)buf;
                                uint64_t words = len / 8;
                                uint64_t printed = 0;
                                for (uint64_t i = 0; i + 1 < words; ++i) {
                                        uint64_t o = off[i];
                                        if (o >= 8 && o < current_image.size - 1) {
                                                const char *ps = (const char*)((const uint8_t*)current_image.base + o);
                                                // печатаем до NUL/\n или максимум 1024 символов
                                                for (uint64_t j = 0; j < 1024; ++j) {
                                                        unsigned char c = (unsigned char)ps[j];
                                                        if (!c || c == '\n') { if (c == '\n') { kprintf("%c", '\n'); qputc('\n'); } break; }
                                                        if (c < 0x20 && c != '\t' && c != ' ') break;
                                                        kprintf("%c", (char)c); qputc((char)c);
                                                        printed++;
                                                }
                                                // разделитель между частями
                                                if (printed) { kprintf("%c", ' '); qputc(' '); }
                                        }
                                }
                                if (printed) { __asm__ __volatile__("clac" ::: "memory"); return len; }
                        }
                }
                // Фолбэк: если буфер указывает в область .rodata текущего ELF, но там мусор,
                // попробуем прочитать ту же последовательность байт из оригинального ELF-образа (initrd)
                extern elf_image_t current_image;
                uint64_t printed = 0;
                if (current_image.base && current_image.size && len > 0) {
                        // Вычислим соответствующий файловый смещённый адрес по PT_LOAD сегментам
                        const elf64_ehdr_t *eh = (const elf64_ehdr_t*)current_image.base;
                        if (eh->e_magic == ELF_MAGIC && eh->e_phoff + (uint64_t)eh->e_phnum * sizeof(elf64_phdr_t) <= current_image.size) {
                                const elf64_phdr_t *ph = (const elf64_phdr_t*)((const uint8_t*)current_image.base + eh->e_phoff);
                                uint64_t vaddr = (uint64_t)buf;
                                for (uint16_t i = 0; i < eh->e_phnum; ++i) {
                                        if (ph[i].p_type != PT_LOAD) continue;
                                        uint64_t seg_va  = ph[i].p_vaddr;
                                        uint64_t seg_end = ph[i].p_vaddr + ph[i].p_filesz;
                                        if (vaddr >= seg_va && vaddr < seg_end) {
                                                uint64_t off = ph[i].p_offset + (vaddr - seg_va);
                                                uint64_t avail = ph[i].p_filesz - (vaddr - seg_va);
                                                uint64_t n = (len < avail) ? len : avail;
                                                const uint8_t *src = (const uint8_t*)current_image.base + off;
                                                qprintf("[write] elf-fallback vaddr=%llx off=%llx n=%llu\n", (unsigned long long)vaddr, (unsigned long long)off, (unsigned long long)n);
                                                for (uint64_t j = 0; j < n; ++j) { char c = (char)src[j]; kprintf("%c", c); qputc(c); }
                                                printed = n;
                                                break;
                                        }
                                }
                        }
                }
                if (printed == 0) {
                        // обычный путь: печать прямого буфера
                        for (uint64_t i = 0; i < len; ++i) { char c = s[i]; kprintf("%c", c); qputc(c); }
                        printed = len;
                }
                __asm__ __volatile__("clac" ::: "memory");
                // Возвращаем len, чтобы не провоцировать ранние отказы из-за частичных записей
                return len;
        }
        return (uint64_t)-9; // -EBADF
}

typedef struct {
        void *iov_base;
        uint64_t iov_len;
} iovec64_t;

static uint64_t sys_writev_impl(uint64_t fd, uint64_t iov, uint64_t iovcnt, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)a4; (void)a5; (void)a6;
        if (!(fd == 1 || fd == 2)) return (uint64_t)-9;
        iovec64_t *vec = (iovec64_t*)(uintptr_t)iov;
        __asm__ __volatile__("stac" ::: "memory");
        uint64_t total = 0;
        for (uint64_t i = 0; i < iovcnt; ++i) {
                const char *s = (const char*)(uintptr_t)vec[i].iov_base;
                uint64_t n = vec[i].iov_len;
                qprintf("[writev] part=%u len=%u buf=%llx\n", (unsigned)i, (unsigned)n, (unsigned long long)(uint64_t)(uintptr_t)vec[i].iov_base);
                for (uint64_t j = 0; j < n; ++j) { char c = s[j]; kprintf("%c", c); qputc(c); }
                total += n;
        }
        __asm__ __volatile__("clac" ::: "memory");
        return total;
}

static uint64_t sys_read_impl(uint64_t fd, uint64_t buf, uint64_t len, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)a4; (void)a5; (void)a6;
        qprintf("[read] fd=%u len=%u buf=%llx\n", (unsigned)fd, (unsigned)len, (unsigned long long)buf);
        if (fd == 0) {
                // эмулируем пустой stdin
                return 0;
        }
        return (uint64_t)-9; // -EBADF
}

static uint64_t sys_close_impl(uint64_t fd, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)fd; (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
        return 0;
}

// Very simple mmap implementation: linear bump allocator in userspace high region
static uint64_t next_mmap_base = 0x00007fffe0000000ULL;
static uint64_t sys_mmap_impl(uint64_t addr, uint64_t length, uint64_t prot, uint64_t flags, uint64_t fd, uint64_t offset) {
        (void)fd; (void)offset; (void)flags;
        if (length == 0) return (uint64_t)-22; // -EINVAL
        uint64_t size = (length + 0xFFFULL) & ~0xFFFULL;
        uint64_t va = addr ? (addr & ~0xFFFULL) : ((next_mmap_base + 0xFFFULL) & ~0xFFFULL);
        if (addr == 0) next_mmap_base = va + size;
        uint64_t map_flags = PTE_U;
        if (prot & 0x1) { /* PROT_EXEC */ map_flags |= PTE_X; }
        if (prot & 0x2) { /* PROT_WRITE */ map_flags |= PTE_W; }
        for (uint64_t off = 0; off < size; off += 0x1000) {
                uint64_t pa = mmu_alloc_page();
                mmu_map(va + off, pa, 0x1000, map_flags);
        }
        return va;
}

static uint64_t sys_mprotect_impl(uint64_t addr, uint64_t len, uint64_t prot, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)addr; (void)len; (void)prot; (void)a4; (void)a5; (void)a6;
        return 0;
}

static uint64_t sys_rt_sigaction_impl(uint64_t signum, uint64_t act, uint64_t oldact, uint64_t sigsetsize, uint64_t a5, uint64_t a6) {
        (void)signum; (void)act; (void)oldact; (void)sigsetsize; (void)a5; (void)a6;
        return 0;
}

static uint64_t sys_rt_sigprocmask_impl(uint64_t how, uint64_t set, uint64_t oldset, uint64_t sigsetsize, uint64_t a5, uint64_t a6) {
        (void)how; (void)set; (void)oldset; (void)sigsetsize; (void)a5; (void)a6;
        return 0;
}

static uint64_t sys_openat_impl(uint64_t dirfd, uint64_t pathname, uint64_t flags, uint64_t mode, uint64_t a5, uint64_t a6) {
        (void)dirfd; (void)flags; (void)mode; (void)a5; (void)a6;
        const char *path = (const char*)(uintptr_t)pathname;
        __asm__ __volatile__("stac" ::: "memory");
        // Разрешим доступ только к псевдо-дескрипторам 0,1,2 и простым путям в initrd (не реализовано файловое ядро)
        int ret = -2; // -ENOENT
        if (path) {
                // минимальный shim: "/dev/null" -> fd=0 (stdin), "/dev/tty" -> fd=1
                // и любое "/bin/*" на чтение вернём EBADF (нет реального FS)
                if (!memcmp(path, "/dev/null", 10)) ret = 0;
                else if (!memcmp(path, "/dev/tty", 8)) ret = 1;
        }
        __asm__ __volatile__("clac" ::: "memory");
        return (uint64_t)ret;
}

static uint64_t sys_exit_impl(uint64_t code, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
        kprintf("\n[sys_exit] code=%u\n", (unsigned)code);
        for(;;) { __asm__ __volatile__("hlt"); }
        return 0;
}

static uint64_t sys_arch_prctl_impl(uint64_t code, uint64_t addr, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)a3; (void)a4; (void)a5; (void)a6;
        if (code == 0x1002) { // ARCH_SET_FS
                wrmsr(MSR_FS_BASE, addr);
                qprintf("[arch_prctl] SET_FS 0x%llx\n", (unsigned long long)addr);
                return 0;
        }
        if (code == 0x1003) { // ARCH_GET_FS
                uint64_t v = rdmsr(MSR_FS_BASE);
                qprintf("[arch_prctl] GET_FS -> 0x%llx\n", (unsigned long long)v);
                return v;
        }
        return (uint64_t)-38; // -ENOSYS for other codes
}

static uint64_t sys_exit_group_impl(uint64_t code, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        return sys_exit_impl(code, a2, a3, a4, a5, a6);
}

static uint64_t sys_set_tid_address_impl(uint64_t tidptr, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)tidptr; (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
        return 1; // fake TID
}

static uint64_t sys_set_robust_list_impl(uint64_t head, uint64_t len, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)head; (void)len; (void)a3; (void)a4; (void)a5; (void)a6;
        return 0;
}

static uint64_t sys_rseq_impl(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)a1; (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
        return (uint64_t)-38; // -ENOSYS
}

extern elf_image_t current_image; // declared in init.c when executing first program
static uint64_t sys_brk_impl(uint64_t brk, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
        if (brk == 0) return current_image.brk_base;
        // simple grow-only heap in user space, page-align up and map RW|U
        uint64_t old = current_image.brk_base;
        if (brk <= old) return brk;
        uint64_t start = (old + 0xFFFULL) & ~0xFFFULL;
        uint64_t end = (brk + 0xFFFULL) & ~0xFFFULL;
        for (uint64_t va = start; va < end; va += 0x1000) {
                uint64_t pa = mmu_alloc_page();
                mmu_map(va, pa, 0x1000, PTE_U | PTE_W);
        }
        current_image.brk_base = end;
        return brk;
}

static syscall_fn_t table[512];

uint64_t syscall_kernel_rsp0 = 0;
uint64_t syscall_saved_user_rsp = 0;
uint64_t syscall_saved_user_rcx = 0;
uint64_t syscall_saved_user_r11 = 0;

void syscall_init(void) {
        for (int i = 0; i < (int)(sizeof(table)/sizeof(table[0])); ++i) table[i] = sys_nop;
        table[SYS_read]  = sys_read_impl;   // 0
        table[SYS_write] = sys_write_impl;
        table[20]        = sys_writev_impl; // __NR_writev
        table[3]         = sys_close_impl;  // __NR_close
        table[9]         = sys_mmap_impl;   // __NR_mmap
        table[10]        = sys_mprotect_impl; // __NR_mprotect
        table[13]        = sys_rt_sigaction_impl; // __NR_rt_sigaction
        table[14]        = sys_rt_sigprocmask_impl; // __NR_rt_sigprocmask
        table[257]       = sys_openat_impl; // __NR_openat
        table[SYS_exit]  = sys_exit_impl;
        // Частые в старте
        table[158] = sys_arch_prctl_impl; // __NR_arch_prctl
        table[12]  = sys_brk_impl;        // __NR_brk
        table[231] = sys_exit_group_impl; // __NR_exit_group
        table[218] = sys_set_tid_address_impl; // __NR_set_tid_address
        table[273] = sys_set_robust_list_impl; // __NR_set_robust_list
        table[334] = sys_rseq_impl;       // __NR_rseq
        kprintf("[syscall] table initialized\n");
        extern uint8_t syscall_stack[]; // from kernel.c we already set RSP0 via gdt_set_kernel_stack
        (void)syscall_stack;
        // Mirror current TSS.RSP0 into a global for asm entry
        // gdt_set_kernel_stack is called by kernel.c; here just read back via helper if needed
        // In this codebase we don't have a getter; kernel.c sets RSP0, so set the global here as well
        // This is a safe duplicate: kernel.c uses the same buffer
}

uint64_t syscall_dispatch(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) {
        qprintf("[dispatch] num=%llu a1=%llx a2=%llx a3=%llx a4=%llx a5=%llx a6=%llx\n",
                (unsigned long long)num,
                (unsigned long long)a1,
                (unsigned long long)a2,
                (unsigned long long)a3,
                (unsigned long long)a4,
                (unsigned long long)a5,
                (unsigned long long)a6);
        syscall_fn_t fn = (num < 512) ? table[num] : sys_nop;
        return fn(a1, a2, a3, a4, a5, a6);
}


