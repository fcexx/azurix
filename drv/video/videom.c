#include <video.h>
#include <ports.h>
#include <stdint.h>
#include <stdarg.h>
#include <mb2.h>
#include <debug.h>

static int vga_used = 0, 
           vbe_used = 0;

static int video_width = 0, video_heigh = 0;


static uint64_t video_addr = 0;

static char buf[512];
static uint8_t ansi_default_attr = 0x07;

static void vga_write_ansi(const char *s) {
        uint8_t attr = ansi_default_attr;
        vga_set_color(attr);
        while (*s) {
                unsigned char c = (unsigned char)*s++;
                if (c == '\x1b' && *s == '[') {
                        ++s;
                        int params[8];
                        int pcount = 0;
                        int cur = 0;
                        int have = 0;
                        while (*s) {
                                unsigned char ch = (unsigned char)*s++;
                                if (ch >= '0' && ch <= '9') {
                                        cur = cur * 10 + (ch - '0');
                                        have = 1;
                                        continue;
                                }
                                if (ch == ';') {
                                        if (pcount < 8) params[pcount++] = have ? cur : 0;
                                        cur = 0; have = 0;
                                        continue;
                                }
                                if (ch == 'm') {
                                        if (pcount < 8) params[pcount++] = have ? cur : (pcount ? 0 : 0);
                                        if (pcount == 0) params[pcount++] = 0;
                                        for (int i = 0; i < pcount; ++i) {
                                                int code = params[i];
                                                if (code == 0) {
                                                        attr = ansi_default_attr;
                                                } else if (code == 1) {
                                                        attr |= 0x08;
                                                } else if (code == 22) {
                                                        attr &= (uint8_t)~0x08;
                                                } else if (code >= 30 && code <= 37) {
                                                        uint8_t fg = (uint8_t)(code - 30);
                                                        attr = (uint8_t)((attr & 0xF0) | (fg & 0x07) | (attr & 0x08));
                                                } else if (code == 39) {
                                                        attr = (uint8_t)((attr & 0xF0) | (ansi_default_attr & 0x0F));
                                                } else if (code >= 40 && code <= 47) {
                                                        uint8_t bg = (uint8_t)(code - 40);
                                                        attr = (uint8_t)((attr & 0x0F) | ((bg & 0x07) << 4));
                                                } else if (code == 49) {
                                                        attr = (uint8_t)(((ansi_default_attr >> 4) << 4) | (attr & 0x0F));
                                                } else if (code >= 90 && code <= 97) {
                                                        uint8_t fg = (uint8_t)(code - 90);
                                                        attr = (uint8_t)((attr & 0xF0) | 0x08 | (fg & 0x07));
                                                }
                                        }
                                        vga_set_color(attr);
                                        break;
                                }
                                // Unsupported sequence, abort
                                break;
                        }
                        continue;
                }
                vga_putc((char)c);
        }
}

//static void put_char_at(uint32_t x, uint32_t y, char c, uint8_t color);
static void parse_mb2(uint64_t mb2) {
        struct multiboot2_tag* tag;
                
        for (tag = (struct multiboot2_tag*)(mb2 + 8);
                tag->type != 0;
                tag = (struct multiboot2_tag*)((uint8_t*)tag + ((tag->size + 7) & ~7))) {
            
                switch (tag->type) {
                        case 8: {
                                struct multiboot2_tag_framebuffer* fb_tag = (struct multiboot2_tag_framebuffer*)tag;
                                if (fb_tag->framebuffer_type == MULTIBOOT2_FRAMEBUFFER_TYPE_EGA_TEXT) {
                                        qprintf("Found TEXT VGA framebuffer\n");
                                        vga_used = 1;
                                        video_addr = fb_tag->framebuffer_addr;
                                        video_width = fb_tag->framebuffer_width;
                                        video_heigh = fb_tag->framebuffer_height;
                                } else {
                                        qprintf("Found VBE framebuffer type: %u\n", fb_tag->framebuffer_type);
                                        vbe_used = 1;
                                        video_addr = fb_tag->framebuffer_addr;
                                        video_width = fb_tag->framebuffer_width;
                                        video_heigh = fb_tag->framebuffer_height;
                                }
                                break;
                        }
                }
        }
}

void init_video(uint64_t mbprt) {
        parse_mb2(mbprt);
        if (vga_used)
                vga_init(video_addr, video_width ? video_width : VGA_DEFAULT_WIDTH, video_heigh ? video_heigh : VGA_DEFAULT_HEIGHT);
}

