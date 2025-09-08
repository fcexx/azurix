#include <thread.h>
#include <mmu.h>
#include <pit.h>
#include <debug.h>
#include <video.h>
#include <string.h>

#define MAX_THREADS 32
static thread_t* threads[MAX_THREADS];
static int thread_count = 0;
static thread_t* current = NULL;

static thread_t main_thread;

static int init = 0;

// Объявления внешних переменных для отслеживания переключений потоков
extern uint64_t pit_ticks;

void thread_init() {
        memset(&main_thread, 0, sizeof(main_thread));
        main_thread.state = THREAD_RUNNING;
        main_thread.tid = 0;
        main_thread.sleep_until = 0;
        current = &main_thread;
        threads[0] = &main_thread;
        thread_count = 1;
        strncpy(main_thread.name, "idle", sizeof(main_thread.name));
        init = 1;
        kprintf("[thread] idle thread created with pid %d\n", main_thread.tid);
}

// для старта потока
static void thread_trampoline(void) {
        // If user mode is requested for this thread (ring==3), perform iret to user
        thread_t* self = thread_current();
        if (self && self->ring == 3) {
            uint64_t ss = self->user_ss;
            uint64_t rsp = self->user_stack;
            uint64_t rflags = self->user_rflags ? self->user_rflags : 0x202ULL;
            uint64_t cs = self->user_cs;
            uint64_t rip = self->user_rip;
            __asm__ __volatile__(
                    "pushq %q0\n"
                    "pushq %q1\n"
                    "pushq %q2\n"
                    "pushq %q3\n"
                    "pushq %q4\n"
                    "iretq\n"
                    : : "r"(ss), "r"(rsp), "r"(rflags), "r"(cs), "r"(rip)
                    : "memory"
            );
        }
        // Fallback: kernel entry stored in r12
        void (*entry)(void);
        __asm__ __volatile__("movq %%r12, %0" : "=r"(entry)); // entry = r12
        if (entry) entry();
        for (;;) __asm__("hlt");
}

thread_t* thread_create(void (*entry)(void), const char* name) {
        if (thread_count >= MAX_THREADS) return NULL;
        thread_t* t = (thread_t*)kmalloc(sizeof(thread_t));
        if (!t) return NULL;
        memset(t, 0, sizeof(thread_t));
        t->kernel_stack = (uint64_t)kmalloc(8192 + 16) + 8192;
        uint64_t* stack = (uint64_t*)t->kernel_stack;
        stack[-1] = (uint64_t)thread_trampoline; // ret пойдёт на trampoline
        t->context.rsp = (uint64_t)&stack[-1];
        t->context.r12 = (uint64_t)entry; // entry передаётся через r12
        t->context.rflags = 0x202;
        t->user_rflags = 0;
        t->user_cs = 0;
        t->user_ss = 0;
        t->state = THREAD_READY;
        t->sleep_until = 0;
        t->tid = thread_count;
        strncpy(t->name, name, sizeof(t->name));
        threads[thread_count++] = t;
        kprintf("[thread] created thread '%s' with pid %d\n", t->name, t->tid);
        return t;
}

thread_t* thread_current() {
        return current;
}

void thread_yield() {
        if (init) thread_schedule();
}

void thread_stop(int pid) {
        for (int i = 0; i < thread_count; ++i) {
            if (threads[i] && threads[i]->tid == pid && threads[i]->state != THREAD_TERMINATED) {
                    threads[i]->state = THREAD_TERMINATED;
                    return;
            }
        }
}

void thread_block(int pid) {
        for (int i = 0; i < thread_count; ++i) {
            if (threads[i] && threads[i]->tid == pid && threads[i]->state != THREAD_BLOCKED) {
                    threads[i]->state = THREAD_BLOCKED;
                    return;
            }
        }
}

void thread_sleep(uint32_t ms) {
        if (ms == 0) return;
        
        // Вычисляем время пробуждения (в тиках таймера)
        // Таймер работает на частоте 1000 Гц, поэтому 1 мс = 1 тик
        current->sleep_until = pit_ticks + ms;
        current->state = THREAD_SLEEPING;
        
        // Переключаемся на другой поток
        thread_yield();
}

