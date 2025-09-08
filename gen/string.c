#include <string.h>
#include <stdint.h>

void *memset(void *s, int c, size_t n) {
        uint8_t *p = (uint8_t*)s;
        if (!p) { extern void kprintf(const char*, ...); kprintf("[memset] null ptr s=%p n=%u\n", s, (unsigned)n); }
        for (size_t i = 0; i < n; i++) {
                p[i] = (uint8_t)c;
        }
        return s;
}

void *memcpy(void *dest, const void *src, size_t n) {
        uint8_t *d = (uint8_t*)dest;
        const uint8_t *s = (const uint8_t*)src;
        if (!d || !s) { extern void kprintf(const char*, ...); kprintf("[memcpy] null ptr d=%p s=%p n=%u\n", d, s, (unsigned)n); }
        for (size_t i = 0; i < n; i++) {
                d[i] = s[i];
        }
        return dest;
}

int memcmp(const void *s1, const void *s2, size_t n) {
        const uint8_t *p1 = (const uint8_t*)s1;
        const uint8_t *p2 = (const uint8_t*)s2;
        for (size_t i = 0; i < n; i++) {
                if (p1[i] < p2[i]) return -1;
                if (p1[i] > p2[i]) return 1;
        }
        return 0;
}

size_t strlen(const char *s) {
        size_t len = 0;
        while (s[len]) len++;
        return len;
}

char *strcpy(char *dest, const char *src) {
        char *d = dest;
        while (*src) {
                *d = *src;
                d++;
                src++;
        }
        *d = '\0';
        return dest;
}

char *strncpy(char *dest, const char *src, size_t n) {
        char *d = dest;
        size_t i;
        for (i = 0; i < n && src[i]; i++) {
                d[i] = src[i];
        }
        for (; i < n; i++) {
                d[i] = '\0';
        }
        return dest;
}

int strcmp(const char *s1, const char *s2) {
        while (*s1 && *s2 && *s1 == *s2) {
                s1++;
                s2++;
        }
        return (int)(*s1 - *s2);
}

int strncmp(const char *s1, const char *s2, size_t n) {
        for (size_t i = 0; i < n; i++) {
                if (s1[i] != s2[i]) {
                        return (int)(s1[i] - s2[i]);
                }
                if (!s1[i]) break;
        }
        return 0;
}

char *strstr(const char *haystack, const char *needle) {
    if (!*needle) return (char*)haystack;
    
    for (const char *h = haystack; *h; h++) {
        const char *h_ptr = h;
        const char *n_ptr = needle;
        
        while (*h_ptr && *n_ptr && *h_ptr == *n_ptr) {
            h_ptr++;
            n_ptr++;
        }
        
        if (!*n_ptr) {
            return (char*)h;
        }
    }
    
    return NULL;
}

char *strchr(const char *s, int c) {
        while (*s) {
                if (*s == (char)c) {
                        return (char*)s;
                }
                s++;
        }
        if ((char)c == '\0') {
                return (char*)s;
        }
        return NULL;
}

char *strrchr(const char *s, int c) {
        const char *last = NULL;
        while (*s) {
                if (*s == (char)c) last = s;
                s++;
        }
        if ((char)c == '\0') return (char*)s;
        return (char*)last;
}






