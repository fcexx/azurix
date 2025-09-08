#include <stdint.h>
#include <interrupts.h>
#include <idt.h>
#include <gdt.h>
#include <pic.h>
#include <debug.h>
#include <pit.h>
#include <syscall.h>
#include <mmu.h>
#include <msr.h>

extern void isr0(void);
extern void isr1(void);
extern void isr2(void);
extern void isr3(void);
extern void isr4(void);
extern void isr5(void);
extern void isr6(void);
extern void isr7(void);
extern void isr8(void);
extern void isr9(void);
extern void isr10(void);
extern void isr11(void);
extern void isr12(void);
extern void isr13(void);
extern void isr14(void);
extern void isr15(void);
extern void isr16(void);
extern void isr17(void);
extern void isr18(void);
extern void isr19(void);
extern void isr20(void);
extern void isr21(void);
extern void isr22(void);
extern void isr23(void);
extern void isr24(void);
extern void isr25(void);
extern void isr26(void);
extern void isr27(void);
extern void isr28(void);
extern void isr29(void);
extern void isr30(void);
extern void isr31(void);
extern void isr32(void);
extern void isr33(void);
extern void isr34(void);
extern void isr35(void);
extern void isr36(void);
extern void isr37(void);
extern void isr38(void);
extern void isr39(void);
extern void isr40(void);
extern void isr41(void);
extern void isr42(void);
extern void isr43(void);
extern void isr44(void);
extern void isr45(void);
extern void isr46(void);
extern void isr47(void);
extern void isr128(void);