void thread_schedule() {
        // Сначала проверяем спящие потоки
        for (int i = 0; i < thread_count; ++i) {
            if (threads[i] && threads[i]->state == THREAD_SLEEPING) {
                    if (pit_ticks >= threads[i]->sleep_until) {
                        threads[i]->state = THREAD_READY;
                    }
            }
        }
        
        // kprintf("thread_schedule: current=%s state=%d thread_count=%d\n", 
        //         current ? current->name : "NULL", 
        //         current ? current->state : -1, thread_count);
        
        // Если текущий поток завершён, немедленно переключаемся
        if (current && current->state == THREAD_TERMINATED) {
            for (int i = 0; i < thread_count; ++i) {
                    if (threads[i] && (threads[i]->state == THREAD_READY || threads[i]->state == THREAD_RUNNING)) {
                        thread_t* prev = current;
                        current = threads[i];
                        current->state = THREAD_RUNNING;
                        if (prev && prev != current) {
                                context_switch(&prev->context, &current->context);
                                current->state = THREAD_RUNNING;
                        }
                        return;
                    }
            }
            // Никого не нашли — переключаемся на idle (threads[0])
            if (threads[0] && threads[0]->state != THREAD_TERMINATED) {
                    thread_t* prev = current;
                    current = threads[0];
                    current->state = THREAD_RUNNING;
                    if (prev && prev != current) {
                        context_switch(&prev->context, &current->context);
                        current->state = THREAD_RUNNING;
                    }
            }
            return;
        }
        
        int next = (current->tid + 1) % thread_count;
        for (int i = 0; i < thread_count; ++i) {
            int idx = (next + i) % thread_count;
            if (!threads[idx]) continue;
            if (threads[idx]->state == THREAD_READY) {
                    thread_t* prev = current;
                    current = threads[idx];
                    current->state = THREAD_RUNNING;
                    if (prev->state != THREAD_SLEEPING && prev->state != THREAD_TERMINATED) {
                        prev->state = THREAD_READY;
                    }
                    context_switch(&prev->context, &current->context);
                    current->state = THREAD_RUNNING;
                    return;
            }
        }
        // Если не нашли никого, а текущий не RUNNING — перейти на idle
        if (current->state != THREAD_RUNNING) {
            if (threads[0] && threads[0]->state != THREAD_TERMINATED) {
                    thread_t* prev = current;
                    current = threads[0];
                    current->state = THREAD_RUNNING;
                    if (prev && prev != current) {
                        context_switch(&prev->context, &current->context);
                        current->state = THREAD_RUNNING;
                    }
            }
        }
        
        // Если нет готовых потоков, убедимся что текущий в правильном состоянии
        if (current && current->state != THREAD_RUNNING) {
            current->state = THREAD_RUNNING;
        }
}

void thread_unblock(int pid) {
        for (int i = 0; i < thread_count; ++i) {
            if (threads[i] && threads[i]->tid == pid && threads[i]->state == THREAD_BLOCKED) {
                    threads[i]->state = THREAD_READY;
                    return;
            }
        }
}

// get thread info by pid
thread_t* thread_get(int pid) {
        for (int i = 0; i < thread_count; ++i) {
            if (threads[i] && threads[i]->tid == pid) {
                    return threads[i];
            }
        }
        return NULL;
}

int thread_get_pid(const char* name) {
        for (int i = 0; i < thread_count; ++i) {
            if (threads[i] && strcmp(threads[i]->name, name) == 0) {
                    return threads[i]->tid;
            }
        }
        return -1;
}

int thread_get_state(int pid) {
        for (int i = 0; i < thread_count; ++i) {
            if (threads[i] && threads[i]->tid == pid) {
                    return threads[i]->state;
            }
        }
        return -1;
}

int thread_get_count() {
        return thread_count;
}

int scheduler_enabled() { return init; }