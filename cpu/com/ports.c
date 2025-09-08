#include <stdint.h>
#include <ports.h>
#include <stdint.h>

static inline void io_wait(void) {
        outb(0x80, 0);
}

void outb(uint16_t port, uint8_t value) {
        asm volatile("outb %0, %1" : : "a" (value), "Nd" (port));
}

uint8_t inb(uint16_t port) {
        uint8_t value;
        asm volatile("inb %1, %0" : "=a" (value) : "Nd" (port));
        return value;
}

void outw(uint16_t port, uint16_t value) {
        asm volatile("outw %0, %1" : : "a" (value), "Nd" (port));
}

uint16_t inw(uint16_t port) {
        uint16_t value;
        asm volatile("inw %1, %0" : "=a" (value) : "Nd" (port));
        return value;
}

void outl(uint16_t port, uint32_t value) {
        asm volatile("outl %0, %1" : : "a" (value), "Nd" (port));
}

uint32_t inl(uint16_t port) {
        uint32_t value;
        asm volatile("inl %1, %0" : "=a" (value) : "Nd" (port));
        return value;
}

void outsb(uint16_t port, const void *addr, uint32_t count) {
        asm volatile("outsb" : : "D" (port), "S" (addr), "c" (count));
}

void insb(uint16_t port, void *addr, uint32_t count) {
        asm volatile("insb" : : "D" (port), "S" (addr), "c" (count));
}