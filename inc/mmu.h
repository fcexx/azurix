#pragma once

#include <stdint.h>
#include <stddef.h>

#define PAGE_SIZE_4K 4096ULL
#define PAGE_SIZE_2M (2ULL * 1024 * 1024)

#define PTE_P  (1ULL << 0)
#define PTE_W  (1ULL << 1)
#define PTE_U  (1ULL << 2)
#define PTE_PWT (1ULL << 3)
#define PTE_PCD (1ULL << 4)
#define PTE_A  (1ULL << 5)
#define PTE_D  (1ULL << 6)
#define PTE_PS (1ULL << 7)
#define PTE_G  (1ULL << 8)
#define PTE_X  (1ULL << 55) /* software-only flag: executable if set; mmu_map will clear it and unset NX */
#define PTE_NX (1ULL << 63)

#define HEAP_START 0x1000000
#define HEAP_SIZE 0x1000000
#define HEAP_END (HEAP_START + HEAP_SIZE)

void paging_init(void);
void *ioremap(uint64_t phys, uint64_t size);
void iounmap(void *addr, uint64_t size);
int mmu_map(uint64_t virt, uint64_t phys, uint64_t size, uint64_t flags);
int mmu_unmap(uint64_t virt, uint64_t size);
uint64_t mmu_alloc_page(void);
int mmu_map_alloc(uint64_t virt, uint64_t size, uint64_t flags);
uint64_t virt_to_phys(uint64_t virt);

// permissive helper: mark existing mappings for page 'virt' as user-accessible (sets U on PD/PT)
void mmu_mark_user_access(uint64_t virt);

void heap_init(void);
void *kmalloc(size_t size);
void *kcalloc(size_t nmemb, size_t size);
void *krealloc(void *ptr, size_t size);
void kfree(void *ptr);

