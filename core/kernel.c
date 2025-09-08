#include <stdint.h>
#include <video.h>
#include <gdt.h>
#include <idt.h>
#include <interrupts.h>
#include <pit.h>
#include <syscall.h>
#include <pic.h>
#include <debug.h>
#include <thread.h>
#include <mmu.h>
#include <modules.h>
#include <cpio.h>
#include <fs.h>
#include <init.h>
#include <msr.h>
static uint8_t fault_ist_stack[16384] __attribute__((aligned(16)));
static uint8_t syscall_stack[16384] __attribute__((aligned(16)));

void thread_test() {
        for (;;) {
                qprintf("[test] Hello, World!\n");
                thread_yield();
        }
}

void kernel_main(uint64_t magic, uint64_t multiboot_info) {
	init_video(multiboot_info);
        kprintf("[grub] kernel loadad at 0x%x\n", (uint64_t)kernel_main);
        kprintf("[grub] magic: 0x%x", magic);
        qprintf("[boot] mbi=0x%016llx\n", multiboot_info);
        
        qprintf("[boot] gdt_init()\n");
        gdt_init();
        // Set IST1 to a known-good kernel stack to survive #PF/#DF during early bringup
        qprintf("[boot] gdt_set_ist()\n");
        gdt_set_ist(1, (uint64_t)(fault_ist_stack + sizeof(fault_ist_stack)));
        // Set RSP0 for SYSCALL to land on a valid kernel stack and mirror to global used by asm entry
        uint64_t rsp0 = (uint64_t)(syscall_stack + sizeof(syscall_stack));
        qprintf("[boot] gdt_set_kernel_stack()\n");
        gdt_set_kernel_stack(rsp0);
        extern uint64_t syscall_kernel_rsp0;
        syscall_kernel_rsp0 = rsp0;
        qprintf("[boot] interrupts_init()\n");
        interrupts_init();
        // Parse multiboot and initrd BEFORE paging resets identity map
        qprintf("[boot] parse_multiboot2_info()\n");
        parse_multiboot2_info(multiboot_info);
        qprintf("[boot] print_modules_info()\n");
        print_modules_info();
        qprintf("[boot] paging_init()\n");
        paging_init();
        qprintf("[boot] paging done\n");
        
        qprintf("[boot] heap_init()\n");
        heap_init();
        qprintf("[boot] heap done\n");
        
        

        qprintf("[boot] thread_init()\n");
        thread_init();
        qprintf("[boot] vfs_init()\n");
        vfs_init();
        qprintf("[boot] syscall_init()\n");
        syscall_init();
        qprintf("[boot] pit_init()\n");
        pit_init(1000);
        asm volatile("sti");
        // Enable SYSCALL/SYSRET and NXE
        qprintf("[boot] program MSRs\n");
        uint64_t efer = rdmsr(MSR_EFER);
        efer |= 1; // SCE
        efer |= (1ULL<<11); // NXE
        wrmsr(MSR_EFER, efer);
        // STAR: kernelCS in bits 47:32; userCS field must be (USER_CS - 16) per SYSRET encoding
        uint64_t star = ((uint64_t)GDT_SEL_KERNEL_CODE << 32) | ((uint64_t)(GDT_SEL_USER_CODE - 16) << 48);
        wrmsr(MSR_STAR, star);
        extern void syscall_entry(void);
        wrmsr(MSR_LSTAR, (uint64_t)(uintptr_t)&syscall_entry);
        wrmsr(MSR_FMASK, (1ULL<<9) | (1ULL<<10));
        {
                uint64_t cr0, cr4;
                asm volatile ("mov %%cr0, %0" : "=r"(cr0));
                cr0 &= ~(1ULL<<2);
                cr0 |= (1ULL<<1);
                asm volatile ("mov %0, %%cr0" :: "r"(cr0) : "memory");
                uint32_t a,b,c,d;
                asm volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
                int has_xsave = (c & (1u<<26)) != 0;
                int has_osxsave = (c & (1u<<27)) != 0;
                int has_avx = (c & (1u<<28)) != 0;
                asm volatile ("mov %%cr4, %0" : "=r"(cr4));
                cr4 |= (1ULL<<9) | (1ULL<<10);
                if (has_xsave) cr4 |= (1ULL<<18);
                asm volatile ("mov %0, %%cr4" :: "r"(cr4) : "memory");
                asm volatile ("fninit");
                if (has_osxsave) {
                        uint32_t xcr0_lo = 0x3u | (has_avx ? 0x4u : 0);
                        uint32_t xcr0_hi = 0u;
                        uint32_t xcr = 0;
                        asm volatile ("xsetbv" :: "c"(xcr), "a"(xcr0_lo), "d"(xcr0_hi));
                }
        }
        // Базовые ФС монтируются ядром
        qprintf("[boot] vfs_mount /\n");
        vfs_mount("/", tmpfs_create_root());
        qprintf("[boot] vfs_mount /dev\n");
        vfs_mount("/dev", devfs_create_root());
        qprintf("[boot] vfs_mount /proc\n");
        vfs_mount("/proc", procfs_create_root());
        qprintf("[boot] vfs_mount /sys\n");
        vfs_mount("/sys", sysfs_create_root());

        // Дальше — userspace init
        qprintf("[boot] userspace init\n");
        init_stage_mount_from_userspace();
        init_parse_and_exec();
        //vfs_print_list("/");
        
        kprintf("\n\033[97mHello, azurix!");
        for (;;);
}
