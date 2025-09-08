#pragma once
#include <stdint.h>

typedef uint64_t (*syscall_fn_t)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

void syscall_init(void);
uint64_t syscall_dispatch(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6);

// Globals used by syscall_entry.S
extern uint64_t syscall_kernel_rsp0;
extern uint64_t syscall_saved_user_rsp;
extern uint64_t syscall_saved_user_rcx;
extern uint64_t syscall_saved_user_r11;

enum {
        SYS_read  = 0,
        SYS_write = 1,
        SYS_open  = 2,
        SYS_close = 3,
        SYS_exit  = 60,
};


