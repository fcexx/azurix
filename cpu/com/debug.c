#include <stdint.h>
#include <stdarg.h>
#include <ports.h>
#include <debug.h>
#include <stdint.h>

static char buf[32];
static char d[2];

static void qputc_internal(char c) {
        outb(0xE9, (uint8_t)c);
}

static void qwrite_ansi(const char *s) {
        while (*s) {
                unsigned char c = (unsigned char)*s++;
                if (c == '\x1b' && *s == '[') {
                        // swallow until command byte (m) for SGR
                        ++s;
                        while (*s) {
                                unsigned char ch = (unsigned char)*s++;
                                if (ch >= '0' && ch <= '9') continue;
                                if (ch == ';') continue;
                                if (ch == 'm') break;
                                break;
                        }
                        continue;
                }
                qputc_internal((char)c);
        }
}

static void qputhex(unsigned long v, int upper) {
        int started = 0;
        for (int n = (int)(sizeof(unsigned long) * 2 - 1); n >= 0; --n) {
                unsigned int nib = (v >> (n * 4)) & 0xF;
                if (!started && nib == 0 && n != 0)
                        continue;
                started = 1;
                d[0] = (char)(nib < 10 ? '0' + nib : (upper ? 'A' : 'a') + (nib - 10));
                qputc_internal(d[0]);
        }
}

static void qputhex_u64_width(unsigned long long v, int upper, int width, int zero_pad) {
        char tmp[32];
        int pos = 0;
        if (v == 0) {
                tmp[pos++] = '0';
        } else {
                while (v && pos < (int)sizeof(tmp)) {
                        unsigned int nib = (unsigned int)(v & 0xFULL);
                        tmp[pos++] = (char)(nib < 10 ? '0' + nib : (upper ? 'A' : 'a') + (nib - 10));
                        v >>= 4;
                }
        }
        int pad = (width > pos) ? (width - pos) : 0;
        while (pad-- > 0)
                qputc_internal(zero_pad ? '0' : ' ');
        while (pos)
                qputc_internal(tmp[--pos]);
}

static void qputdec(long v) {
        int i = 0;
        if (v == 0) {
                qputc_internal('0');
                return;
        }
        if (v < 0) {
                qputc_internal('-');
                v = -v;
        }
        while (v && i < (int)sizeof(buf)) {
                buf[i++] = (char)('0' + (v % 10));
                v /= 10;
        }
        while (i)
                qputc_internal(buf[--i]);
}

static void qputudec_u64(unsigned long long v) {
        int i = 0;
        if (v == 0) {
                qputc_internal('0');
                return;
        }
        while (v && i < (int)sizeof(buf)) {
                buf[i++] = (char)('0' + (char)(v % 10));
                v /= 10ULL;
        }
        while (i)
                qputc_internal(buf[--i]);
}

static void qputhex_u64(unsigned long long v, int upper) {
        int started = 0;
        for (int n = (int)(sizeof(unsigned long long) * 2 - 1); n >= 0; --n) {
                unsigned int nib = (unsigned int)((v >> (n * 4)) & 0xFULL);
                if (!started && nib == 0 && n != 0)
                        continue;
                started = 1;
                d[0] = (char)(nib < 10 ? '0' + nib : (upper ? 'A' : 'a') + (nib - 10));
                qputc_internal(d[0]);
        }
}

static void qputudec_u64_width(unsigned long long v, int width, int zero_pad) {
        char tmp[32];
        int pos = 0;
        if (v == 0) {
                tmp[pos++] = '0';
        } else {
                while (v && pos < (int)sizeof(tmp)) {
                        tmp[pos++] = (char)('0' + (char)(v % 10ULL));
                        v /= 10ULL;
                }
        }
        int pad = (width > pos) ? (width - pos) : 0;
        while (pad-- > 0)
                qputc_internal(zero_pad ? '0' : ' ');
        while (pos)
                qputc_internal(tmp[--pos]);
}

