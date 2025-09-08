#include <stdint.h>
#include <ports.h>
#include <pic.h>

#define PIC1 0x20
#define PIC2 0xA0
#define PIC1_COMMAND PIC1
#define PIC1_DATA (PIC1+1)
#define PIC2_COMMAND PIC2
#define PIC2_DATA (PIC2+1)
#define ICW1_ICW4 0x01
#define ICW1_INIT 0x10
#define ICW4_8086 0x01

// remap the PIC to start at 0x20 and 0x28 'cause we in 64 bit mode
void pic_remap(uint8_t offset1, uint8_t offset2) {
        uint8_t a1 = inb(PIC1_DATA);
        uint8_t a2 = inb(PIC2_DATA);

        outb(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4);
        outb(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);
        outb(PIC1_DATA, offset1);
        outb(PIC2_DATA, offset2);
        outb(PIC1_DATA, 4);
        outb(PIC2_DATA, 2);
        outb(PIC1_DATA, ICW4_8086);
        outb(PIC2_DATA, ICW4_8086);
        outb(PIC1_DATA, a1);
        outb(PIC2_DATA, a2);
}

// pic function to send end of interrupt signal to the PIC
void pic_eoi(uint8_t irq) {
        if (irq >= 8)
                outb(PIC2_COMMAND, 0x20);
        outb(PIC1_COMMAND, 0x20);
}

// pic function to set the mask of the PIC
void pic_set_mask(uint8_t irq) {
        uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
        uint8_t value = inb(port);
        value |= (1 << (irq & 7));
        outb(port, value);
}

// clearing the mask of the PIC
void pic_clear_mask(uint8_t irq) {
        uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
        uint8_t value = inb(port);
        value &= ~(1 << (irq & 7));
        outb(port, value);
}

