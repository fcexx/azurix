#include <stdint.h>
#include <ports.h>
#include <pit.h>
#include <thread.h>
#include <debug.h>

#define PIT_CH0_DATA 0x40
#define PIT_MODE_CMD 0x43

volatile uint64_t pit_ticks = 0;

void pit_init(uint32_t hz) {
        if (hz == 0) hz = 100;
        uint32_t divisor = 1193182 / hz;
        outb(PIT_MODE_CMD, 0x36);
        outb(PIT_CH0_DATA, (uint8_t)(divisor & 0xFF));
        outb(PIT_CH0_DATA, (uint8_t)((divisor >> 8) & 0xFF));
}

void pit_tick(void) {
        pit_ticks++;
        thread_yield();
}


