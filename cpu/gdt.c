#include <stdint.h>
#include <gdt.h>

struct gdtr {
        uint16_t limit;
        uint64_t base;
} __attribute__((packed));

struct tss64 {
        uint32_t reserved0;
        uint64_t rsp0;
        uint64_t rsp1;
        uint64_t rsp2;
        uint64_t reserved1;
        uint64_t ist1;
        uint64_t ist2;
        uint64_t ist3;
        uint64_t ist4;
        uint64_t ist5;
        uint64_t ist6;
        uint64_t ist7;
        uint64_t reserved2;
        uint16_t reserved3;
        uint16_t io_map_base;
} __attribute__((packed));

static uint64_t gdt[7];
static struct gdtr gdtr_desc;
static struct tss64 tss;

static void lgdt(struct gdtr *gdtr) {
        asm volatile("lgdt %0" : : "m" (*gdtr));
}

static void ltr(uint16_t sel) {
        asm volatile("ltr %0" : : "r" (sel));
}

void gdt_init(void) {
        gdt[0] = 0;
        uint64_t code_k = 0;
        code_k |= ((uint64_t)0x9A) << 40;
        code_k |= ((uint64_t)0x2) << 52;
        gdt[1] = code_k;
        uint64_t data_k = 0;
        data_k |= ((uint64_t)0x92) << 40;
        gdt[2] = data_k;
        uint64_t code_u = 0;
        code_u |= ((uint64_t)0xFA) << 40;
        code_u |= ((uint64_t)0x2) << 52;
        gdt[3] = code_u;
        uint64_t data_u = 0;
        data_u |= ((uint64_t)0xF2) << 40;
        gdt[4] = data_u;

        for (int i = 0; i < (int)sizeof(struct tss64); ++i)
                ((uint8_t*)&tss)[i] = 0;
        tss.io_map_base = sizeof(struct tss64);

        uint64_t tss_base = (uint64_t)(uintptr_t)&tss;
        uint32_t tss_limit = (uint32_t)(sizeof(struct tss64) - 1);
        uint64_t tss_low = 0;
        tss_low |= (tss_limit & 0xFFFFULL);
        tss_low |= ((tss_base & 0xFFFFFFULL) << 16);
        tss_low |= ((uint64_t)0x89) << 40;
        tss_low |= ((uint64_t)((tss_limit >> 16) & 0xF)) << 48;
        tss_low |= ((tss_base >> 24) & 0xFFULL) << 56;
        uint64_t tss_high = (uint64_t)((tss_base >> 32) & 0xFFFFFFFFULL);
        gdt[5] = tss_low;
        gdt[6] = tss_high;

        gdtr_desc.limit = (uint16_t)(sizeof(gdt) - 1);
        gdtr_desc.base = (uint64_t)(uintptr_t)&gdt[0];

        lgdt(&gdtr_desc);

        uint16_t tss_sel = GDT_SEL_TSS;
        ltr(tss_sel);

        uint16_t data_sel = GDT_SEL_KERNEL_DATA;
        asm volatile(
                "movw %0, %%ds\n\t"
                "movw %0, %%es\n\t"
                "movw %0, %%ss\n\t"
                "movw %0, %%fs\n\t"
                "movw %0, %%gs\n\t"
                : : "r" (data_sel) : "memory");

        uint16_t code_sel = GDT_SEL_KERNEL_CODE;
        asm volatile(
                "pushq %0\n\t"
                "leaq 1f(%%rip), %%rax\n\t"
                "pushq %%rax\n\t"
                "lretq\n\t"
                "1:\n\t"
                : : "r" ((uint64_t)code_sel) : "rax", "memory");
}

void gdt_set_kernel_stack(uint64_t rsp0) {
        tss.rsp0 = rsp0;
}

void gdt_set_ist(int index, uint64_t sp) {
        if (index == 1)
                tss.ist1 = sp;
        else if (index == 2)
                tss.ist2 = sp;
        else if (index == 3)
                tss.ist3 = sp;
        else if (index == 4)
                tss.ist4 = sp;
        else if (index == 5)
                tss.ist5 = sp;
        else if (index == 6)
                tss.ist6 = sp;
        else if (index == 7)
                tss.ist7 = sp;
}

