#include <stdint.h>
#include <mmu.h>
#include <string.h>

static inline void invlpg(uint64_t addr) {
        asm volatile("invlpg (%0)" : : "r" (addr) : "memory");
}

static inline uint64_t read_cr3(void) {
        uint64_t v;
        asm volatile("mov %%cr3, %0" : "=r"(v));
        return v;
}

static inline void write_cr3(uint64_t v) {
        asm volatile("mov %0, %%cr3" : : "r"(v) : "memory");
}

static uint64_t *pml4_base = 0;
static uint64_t next_free_page = 0x200000;
static uint64_t heap_start = HEAP_START;
static uint64_t heap_end = HEAP_START;

typedef struct heap_block {
        size_t size;
        int free;
        struct heap_block *next;
} heap_block_t;

static heap_block_t *heap_head = 0;

static uint64_t *va(uint64_t phys) {
        return (uint64_t*)(phys);
}

static uint64_t alloc_page(void) {
        uint64_t page = next_free_page;
        next_free_page += PAGE_SIZE_4K;
        uint64_t *page_ptr = va(page);
        for (size_t i = 0; i < PAGE_SIZE_4K / 8; i++) {
                page_ptr[i] = 0;
        }
        return page;
}

static int ensure_table(uint64_t *table, int idx, uint64_t flags, uint64_t *out_phys, uint64_t **out_va) {
        uint64_t e = table[idx];
        if (!(e & PTE_P)) {
            uint64_t p = alloc_page();
            if (!p)
                return -1;
            table[idx] = (p & ~0xFFFULL) | (flags & (PTE_P|PTE_W|PTE_U|PTE_PWT|PTE_PCD)) | PTE_P;
            *out_phys = p;
            *out_va = va(p);
            for (int i = 0; i < 512; ++i)
                (*out_va)[i] = 0;
        } else {
            // If this entry is a large (2MB) page (PS bit), split it into a 4KB page table
            if (e & PTE_PS) {
                uint64_t pt_phys = alloc_page();
                if (!pt_phys) return -1;
                uint64_t *pt = va(pt_phys);
                // Base physical address of the 2MB chunk
                uint64_t base_phys = e & ~0x1FFFFFULL;
                // Derive page flags from the large entry, drop PS
                uint64_t page_flags = (e & (PTE_W|PTE_U|PTE_PWT|PTE_PCD|PTE_G)) | PTE_P;
                for (int i = 0; i < 512; ++i) {
                    pt[i] = (base_phys + (uint64_t)i * PAGE_SIZE_4K) | page_flags;
                }
                // Point the directory entry to the new page table
                table[idx] = (pt_phys & ~0xFFFULL) | (flags & (PTE_P|PTE_W|PTE_U|PTE_PWT|PTE_PCD)) | PTE_P;
                *out_phys = pt_phys;
                *out_va = pt;
                return 0;
            }
            // Ensure permission bits are propagated if requested (effective perm = AND across levels)
            if ((flags & PTE_U) && !(e & PTE_U)) {
                table[idx] = e | PTE_U;
                e = table[idx];
            }
            if ((flags & PTE_W) && !(e & PTE_W)) {
                table[idx] = e | PTE_W;
                e = table[idx];
            }
            *out_phys = e & ~0xFFFULL;
            *out_va = va(*out_phys);
        }
        return 0;
}

