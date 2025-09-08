#include <elf.h>
#include <video.h>
#include <string.h>
#include <mmu.h>
#include <usermode.h>
#include <cpio.h>
#include <debug.h>

static int validate_header(const elf64_ehdr_t *eh) {
        if (eh->e_magic != ELF_MAGIC) return -1;
        if (eh->e_class != 2 || eh->e_data != 1 || eh->e_version != 1) return -1;
        if (eh->e_machine != 62) return -1;
        if (eh->e_phentsize != sizeof(elf64_phdr_t)) return -1;
        return 0;
}

int elf64_load_image(const void *buf, uint64_t len, elf_image_t *out) {
        if (!buf || len < sizeof(elf64_ehdr_t)) return -1;
        const elf64_ehdr_t *eh = (const elf64_ehdr_t*)buf;
        if (validate_header(eh)) { kprintf("[elf] invalid header\n"); qprintf("[elf] invalid header\n"); return -1; }
        if (eh->e_phoff + (uint64_t)eh->e_phnum * sizeof(elf64_phdr_t) > len) return -1;

        const elf64_phdr_t *ph = (const elf64_phdr_t*)((const uint8_t*)buf + eh->e_phoff);
        // Track RW end for initial brk/sbrk area
        uint64_t rw_end = 0;
        uint64_t phdr_user = 0;
        // Determine image base (min PT_LOAD vaddr aligned down) for RELATIVE relocations
        uint64_t image_base = ~0ULL;
        uint64_t dynamic_vaddr = 0;
        uint64_t dynamic_filesz = 0;
        // Track PT_TLS and apply RELATIVE relocations if present (like in solar)
        uint64_t tls_off = 0, tls_filesz = 0, tls_memsz = 0, tls_align = 0;
        // Map/load PT_LOAD into user space with U=1 respecting PF_X/PF_W
        for (uint16_t i = 0; i < eh->e_phnum; ++i) {
                if (ph[i].p_type == PT_TLS) {
                        tls_off = ph[i].p_offset;
                        tls_filesz = ph[i].p_filesz;
                        tls_memsz = ph[i].p_memsz;
                        tls_align = ph[i].p_align ? ph[i].p_align : 16;
                        continue;
                }
                if (ph[i].p_type == PT_DYNAMIC) {
                        dynamic_vaddr = ph[i].p_vaddr;
                        dynamic_filesz = ph[i].p_filesz;
                        continue;
                }
                if (ph[i].p_type != PT_LOAD) continue;
                qprintf("[elf] PT_LOAD vaddr=%llx filesz=%llx memsz=%llx flags=%x\n",
                        (unsigned long long)ph[i].p_vaddr,
                        (unsigned long long)ph[i].p_filesz,
                        (unsigned long long)ph[i].p_memsz,
                        (unsigned)ph[i].p_flags);
                if (ph[i].p_vaddr < image_base) image_base = ph[i].p_vaddr & ~0xFFFULL;
                if (ph[i].p_offset + ph[i].p_filesz > len) return -1;
                uint64_t pva = ph[i].p_vaddr;
                uint8_t *dst = (uint8_t*)(uintptr_t)pva;
                uint64_t va = pva & ~0xFFFULL;
                uint64_t end = (pva + ph[i].p_memsz + 0xFFFULL) & ~0xFFFULL; // include first-page offset
                uint64_t size = end - va;
                uint64_t map_flags = PTE_U;
                if (ph[i].p_flags & PF_W) map_flags |= PTE_W;
                if (ph[i].p_flags & PF_X) map_flags |= PTE_X;
                for (uint64_t off = 0; off < size; off += 0x1000) {
                        uint64_t pa = mmu_alloc_page();
                        mmu_map(va + off, pa, 0x1000, map_flags);
                        // Ensure upper levels marked as user for this VA
                        mmu_mark_user_access(va + off);
                }
                const uint8_t *src = (const uint8_t*)buf + ph[i].p_offset;
                // Copy image into user memory with AC set for SMAP safety
                __asm__ __volatile__("stac" ::: "memory");
                memcpy(dst, src, (size_t)ph[i].p_filesz);
                if (ph[i].p_memsz > ph[i].p_filesz) {
                        memset(dst + ph[i].p_filesz, 0, (size_t)(ph[i].p_memsz - ph[i].p_filesz));
                }
                __asm__ __volatile__("clac" ::: "memory");
                if ((ph[i].p_flags & PF_W) && end > rw_end) rw_end = end;
        }
        // Derive user-space address of program headers for AT_PHDR
        for (uint16_t i = 0; i < eh->e_phnum; ++i) {
                if (ph[i].p_type != PT_LOAD) continue;
                uint64_t off = eh->e_phoff;
                if (off >= ph[i].p_offset && off < ph[i].p_offset + ph[i].p_filesz) {
                        phdr_user = ph[i].p_vaddr + (off - ph[i].p_offset);
                        break;
                }
        }
        // Apply RELA from PT_DYNAMIC if present (preferred for stripped binaries)
        if (dynamic_vaddr && dynamic_filesz >= sizeof(elf64_dyn_t)) {
                const elf64_dyn_t *dyn = (const elf64_dyn_t*)(uintptr_t)dynamic_vaddr;
                uint64_t rela = 0, relasz = 0, relaent = sizeof(elf64_rela_t);
                uint64_t relr = 0, relrsz = 0, relrent = sizeof(elf64_relr_t);
                for (uint64_t off = 0; off + sizeof(elf64_dyn_t) <= dynamic_filesz; off += sizeof(elf64_dyn_t)) {
                        int64_t tag = dyn[off/sizeof(elf64_dyn_t)].d_tag;
                        uint64_t val = dyn[off/sizeof(elf64_dyn_t)].d_un.d_val;
                        if (tag == DT_NULL) break;
                        if (tag == DT_RELA)    rela    = val;
                        else if (tag == DT_RELASZ) relasz  = val;
                        else if (tag == DT_RELAENT) relaent = val;
                        else if (tag == DT_RELR)    relr    = val;
                        else if (tag == DT_RELRSZ)  relrsz  = val;
                        else if (tag == DT_RELRENT) relrent = val;
                }
                if (rela && relasz && relaent == sizeof(elf64_rela_t)) {
                        uint64_t cnt = relasz / sizeof(elf64_rela_t);
                        const elf64_rela_t *ra = (const elf64_rela_t*)(uintptr_t)rela;
                        uint64_t applied = 0;
                        for (uint64_t i = 0; i < cnt; ++i) {
                                uint32_t ty = ELF64_R_TYPE(ra[i].r_info);
                                if (ty == R_X86_64_RELATIVE) {
                                        uint64_t *loc = (uint64_t*)(uintptr_t)ra[i].r_offset;
                                        *loc = (image_base == ~0ULL ? 0 : image_base) + (uint64_t)ra[i].r_addend;
                                        applied++;
                                } else if (ty == R_X86_64_IRELATIVE) {
                                        // Не выполняем резолвер в ядре; трактуем как RELATIVE
                                        uint64_t *loc = (uint64_t*)(uintptr_t)ra[i].r_offset;
                                        *loc = (image_base == ~0ULL ? 0 : image_base) + (uint64_t)ra[i].r_addend;
                                        applied++;
                                }
                        }
                        qprintf("[elf] DT_RELA applied=%llu base=%llx\n", (unsigned long long)applied, (unsigned long long)(image_base == ~0ULL ? 0 : image_base));
                }
                if (relr && relrsz && relrent == sizeof(elf64_relr_t)) {
                        uint64_t cnt = relrsz / sizeof(elf64_relr_t);
                        const elf64_relr_t *rb = (const elf64_relr_t*)(uintptr_t)relr;
                        uint64_t applied = 0;
                        uint64_t base = (image_base == ~0ULL ? 0 : image_base);
                        for (uint64_t i = 0; i < cnt; ++i) {
                                uint64_t e = rb[i];
                                if ((e & 1ULL) == 0) {
                                        uint64_t *loc = (uint64_t*)(uintptr_t)(base + (e & ~1ULL));
                                        *loc += base; applied++;
                                } else {
                                        uint64_t start = e & ~1ULL;
                                        uint64_t *p = (uint64_t*)(uintptr_t)(base + start);
                                        for (unsigned bit = 1; bit < 64; ++bit) {
                                                if (e & (1ULL << bit)) { p[bit - 1] += base; applied++; }
                                        }
                                }
                        }
                        qprintf("[elf] DT_RELR applied=%llu base=%llx\n", (unsigned long long)applied, (unsigned long long)base);
                }
        }

        // Fallback: apply RELA via section headers if present
        if (eh->e_shoff && eh->e_shentsize == sizeof(elf64_shdr_t) && eh->e_shnum) {
                const elf64_shdr_t *sh = (const elf64_shdr_t*)((const uint8_t*)buf + eh->e_shoff);
                for (uint16_t i = 0; i < eh->e_shnum; ++i) {
                        if (sh[i].sh_type != SHT_RELA || sh[i].sh_entsize != sizeof(elf64_rela_t)) continue;
                        if (sh[i].sh_offset + sh[i].sh_size > len) continue;
                        const elf64_rela_t *rela = (const elf64_rela_t*)((const uint8_t*)buf + sh[i].sh_offset);
                        uint64_t count = sh[i].sh_size / sizeof(elf64_rela_t);
                        uint64_t applied = 0;
                        for (uint64_t r = 0; r < count; ++r) {
                                uint32_t rtype = ELF64_R_TYPE(rela[r].r_info);
                                if (rtype == R_X86_64_RELATIVE) {
                                        uint64_t *loc = (uint64_t*)(uintptr_t)rela[r].r_offset;
                                        *loc = (image_base == ~0ULL ? 0 : image_base) + (uint64_t)rela[r].r_addend;
                                        applied++;
                                } else if (rtype == R_X86_64_IRELATIVE) {
                                        // Не выполняем резолвер в ядре; трактуем как RELATIVE
                                        uint64_t *loc = (uint64_t*)(uintptr_t)rela[r].r_offset;
                                        *loc = (image_base == ~0ULL ? 0 : image_base) + (uint64_t)rela[r].r_addend;
                                        applied++;
                                }
                        }
                        if (applied) qprintf("[elf] SHT_RELA applied=%llu base=%llx\n", (unsigned long long)applied, (unsigned long long)(image_base == ~0ULL ? 0 : image_base));
                }
        }

        if (out) {
                out->entry = (void*)(uintptr_t)eh->e_entry;
                out->base = (void*)buf;
                out->size = len;
                out->etype = eh->e_type;
                out->image_base = (image_base == ~0ULL ? 0 : image_base);
                out->phdr_vaddr = phdr_user;
                out->phent_size = eh->e_phentsize;
                out->phnum = eh->e_phnum;
                out->brk_base = rw_end;
                out->tls_offset = tls_off;
                out->tls_filesz = tls_filesz;
                out->tls_memsz = tls_memsz;
                out->tls_align = tls_align;
        }
        kprintf("[elf] image loaded, entry=0x%x\n", (uint64_t)eh->e_entry);
        qprintf("[elf] image loaded entry=0x%x type=%u base=%llx phdr=%llx num=%u\n",
                (uint64_t)eh->e_entry,
                (unsigned)eh->e_type,
                (unsigned long long)(image_base == ~0ULL ? 0 : image_base),
                (unsigned long long)phdr_user,
                (unsigned)eh->e_phnum);
        return 0;
}

int elf64_load_from_initrd(const char *path, elf_image_t *out) {
        size_t sz = 0;
        qprintf("[elf] lookup '%s' in initrd\n", path);
        void *data = cpio_get_file(path, &sz);
        if (!data) {
                kprintf("[elf] not found in initrd: %s\n", path);
                qprintf("[elf] not found: %s\n", path);
                // try without leading slash
                if (path[0] == '/') {
                        kprintf("[elf] trying without leading slash: %s\n", path + 1);
                        qprintf("[elf] try '%s'\n", path + 1);
                        data = cpio_get_file(path + 1, &sz);
                }
        }
        if (!data) {
                kprintf("[elf] file not found in initrd: %s\n", path);
                qprintf("[elf] still not found: %s\n", path);
                return -1;
        }
        kprintf("[elf] found file %s, size: %u bytes\n", path, (unsigned)sz);
        qprintf("[elf] found %s size=%u\n", path, (unsigned)sz);
        return elf64_load_image(data, sz, out);
}


