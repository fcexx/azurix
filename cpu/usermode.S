.intel_syntax noprefix
.globl enter_usermode
enter_usermode:
    mov rax, rdi        # entry
    mov rcx, rsi        # user_sp
    # Prepare stack frame for iretq
    # User data segment selector
    mov dx, 0x23        # GDT_SEL_USER_DATA
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx
    # Push user SS, RSP, RFLAGS, CS, RIP
    pushq 0x23
    push rcx
    pushfq
    or qword ptr [rsp], 0x200      # ensure IF=1
    pushq 0x1b                     # GDT_SEL_USER_CODE
    push rax
    iretq


