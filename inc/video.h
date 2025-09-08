#pragma once

#include <stdint.h>

#define VGA_DEFAULT_WIDTH 80
#define VGA_DEFAULT_HEIGHT 25

#define VGA_BUFFER ((volatile unsigned char*)0xb8000)
#define VGA_DEFAULT_BUFFER_WIDTH (VGA_DEFAULT_WIDTH * 2)
#define VGA_DEFAULT_BUFFER_HEIGHT (VGA_DEFAULT_HEIGHT * 2)

#define VIDEO_TEXT_VGA MULTIBOOT2_FRAMEBUFFER_TYPE_EGA_TEXT
#define VIDEO_VBE MULTIBOOT2_FRAMEBUFFER_TYPE_RGB

void init_video(uint64_t mbprt);
void plot_pixel(uint32_t x, uint32_t y, uint32_t color);
void clear_screen(uint32_t color);


void kprintf(const char *format, ...);

void vga_init(uint64_t addr, uint16_t width, uint16_t height);
void vga_clear(void);
void vga_set_color(uint8_t color);
void vga_putc(char c);
void vga_write(const char *s);
void vga_move_cursor(uint16_t x, uint16_t y);