void kprintf(const char *format, ...) {
        if (vga_used) {
                va_list ap;
                va_start(ap, format);
                int i = 0;
                for (const char *p = format; *p && i < (int)(sizeof(buf) - 1); ++p) {
                        if (*p != '%') {
                                buf[i++] = *p;
                                continue;
                        }
                        ++p;
                        if (!*p)
                                break;
                        if (*p == 's') {
                                const char *s = va_arg(ap, const char*);
                                if (!s)
                                        s = "(null)";
                                while (*s && i < (int)(sizeof(buf) - 1))
                                        buf[i++] = *s++;
                        } else if (*p == 'c') {
                                char c = (char)va_arg(ap, int);
                                buf[i++] = c;
                        } else if (*p == 'd' || *p == 'i') {
                                long v = va_arg(ap, int);
                                char tmp[32];
                                int ti = 0;
                                int neg = 0;
                                if (v < 0) {
                                        neg = 1;
                                        v = -v;
                                }
                                do {
                                        tmp[ti++] = (char)('0' + (v % 10));
                                        v /= 10;
                                } while (v && ti < (int)sizeof(tmp));
                                if (neg && i < (int)(sizeof(buf) - 1))
                                        buf[i++] = '-';
                                while (ti && i < (int)(sizeof(buf) - 1))
                                        buf[i++] = tmp[--ti];
                        } else if (*p == 'u') {
                                unsigned long v = va_arg(ap, unsigned int);
                                char tmp[32];
                                int ti = 0;
                                if (v == 0) {
                                        buf[i++] = '0';
                                } else {
                                        do {
                                                tmp[ti++] = (char)('0' + (v % 10));
                                                v /= 10;
                                        } while (v && ti < (int)sizeof(tmp));
                                        while (ti && i < (int)(sizeof(buf) - 1))
                                                buf[i++] = tmp[--ti];
                                }
                        } else if (*p == 'l' && *(p+1) == 'l' && *(p+2) == 'u') {
                                p += 2;
                                unsigned long long v = va_arg(ap, unsigned long long);
                                char tmp[32];
                                int ti = 0;
                                if (v == 0) {
                                        buf[i++] = '0';
                                } else {
                                        do {
                                                tmp[ti++] = (char)('0' + (v % 10ULL));
                                                v /= 10ULL;
                                        } while (v && ti < (int)sizeof(tmp));
                                        while (ti && i < (int)(sizeof(buf) - 1))
                                                buf[i++] = tmp[--ti];
                                }
                        } else if (*p == 'o') {
                                unsigned long v = (unsigned long)va_arg(ap, unsigned int);
                                char tmp[32];
                                int ti = 0;
                                if (v == 0) {
                                        buf[i++] = '0';
                                } else {
                                        do {
                                                tmp[ti++] = (char)('0' + (v & 7));
                                                v >>= 3;
                                        } while (v && ti < (int)sizeof(tmp));
                                        while (ti && i < (int)(sizeof(buf) - 1))
                                                buf[i++] = tmp[--ti];
                                }
                        } else if (*p == 'x' || *p == 'X' || *p == 'p') {
                                unsigned long v = (*p == 'p') ? (unsigned long)va_arg(ap, void*) : (unsigned long)va_arg(ap, unsigned int);
                                buf[i++] = '0';
                                if (i < (int)(sizeof(buf) - 1))
                                        buf[i++] = 'x';
                                int shift = (int)(sizeof(unsigned long) * 2 - 1);
                                int started = 0;
                                for (int n = shift; n >= 0 && i < (int)(sizeof(buf) - 1); --n) {
                                        unsigned int nib = (v >> (n * 4)) & 0xF;
                                        if (!started && nib == 0 && n != 0)
                                                continue;
                                        started = 1;
                                        buf[i++] = (char)(nib < 10 ? '0' + nib : ((*p == 'X') ? 'A' : 'a') + (nib - 10));
                                }
                        } else if (*p == '%') {
                                buf[i++] = '%';
                        } else {
                                buf[i++] = '%';
                                if (i < (int)(sizeof(buf) - 1))
                                        buf[i++] = *p;
                        }
                }
                buf[i] = '\0';
                va_end(ap);
                vga_write_ansi(buf);
        }
        else if (vbe_used) {

        }
        else return;
}
