// printf() family based on nanoprintf (https://github.com/charlesnicholson/nanoprintf)
//
// Defines the standard names (printf, sprintf, snprintf, vsnprintf, ...) so that
// newlib's much larger printf (no 64 bit support in newlib-nano) is never linked.
// This also covers callers in libraries, like fnt_draw_printf() in font_lib.
// Output of printf() goes to _write() (SDI, see sdi_print.c) and to the USB CDC
// terminal if verbose mode is on (see usb_interface.c).
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define NANOPRINTF_USE_FIELD_WIDTH_FORMAT_SPECIFIERS 1  // %5d, %-6s, %08lx
#define NANOPRINTF_USE_PRECISION_FORMAT_SPECIFIERS 1    // %.3d, %.*s
#define NANOPRINTF_USE_LARGE_FORMAT_SPECIFIERS 1        // %ld, %lld, %llu
#define NANOPRINTF_USE_SMALL_FORMAT_SPECIFIERS 0        // %hd, %hhd
#define NANOPRINTF_USE_FLOAT_FORMAT_SPECIFIERS 0        // %f
#define NANOPRINTF_USE_BINARY_FORMAT_SPECIFIERS 0       // %b
#define NANOPRINTF_USE_WRITEBACK_FORMAT_SPECIFIERS 0    // %n
#define NANOPRINTF_IMPLEMENTATION
#include "nanoprintf.h"

#include "usb_interface.h"

extern int _write(int fd, char *buf, int size);

// All printf() family output to stdout ends up here
static void stdout_write(const char *buf, int n) {
    _write(1, (char *)buf, n);
    usb_log_write(buf, n);
}

// printf() output is collected in chunks to keep the number of _write() calls low
typedef struct {
    char buf[32];
    int n;
} t_out;

static void out_flush(t_out *o) {
    if (o->n > 0)
        stdout_write(o->buf, o->n);
    o->n = 0;
}

static void out_putc(int c, void *ctx) {
    t_out *o = ctx;
    o->buf[o->n++] = c;
    if (o->n >= (int)sizeof(o->buf))
        out_flush(o);
}

int vprintf(const char *fmt, va_list ap) {
    t_out o = {.n = 0};
    int n = npf_vpprintf(out_putc, &o, fmt, ap);
    out_flush(&o);
    return n;
}

int printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vprintf(fmt, ap);
    va_end(ap);
    return n;
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    return npf_vsnprintf(buf, size, fmt, ap);
}

int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = npf_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

int vsprintf(char *buf, const char *fmt, va_list ap) {
    return npf_vsnprintf(buf, (size_t)-1 >> 1, fmt, ap);
}

int sprintf(char *buf, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsprintf(buf, fmt, ap);
    va_end(ap);
    return n;
}

// GCC replaces printf("text\n") by puts("text") and printf("c") by putchar('c')
int puts(const char *s) {
    stdout_write(s, strlen(s));
    stdout_write("\n", 1);
    return 1;
}

int putchar(int c) {
    char ch = c;
    stdout_write(&ch, 1);
    return c;
}
