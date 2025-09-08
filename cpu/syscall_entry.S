.intel_syntax noprefix
.globl syscall_entry
.extern syscall_dispatch
.extern syscall_kernel_rsp0

syscall_entry:
    // Сохраняем пользовательское состояние в callee-saved регистрах
    // user a4 находится в r10 — сохраним его заранее
    mov r15, r10            // r15 := a4
    mov r14, rsp            // r14 := user RSP
    mov r12, rcx            // r12 := user RIP
    mov r13, r11            // r13 := user RFLAGS
    mov rbx, rdi            // rbx := a1
    mov rbp, rsi            // rbp := a2
    mov r10, rdx            // r10 := a3
    mov r11, r9             // r11 := a6 (временный регистр)

    // Переключаемся на kernel-стек ДО любого его использования
    mov rsp, qword ptr [rip + syscall_kernel_rsp0]
    and rsp, -16

    // Сохраняем callee-saved (будем использовать их свободно)
    push r15
    push r14
    push r13
    push r12
    push rbx
    push rbp
    // Сохраним a5 (ориг. r8) на стеке до перезаписи r8
    push r8

    // Подготовка аргументов SysV для C-диспетчера
    // rax=nr; a1..a6: rbx,rbp,r10,r15,(saved a5 in rsi)->r9,(a6 on stack)
    mov rdi, rax            // num
    mov rsi, rbx            // a1
    mov rdx, rbp            // a2
    mov rcx, r10            // a3
    mov r8,  r15            // a4
    pop  r9                 // a5
    push r11                // a6 (7-й аргумент на стек)
    call syscall_dispatch
    add rsp, 8

    // Восстанавливаем callee-saved
    pop rbp
    pop rbx
    pop r12
    pop r13
    pop r14
    pop r15

    // Возврат в ring3 через IRETQ, используя сохранённые RCX/RSP/RFLAGS
    mov r11, r13
    or  r11, 0x2
    and r11, ~0x4000
    mov rdx, 0x23
    push rdx                // SS (user data)
    push r14                // RSP
    push r11                // RFLAGS
    mov rdx, 0x1b
    push rdx                // CS (user code)
    push r12                // RIP
    iretq


