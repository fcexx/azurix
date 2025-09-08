#include <stdint.h>
#include <idt.h>
#include <gdt.h>

static idt_entry_t idt[256];
static idtr_t idtr;

static void lidt(idtr_t *idtrp) {
        asm volatile("lidt %0" : : "m" (*idtrp));
}

void idt_set_gate(int n, void (*handler)(void), uint16_t selector, uint8_t type_attr, uint8_t ist) {
        uint64_t addr = (uint64_t)(uintptr_t)handler;
        idt[n].offset_low = (uint16_t)(addr & 0xFFFF);
        idt[n].selector = selector;
        idt[n].ist = ist & 0x7;
        idt[n].type_attr = type_attr;
        idt[n].offset_mid = (uint16_t)((addr >> 16) & 0xFFFF);
        idt[n].offset_high = (uint32_t)((addr >> 32) & 0xFFFFFFFF);
        idt[n].zero = 0;
}

extern void isr_stub_table(void);

void idt_init(void) {
        for (int i = 0; i < 256; ++i) {
                idt[i].offset_low = 0;
                idt[i].selector = 0;
                idt[i].ist = 0;
                idt[i].type_attr = 0;
                idt[i].offset_mid = 0;
                idt[i].offset_high = 0;
                idt[i].zero = 0;
        }

        idtr.limit = (uint16_t)(sizeof(idt) - 1);
        idtr.base = (uint64_t)(uintptr_t)&idt[0];

        lidt(&idtr);
}

void idt_load(void) {
        lidt(&idtr);
}