int mmu_map(uint64_t virt, uint64_t phys, uint64_t size, uint64_t flags) {
        if (!pml4_base) {
                uint64_t cr3 = read_cr3();
                pml4_base = va(cr3 & ~0xFFFULL);
        }
        uint64_t end = virt + size;
        while (virt < end) {
                int pml4_i = (virt >> 39) & 0x1FF;
                int pdpt_i = (virt >> 30) & 0x1FF;
                int pd_i   = (virt >> 21) & 0x1FF;
                int pt_i   = (virt >> 12) & 0x1FF;
                uint64_t pdpt_phys; uint64_t *pdpt;
                uint64_t pd_phys; uint64_t *pd;
                uint64_t pt_phys; uint64_t *pt;
                if (ensure_table(pml4_base, pml4_i, flags, &pdpt_phys, &pdpt)) return -1;
                if (ensure_table(pdpt, pdpt_i, flags, &pd_phys, &pd)) return -1;
                if (ensure_table(pd, pd_i, flags, &pt_phys, &pt)) return -1;
                uint64_t f = (flags | PTE_P);
                // Executability policy:
                // - If PTE_X set: executable (clear NX)
                // - Else if user page: non-exec (set NX)
                // - Else (kernel page): executable by default (clear NX)
                if (f & PTE_X) {
                        f &= ~PTE_X;
                        f &= ~PTE_NX;
                } else if (f & PTE_U) {
                        f |= PTE_NX;
                } else {
                        f &= ~PTE_NX;
                }
                pt[pt_i] = (phys & ~0xFFFULL) | f;
                invlpg(virt);
                virt += PAGE_SIZE_4K;
                phys += PAGE_SIZE_4K;
        }
        return 0;
}

int mmu_unmap(uint64_t virt, uint64_t size) {
        if (!pml4_base) {
                uint64_t cr3 = read_cr3();
                pml4_base = va(cr3 & ~0xFFFULL);
        }
        uint64_t end = virt + size;
        while (virt < end) {
                int pml4_i = (virt >> 39) & 0x1FF;
                int pdpt_i = (virt >> 30) & 0x1FF;
                int pd_i   = (virt >> 21) & 0x1FF;
                int pt_i   = (virt >> 12) & 0x1FF;
                uint64_t *pdpt = va(pml4_base[pml4_i] & ~0xFFFULL);
                uint64_t *pd = va(pdpt[pdpt_i] & ~0xFFFULL);
                uint64_t *pt = va(pd[pd_i] & ~0xFFFULL);
                pt[pt_i] = 0;
                invlpg(virt);
                virt += PAGE_SIZE_4K;
        }
        return 0;
}

void *ioremap(uint64_t phys, uint64_t size) {
        uint64_t virt = phys;
        if (mmu_map(virt, phys, size, PTE_W | PTE_PCD | PTE_PWT))
                return 0;
        return (void*)virt;
}

void iounmap(void *addr, uint64_t size) {
        mmu_unmap((uint64_t)addr, size);
}

uint64_t virt_to_phys(uint64_t virt) {
        uint64_t *pml4 = pml4_base;
        if (!pml4) {
                uint64_t cr3 = read_cr3();
                pml4 = va(cr3 & ~0xFFFULL);
        }
        int pml4_i = (virt >> 39) & 0x1FF;
        int pdpt_i = (virt >> 30) & 0x1FF;
        int pd_i   = (virt >> 21) & 0x1FF;
        int pt_i   = (virt >> 12) & 0x1FF;
        uint64_t *pdpt = va(pml4[pml4_i] & ~0xFFFULL);
        uint64_t *pd = va(pdpt[pdpt_i] & ~0xFFFULL);
        uint64_t *pt = va(pd[pd_i] & ~0xFFFULL);
        uint64_t e = pt[pt_i];
        if (!(e & PTE_P))
                return 0;
        return (e & ~0xFFFULL) | (virt & 0xFFFULL);
}

void mmu_mark_user_access(uint64_t virt) {
        if (!pml4_base) {
                uint64_t cr3 = read_cr3();
                pml4_base = va(cr3 & ~0xFFFULL);
        }
        int pml4_i = (virt >> 39) & 0x1FF;
        int pdpt_i = (virt >> 30) & 0x1FF;
        int pd_i   = (virt >> 21) & 0x1FF;
        int pt_i   = (virt >> 12) & 0x1FF;
        uint64_t e4 = pml4_base[pml4_i];
        if (!(e4 & PTE_P)) return;
        uint64_t *pdpt = va(e4 & ~0xFFFULL);
        uint64_t e3 = pdpt[pdpt_i];
        if (!(e3 & PTE_P)) return;
        if (e3 & PTE_PS) return;
        if (!(e3 & PTE_U)) { e3 |= PTE_U; pdpt[pdpt_i] = e3; }
        uint64_t *pd = va(e3 & ~0xFFFULL);
        uint64_t e2 = pd[pd_i];
        if (!(e2 & PTE_P)) return;
        if (e2 & PTE_PS) return;
        if (!(e2 & PTE_U)) { e2 |= PTE_U; pd[pd_i] = e2; }
        uint64_t *pt = va(e2 & ~0xFFFULL);
        uint64_t e1 = pt[pt_i];
        if (!(e1 & PTE_P)) return;
        if (!(e1 & PTE_U)) { e1 |= PTE_U; pt[pt_i] = e1; }
        invlpg(virt);
}