void interrupts_init(void) {
        idt_init();
        idt_set_gate(0, isr0, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(1, isr1, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(2, isr2, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(3, isr3, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(4, isr4, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(5, isr5, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(6, isr6, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(7, isr7, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(8, isr8, GDT_SEL_KERNEL_CODE, 0x8E, 1);
        idt_set_gate(9, isr9, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(10, isr10, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(11, isr11, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(12, isr12, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(13, isr13, GDT_SEL_KERNEL_CODE, 0x8E, 1);
        idt_set_gate(14, isr14, GDT_SEL_KERNEL_CODE, 0x8E, 1);
        idt_set_gate(15, isr15, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(16, isr16, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(17, isr17, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(18, isr18, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(19, isr19, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(20, isr20, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(21, isr21, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(22, isr22, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(23, isr23, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(24, isr24, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(25, isr25, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(26, isr26, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(27, isr27, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(28, isr28, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(29, isr29, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(30, isr30, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(31, isr31, GDT_SEL_KERNEL_CODE, 0x8E, 0);

        idt_set_gate(32, isr32, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(33, isr33, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(34, isr34, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(35, isr35, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(36, isr36, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(37, isr37, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(38, isr38, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(39, isr39, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(40, isr40, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(41, isr41, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(42, isr42, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(43, isr43, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(44, isr44, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(45, isr45, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(46, isr46, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(47, isr47, GDT_SEL_KERNEL_CODE, 0x8E, 0);
        idt_set_gate(128, isr128, GDT_SEL_KERNEL_CODE, 0xEE, 0);

        pic_remap(32, 40);
        pic_clear_mask(0);
        idt_load();
}

static inline uint64_t read_cr2(void) {
        uint64_t v;
        asm volatile("mov %%cr2, %0" : "=r"(v));
        return v;
}

static inline uint64_t read_cr3_val(void) {
        uint64_t v; asm volatile("mov %%cr3, %0" : "=r"(v)); return v;
}

static void dump_pt_for(uint64_t va) {
        uint64_t cr3 = read_cr3_val();
        uint64_t *pml4 = (uint64_t*)(cr3 & ~0xFFFULL); // identity map assumed for low memory
        int l4 = (va >> 39) & 0x1FF;
        int l3 = (va >> 30) & 0x1FF;
        int l2 = (va >> 21) & 0x1FF;
        int l1 = (va >> 12) & 0x1FF;
        uint64_t e4 = pml4[l4];
        qprintf("  PML4[%d]=%llx\n", l4, (unsigned long long)e4);
        if (!(e4 & 1)) return;
        uint64_t *pdpt = (uint64_t*)(e4 & ~0xFFFULL);
        uint64_t e3 = pdpt[l3];
        qprintf("  PDPT[%d]=%llx\n", l3, (unsigned long long)e3);
        if (!(e3 & 1)) return;
        if (e3 & (1ULL<<7)) { qprintf("  1GB page\n"); return; }
        uint64_t *pd = (uint64_t*)(e3 & ~0xFFFULL);
        uint64_t e2 = pd[l2];
        qprintf("  PD[%d]=%llx\n", l2, (unsigned long long)e2);
        if (!(e2 & 1)) return;
        if (e2 & (1ULL<<7)) { qprintf("  2MB page\n"); return; }
        uint64_t *pt = (uint64_t*)(e2 & ~0xFFFULL);
        uint64_t e1 = pt[l1];
        qprintf("  PT[%d]=%llx\n", l1, (unsigned long long)e1);
}

void isr_handler(struct isr_regs *regs, uint64_t int_no, uint64_t err) {
        if (int_no < 32) {
                if (int_no == 6) {
                        const uint8_t *rip = (const uint8_t*)(uintptr_t)regs->rip;
                        // If came in the middle of multi-byte NOP (e.g., 0F 1F ...), align back
                        if ((regs->cs & 3) == 3) {
                                const uint8_t *ripm1 = (const uint8_t*)(uintptr_t)(regs->rip - 1);
                                if (ripm1 && rip && ripm1[0] == 0x0F && rip[0] == 0x1F) {
                                        regs->rip -= 1;
                                        return;
                                }
                        }
                        // Emulate XGETBV (0F 01 D0) in usermode if not available
                        if (rip && rip[0] == 0x0F && rip[1] == 0x01 && rip[2] == 0xD0) {
                                uint32_t eax = 0, edx = 0;
                                uint32_t ecx = 0;
                                // If kernel enabled OSXSAVE, this succeeds; otherwise report XCR0=0x3 as baseline (x87|SSE)
                                __asm__ volatile (
                                        "1: xgetbv\n\t"
                                        "2:\n\t"
                                        ".section .fixup,\"ax\"\n\t"
                                        "3: xorl %%eax, %%eax\n\t"
                                        "   xorl %%edx, %%edx\n\t"
                                        "   addq $0, %%rax\n\t"
                                        "   jmp 2b\n\t"
                                        ".previous\n\t"
                                        ".pushsection __ex_table,\"a\"\n\t"
                                        ".balign 8\n\t"
                                        ".quad 1b,3b\n\t"
                                        ".popsection\n\t"
                                        : "=a"(eax), "=d"(edx) : "c"(ecx) : "memory");
                                if ((eax | edx) == 0) {
                                        eax = 0x3u; edx = 0x0u;
                                }
                                regs->rax = (uint64_t)eax;
                                regs->rdx = (uint64_t)edx;
                                regs->rip += 3; // skip XGETBV
                                return;
                        }
                        // If user executed HLT (F4) in ring3, terminate as exit(0)
                        if ((regs->cs & 3) == 3 && rip && rip[0] == 0xF4) {
                                (void)syscall_dispatch(60, 0, 0, 0, 0, 0, 0);
                                for(;;) asm volatile("hlt");
                        }
                }
                if (int_no == 14) {
                        uint64_t cr2 = read_cr2();
                        // If user-mode protection fault on present page, make it user-accessible and resume
                        if (((regs->cs & 3) == 3) && (err & 0x1)) {
                                mmu_mark_user_access(cr2 & ~0xFFFULL);
                                return;
                        }
                        qprintf("PF cr2=%llx err=%llx rip=%llx rflags=%llx cs=%llx ss=%llx rsp=%llx\n",
                                (unsigned long long)cr2,
                                (unsigned long long)err,
                                (unsigned long long)regs->rip,
                                (unsigned long long)regs->rflags,
                                (unsigned long long)regs->cs,
                                (unsigned long long)regs->ss,
                                (unsigned long long)regs->rsp);
                        dump_pt_for(cr2);
                        for (;;) asm volatile("hlt");
                } else if (int_no == 13) {
                        // Handle ring3 HLT as a cooperative yield/exit
                        if ((regs->cs & 3) == 3) {
                                const uint8_t *rip = (const uint8_t*)(uintptr_t)regs->rip;
                                if (rip && rip[0] == 0xF4) { // HLT
                                        (void)syscall_dispatch(60, 0, 0, 0, 0, 0, 0);
                                        for(;;) asm volatile("hlt");
                                }
                                // Fixup TLS: if instruction matches 'mov [rbx+0x2c0], rdx' and rbx is bogus,
                                // set rbx to FS base and resume
                                if (rip && rip[0] == 0x48 && rip[1] == 0x89 && rip[2] == 0x93 && rip[3] == 0xC0 && rip[4] == 0x02 && rip[5] == 0x00 && rip[6] == 0x00) {
                                        uint64_t fsb = rdmsr(MSR_FS_BASE);
                                        if (((fsb >> 47) == 0) || ((fsb >> 47) == 0x1FFFF)) {
                                                regs->rbx = fsb;
                                                return;
                                        }
                                }
                        }
                        qprintf("GPF err=%llx rip=%llx cs=%llx rflags=%llx\n", (unsigned long long)err, (unsigned long long)regs->rip, (unsigned long long)regs->cs, (unsigned long long)regs->rflags);
                        qprintf(" regs: rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx\n",
                                (unsigned long long)regs->rax,
                                (unsigned long long)regs->rbx,
                                (unsigned long long)regs->rcx,
                                (unsigned long long)regs->rdx,
                                (unsigned long long)regs->rsi,
                                (unsigned long long)regs->rdi);
                        qprintf("       rbp=%llx rsp=%llx ss=%llx\n",
                                (unsigned long long)regs->rbp,
                                (unsigned long long)regs->rsp,
                                (unsigned long long)regs->ss);
                        // dump opcode bytes at RIP
                        const uint8_t *ripb = (const uint8_t*)(uintptr_t)regs->rip;
                        if (ripb) {
                                unsigned long long b0=ripb[0], b1=ripb[1], b2=ripb[2], b3=ripb[3];
                                unsigned long long b4=ripb[4], b5=ripb[5], b6=ripb[6], b7=ripb[7];
                                qprintf(" opcode: %02x %02x %02x %02x %02x %02x %02x %02x\n",
                                        b0,b1,b2,b3,b4,b5,b6,b7);
                        }
                        for (;;) asm volatile("hlt");
                } else if (int_no == 8) {
                        qprintf("DF err=%llx rip=%llx\n", (unsigned long long)err, (unsigned long long)regs->rip);
                        for (;;) asm volatile("hlt");
                } else {
                        qprintf("EXC #%u err=%u rip=%llx\n", (unsigned)int_no, (unsigned)err, (unsigned long long)regs->rip);
                        for (;;) asm volatile("hlt");
                }
        } else if (int_no < 48) {
                uint8_t irq = (uint8_t)(int_no - 32);
                if (irq == 0) {
                        pit_tick();
                } else {
                        qprintf("IRQ #%u\n", (unsigned)irq);
                }
                pic_eoi(irq);
        } else if (int_no == 128) {
                qprintf("[int80] syscall nr=%llx\n", (unsigned long long)regs->rax);
        } else {
                qprintf("INT #%u\n", (unsigned)int_no);
        }
}

