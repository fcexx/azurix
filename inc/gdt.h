#pragma once

#include <stdint.h>

#define GDT_SEL_KERNEL_CODE 0x08
#define GDT_SEL_KERNEL_DATA 0x10
#define GDT_SEL_USER_CODE   0x1b
#define GDT_SEL_USER_DATA   0x23
#define GDT_SEL_TSS         0x28

void gdt_init(void);
void gdt_set_kernel_stack(uint64_t rsp0);
void gdt_set_ist(int index, uint64_t sp);

