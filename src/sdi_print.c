#include "sdi_print.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// SDI mailbox in the debug module. The debugger empties it by clearing DATA0.
// DATA0[7:0] = number of bytes (max. 7), DATA0[31:8] = first 3 bytes, DATA1 = next 4 bytes
#define SDI_DATA0 ((volatile uint32_t *)0xE0000380)
#define SDI_DATA1 ((volatile uint32_t *)0xE0000384)

// How long to wait for the debugger to empty the mailbox before giving up.
// Must be longer than the WCH-Link polling interval. ~5 ms at 144 MHz.
#define SDI_TIMEOUT_LOOPS 100000

static bool host_ok = false;

void sdi_print_init(void) {
    *SDI_DATA0 = 0;
    host_ok = true;  // assume a debugger is attached until proven otherwise
}

// Wait until the debugger has emptied the mailbox. Returns false on timeout.
static bool wait_mailbox_empty(void) {
    for (unsigned i = 0; i < SDI_TIMEOUT_LOOPS; i++)
        if (*SDI_DATA0 == 0)
            return true;
    return false;
}

// newlib hook for printf() and friends
__attribute__((used)) int _write(int fd, char *buf, int size) {
    (void)fd;

    // No debugger so far: check if one has emptied the mailbox in the meantime
    if (!host_ok) {
        if (*SDI_DATA0 != 0)
            return size;  // still nobody there, drop the output
        host_ok = true;
    }

    for (int i = 0; i < size; i += 7) {
        if (!wait_mailbox_empty()) {
            host_ok = false;  // debugger gone, drop the rest
            return size;
        }
        int n = size - i;
        if (n > 7)
            n = 7;
        uint8_t b[7] = {0};
        for (int k = 0; k < n; k++)
            b[k] = buf[i + k];
        *SDI_DATA1 = b[3] | (b[4] << 8) | (b[5] << 16) | ((uint32_t)b[6] << 24);
        // Written last: a non-zero DATA0 tells the debugger that the mailbox is full
        *SDI_DATA0 = n | (b[0] << 8) | (b[1] << 16) | ((uint32_t)b[2] << 24);
    }
    return size;
}

// newlib heap hook (used by printf() for its buffers). Heap from _end to _heap_end
void *_sbrk(ptrdiff_t incr) {
    extern char _end[];
    extern char _heap_end[];
    static char *curbrk = _end;

    if ((curbrk + incr < _end) || (curbrk + incr > _heap_end))
        return (void *)-1;

    curbrk += incr;
    return curbrk - incr;
}