void paging_init(void) {
        uint64_t pml4_phys = alloc_page();
        pml4_base = va(pml4_phys);
        for (size_t i = 0; i < PAGE_SIZE_4K / 8; i++) {
                pml4_base[i] = 0;
        }

        // Identity map the first 4MB of memory
        mmu_map(0, 0, 0x400000, PTE_W | PTE_P);

        // Map the first 1GB of memory using 2MB pages
        for (uint64_t i = 0; i < 512; i++) {
                mmu_map(i * 0x200000, i * 0x200000, 0x200000, PTE_W | PTE_P | PTE_PS);
        }

        write_cr3(pml4_phys);
}

uint64_t mmu_alloc_page(void) { return alloc_page(); }

int mmu_map_alloc(uint64_t virt, uint64_t size, uint64_t flags) {
        // Cover the full inclusive range [virt, virt+size)
        uint64_t start = virt & ~0xFFFULL;
        uint64_t end = ((virt + size - 1) & ~0xFFFULL) + 0x1000;
        virt = start;
        while (virt < end) {
                uint64_t pa = alloc_page();
                if (!pa) return -1;
                if (mmu_map(virt, pa, 0x1000, flags)) return -1;
                virt += 0x1000;
        }
        return 0;
}

void heap_init(void) {
        heap_head = (heap_block_t*)heap_start;
        heap_head->size = HEAP_SIZE - sizeof(heap_block_t);
        heap_head->free = 1;
        heap_head->next = 0;
        heap_end = heap_start + HEAP_SIZE;
}

void *kmalloc(size_t size) {
        if (!heap_head) return 0;
        
        size = (size + 7) & ~7;
        size += sizeof(heap_block_t);
        
        heap_block_t *current = heap_head;
        heap_block_t *best_fit = 0;
        size_t min_diff = (size_t)-1;
        
        while (current) {
                if (current->free && current->size >= size) {
                        size_t diff = current->size - size;
                        if (diff < min_diff) {
                                min_diff = diff;
                                best_fit = current;
                        }
                }
                current = current->next;
        }
        
        if (!best_fit) return 0;
        
        if (best_fit->size - size > sizeof(heap_block_t) + 8) {
                heap_block_t *new_block = (heap_block_t*)((uint8_t*)best_fit + size);
                new_block->size = best_fit->size - size;
                new_block->free = 1;
                new_block->next = best_fit->next;
                
                best_fit->size = size;
                best_fit->next = new_block;
        }
        
        best_fit->free = 0;
        return (uint8_t*)best_fit + sizeof(heap_block_t);
}

void *kcalloc(size_t nmemb, size_t size) {
        void *ptr = kmalloc(nmemb * size);
        if (ptr) {
                memset(ptr, 0, nmemb * size);
        }
        return ptr;
}

void *krealloc(void *ptr, size_t size) {
        if (!ptr) return kmalloc(size);
        if (size == 0) {
                kfree(ptr);
                return 0;
        }
        
        heap_block_t *block = (heap_block_t*)((uint8_t*)ptr - sizeof(heap_block_t));
        if (block->size >= size) return ptr;
        
        void *new_ptr = kmalloc(size);
        if (new_ptr) {
                memcpy(new_ptr, ptr, block->size - sizeof(heap_block_t));
                kfree(ptr);
        }
        return new_ptr;
}

void kfree(void *ptr) {
        if (!ptr) return;
        
        heap_block_t *block = (heap_block_t*)((uint8_t*)ptr - sizeof(heap_block_t));
        block->free = 1;
        
        heap_block_t *current = heap_head;
        while (current) {
                if (current->next && current->free && current->next->free) {
                        current->size += current->next->size;
                        current->next = current->next->next;
                } else {
                        current = current->next;
                }
        }
}