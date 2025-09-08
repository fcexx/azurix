#include <stdint.h>
#include <video.h>
#include <stdint.h>
#include <ports.h>

static volatile unsigned char *vga_buffer = VGA_BUFFER;
static uint16_t vga_width = VGA_DEFAULT_WIDTH;
static uint16_t vga_height = VGA_DEFAULT_HEIGHT;
static uint16_t vga_x = 0;
static uint16_t vga_y = 0;
static uint8_t vga_color = 0x07;

static void vga_scroll(void) {
        if (vga_y < vga_height)
                return;
        uint32_t row_bytes = (uint32_t)vga_width * 2;
        uint32_t from = row_bytes;
        uint32_t to = 0;
        uint32_t count = (uint32_t)(vga_height - 1) * row_bytes;
        for (uint32_t i = 0; i < count; i++)
                vga_buffer[to + i] = vga_buffer[from + i];
        uint32_t last = (uint32_t)(vga_height - 1) * row_bytes;
        for (uint32_t i = 0; i < row_bytes; i += 2) {
                vga_buffer[last + i] = ' ';
                vga_buffer[last + i + 1] = vga_color;
        }
        vga_y = vga_height - 1;
}

static void vga_update_cursor(void) {
        uint16_t pos = (uint16_t)(vga_y * vga_width + vga_x);
        outb(0x3D4, 0x0F);
        outb(0x3D5, (uint8_t)(pos & 0xFF));
        outb(0x3D4, 0x0E);
        outb(0x3D5, (uint8_t)((pos >> 8) & 0xFF));
}

void vga_init(uint64_t addr, uint16_t width, uint16_t height) {
        vga_buffer = addr ? (volatile unsigned char*)(uintptr_t)addr : VGA_BUFFER;
        vga_width = width ? width : VGA_DEFAULT_WIDTH;
        vga_height = height ? height : VGA_DEFAULT_HEIGHT;
        vga_x = 0;
        vga_y = 0;
        vga_color = 0x07;
        vga_clear();
        vga_update_cursor();
}

void vga_clear(void) {
        uint32_t total = (uint32_t)vga_width * (uint32_t)vga_height;
        for (uint32_t i = 0; i < total; i++) {
                vga_buffer[i * 2] = ' ';
                vga_buffer[i * 2 + 1] = vga_color;
        }
        vga_x = 0;
        vga_y = 0;
        vga_update_cursor();
}

void vga_set_color(uint8_t color) {
        vga_color = color;
}

void vga_putc(char c) {
        if (c == '\n') {
                vga_x = 0;
                vga_y++;
                vga_scroll();
                vga_update_cursor();
                return;
        }
        if (c == '\r') {
                vga_x = 0;
                vga_update_cursor();
                return;
        }
        if (c == '\t') {
                uint16_t nx = (uint16_t)((vga_x + 8) & ~7);
                if (nx >= vga_width) {
                        vga_x = 0;
                        vga_y++;
                        vga_scroll();
                } else {
                        vga_x = nx;
                }
                vga_update_cursor();
                return;
        }
        if (c == '\b') {
                if (vga_x > 0) {
                        vga_x--;
                        uint32_t off = ((uint32_t)vga_y * vga_width + vga_x) * 2;
                        vga_buffer[off] = ' ';
                        vga_buffer[off + 1] = vga_color;
                }
                vga_update_cursor();
                return;
        }
        uint32_t off = ((uint32_t)vga_y * vga_width + vga_x) * 2;
        vga_buffer[off] = (unsigned char)c;
        vga_buffer[off + 1] = vga_color;
        vga_x++;
        if (vga_x >= vga_width) {
                vga_x = 0;
                vga_y++;
                vga_scroll();
        }
        vga_update_cursor();
}

void vga_write(const char *s) {
        while (*s)
                vga_putc(*s++);
}

void vga_move_cursor(uint16_t x, uint16_t y) {
        if (x >= vga_width)
                x = vga_width - 1;
        if (y >= vga_height)
                y = vga_height - 1;
        vga_x = x;
        vga_y = y;
        vga_update_cursor();
}