void qputc(char c) {
        qputc_internal(c);
}

void qwrite(const char *s) {
        qwrite_ansi(s);
}

void qprintf(const char *format, ...) {
        va_list ap;
        va_start(ap, format);
        for (const char *p = format; *p; ++p) {
                if (*p != '%') {
                        qputc_internal(*p);
                        continue;
                }
                ++p;
                if (!*p)
                        break;
                int zero_pad = 0;
                int width = 0;
                // flags
                if (*p == '0') { zero_pad = 1; ++p; }
                // width (digits)
                while (*p >= '0' && *p <= '9') { width = width * 10 + (*p - '0'); ++p; }
                int len_l = 0;
                while (*p == 'l') {
                        ++len_l;
                        ++p;
                }
                if (*p == 's') {
                        const char *s = va_arg(ap, const char*);
                        if (!s)
                                s = "(null)";
                        qwrite_ansi(s);
                } else if (*p == 'c') {
                        char c = (char)va_arg(ap, int);
                        qputc_internal(c);
                } else if (*p == 'd' || *p == 'i') {
                        if (len_l >= 2) {
                                long long v = va_arg(ap, long long);
                                if (v == 0) {
                                        qputc_internal('0');
                                } else {
                                        if (v < 0) {
                                                qputc_internal('-');
                                                v = -v;
                                        }
                                        qputudec_u64_width((unsigned long long)v, width, zero_pad);
                                }
                        } else if (len_l == 1) {
                                long v = va_arg(ap, long);
                                if (v < 0) { qputc_internal('-'); qputudec_u64_width((unsigned long long)(-v), width, zero_pad); }
                                else qputudec_u64_width((unsigned long long)v, width, zero_pad);
                        } else {
                                int v = va_arg(ap, int);
                                if (v < 0) { qputc_internal('-'); qputudec_u64_width((unsigned long long)(-v), width, zero_pad); }
                                else qputudec_u64_width((unsigned long long)v, width, zero_pad);
                        }
                } else if (*p == 'u') {
                        if (len_l >= 2) {
                                unsigned long long v = va_arg(ap, unsigned long long);
                                qputudec_u64_width(v, width, zero_pad);
                        } else if (len_l == 1) {
                                unsigned long v = va_arg(ap, unsigned long);
                                qputudec_u64_width((unsigned long long)v, width, zero_pad);
                        } else {
                                unsigned int v = va_arg(ap, unsigned int);
                                qputudec_u64_width((unsigned long long)v, width, zero_pad);
                        }
                } else if (*p == 'x' || *p == 'X' || *p == 'p') {
                        int upper = (*p == 'X');
                        if (*p == 'p') {
                                qputc_internal('0');
                                qputc_internal('x');
                                unsigned long v = (unsigned long)va_arg(ap, void*);
                                if (sizeof(unsigned long) == sizeof(unsigned long long))
                                        qputhex_u64_width((unsigned long long)v, upper, (width ? width : (int)(sizeof(unsigned long)*2)), 1);
                                else
                                        qputhex_u64_width((unsigned long long)(unsigned long)v, upper, (width ? width : (int)(sizeof(unsigned long)*2)), 1);
                        } else {
                                if (len_l >= 2) {
                                        unsigned long long v = va_arg(ap, unsigned long long);
                                        qputhex_u64_width(v, upper, width, zero_pad);
                                } else if (len_l == 1) {
                                        unsigned long v = va_arg(ap, unsigned long);
                                        qputhex_u64_width((unsigned long long)v, upper, width, zero_pad);
                                } else {
                                        unsigned int v = va_arg(ap, unsigned int);
                                        qputhex_u64_width((unsigned long long)v, upper, width, zero_pad);
                                }
                        }
                } else if (*p == '%') {
                        qputc_internal('%');
                } else {
                        qputc_internal('%');
                        qputc_internal(*p);
                }
        }
        va_end(ap);
}