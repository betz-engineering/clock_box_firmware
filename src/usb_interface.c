#include "usb_interface.h"
#include "ch32v20x.h"
#include "main.h"
#include "tusb.h"
#include "user_input.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>

//--------------------------------------------------------------------+
// USB CDC
//--------------------------------------------------------------------+
char line_buf[128] = {0};
int line_buf_n = 0;

// Copy the debug log (D() / printf()) to the CDC terminal. Toggled with the `d` command.
static bool g_usb_log = false;

// Max. time to wait for the host to take the log output [ms]
#define LOG_TIMEOUT_MS 20

void usb_log_write(const char *buf, int n) {
    if (!g_usb_log || !tud_cdc_n_connected(0))
        return;

    // The TX FIFO is small. Flush and service USB until everything fits,
    // but never block for long: drop the rest after LOG_TIMEOUT_MS.
    unsigned t_end = millis() + LOG_TIMEOUT_MS;
    while (n > 0) {
        int w = tud_cdc_n_write(0, buf, n);
        buf += w;
        n -= w;
        if (n == 0 || millis() > t_end)
            break;
        tud_cdc_n_write_flush(0);
        tud_task();
    }
    tud_cdc_n_write_flush(0);
}

static void put_hex(uint32_t val, uint8_t digits, char *p) {
    const char lut[] = "0123456789ABCDEF";

    for (int i = 0; i < 4 * digits; i += 8) {
        *p++ = lut[(val >> (i + 4)) % 16];
        *p++ = lut[(val >> i) % 16];
    }
}

// Will write R1_<unique_id in hex> (27 characters) to desc_str
static int ui_to_usb_get_serial8(char *desc_str) {
    const char *pcb_ref = PCB_REV;
    char *p = desc_str;
    *p++ = pcb_ref[0];
    *p++ = pcb_ref[1];
    *p++ = '_';
    // Append 12 byte unique ID
    volatile uint32_t *ch32_uuid = ((volatile uint32_t *)0x1FFFF7E8UL);
    put_hex(ch32_uuid[0], 8, p);
    p += 8;
    put_hex(ch32_uuid[1], 8, p);
    p += 8;
    put_hex(ch32_uuid[2], 8, p);

    return 27;
}

// Parse 125e6 into an integer, no floating point.
// Returns false on a syntax error, overflow, or a non-integer result.
static bool parse_int_exp(const char *s, int64_t *out) {
    // We avoid signed 64 bit division to save about 1 kB of flash
    uint64_t m = 0;
    int frac = 0, digits = 0, neg = 0;
    // Skip leading spaces
    while (*s == ' ')
        s++;
    // Read optional sign
    if (*s == '-' || *s == '+')
        neg = (*s++ == '-');
    // Convert decimal digits to integer
    for (; *s >= '0' && *s <= '9'; s++, digits++) {
        if (m > INT64_MAX / 10)
            return false;
        m = m * 10 + (*s - '0');
    }
    // Keep going after the ., but count how many fractional digits we have
    if (*s == '.')
        for (s++; *s >= '0' && *s <= '9'; s++, digits++, frac++) {
            if (m > INT64_MAX / 10)
                return false;
            m = m * 10 + (*s - '0');
        }
    if (digits == 0)
        return false;
    // Each fractional digit lowers the exponent by 1
    int x = -frac;
    // Read the exponent
    if (*s == 'e' || *s == 'E') {
        char *end;
        x += strtol(s + 1, &end, 10);
        s = end;
    }
    // Multiply by 10 for exponent times
    for (; x > 0; x--) {
        if (m > INT64_MAX / 10)
            return false;
        m *= 10;
    }
    for (; x < 0; x++) {
        uint64_t q = m / 10;
        if (m != q * 10)
            return false;  // fraction left over: not a whole number of Hz
        m = q;
    }
    // Strip whitespace from the end
    while (*s == ' ' || *s == '\r' || *s == '\n')
        s++;
    if (*s)
        return false;  // trailing garbage
    if (m > INT64_MAX)
        return false;  // does not fit the result
    *out = neg ? -(int64_t)m : (int64_t)m;
    return true;
}

static void process_command() {
    long long tmpll = 0;
    long tmpl = 0;
    // double tmpd = 0.0;

    // strip \n and \r form the end of the string
    for (int i = 0; i < line_buf_n; i++) {
        if (line_buf[i] == '\n' || line_buf[i] == '\r') {
            line_buf[i] = '\0';
            line_buf_n = i;
            break;
        }
    }

    // for (int i = 0; i < line_buf_n; i++)
    //     D("%02x ", line_buf[i]);
    // D("\n");

    if (line_buf_n < 1) {
        // We got a nothing-burger
        return;
    } else if (line_buf_n == 1 || (line_buf_n == 2 && line_buf[1] == '?')) {
        // We got a single letter _query_ command.
        switch (line_buf[0]) {
        case '?':
            tud_cdc_n_write(0, "i = identify hardware & firmware\n", 33);
            tud_cdc_n_write(0, "l = toggle debug log output\n", 28);
            tud_cdc_n_write(0, "f = set / get frequency [Hz]\n", 29);
            tud_cdc_n_write(0, "p = set / get power level [0 - 63]\n", 35);
#if HAS_SYNC_OUT
            tud_cdc_n_write(0, "r = set / get sync divider, 0 = off, 1 = copy\n", 46);
#endif
            return;

        case 'i':
            tud_cdc_n_write(0, "Betz Engineering,clock_box,", 27);
            int n = ui_to_usb_get_serial8(line_buf);
            tud_cdc_n_write(0, line_buf, n);
            tud_cdc_n_write(0, ",", 1);
            tud_cdc_n_write(0, GIT_REV, sizeof(GIT_REV) - 1);
#if HAS_SYNC_OUT
            tud_cdc_n_write(0, ",SYNC_OUT", 9);
#else
            tud_cdc_n_write(0, ",DIFF_OUT", 9);
#endif
            tud_cdc_n_write(0, "\n", 1);
            return;

        case 'f':
            tud_cdc_n_write(0, "f = ", 4);
            f_set_to_buf(line_buf);
            tud_cdc_n_write(0, line_buf, strlen(line_buf));
            tud_cdc_n_write(0, " Hz\n", 4);
            return;

        case 'l':
            g_usb_log = !g_usb_log;
            tud_cdc_n_write(0, g_usb_log ? "LOG ON\n" : "LOG OFF\n", g_usb_log ? 7 : 8);
            return;

        case 'p':
            tud_cdc_n_write(0, "p = ", 4);
            itoa(get_p_set(), line_buf, 10);
            tud_cdc_n_write(0, line_buf, strlen(line_buf));
            tud_cdc_n_write(0, "\n", 1);
            return;

#if HAS_SYNC_OUT
        case 'r':
            tud_cdc_n_write(0, "r = ", 4);
            itoa(get_sync_div(), line_buf, 10);
            tud_cdc_n_write(0, line_buf, strlen(line_buf));
            tud_cdc_n_write(0, "\n", 1);
            return;
#endif
        }
    } else if (line_buf_n >= 3 && line_buf[1] == ' ') {
        // We got a single letter _set_ command.
        switch (line_buf[0]) {
        case 'f':
            // We support floats here (to do `f 1e6\n`) without using floats
            // tmpll = strtoll(&line_buf[2], NULL, 0);
            parse_int_exp(&line_buf[2], &tmpll);
            if (set_f_set(tmpll))
                tud_cdc_n_write(0, "OK\n", 3);
            else
                tud_cdc_n_write(0, "ERROR\n", 6);
            return;

        case 'p':
            tmpl = strtol(&line_buf[2], NULL, 0);
            if (set_p_set(tmpl))
                tud_cdc_n_write(0, "OK\n", 3);
            else
                tud_cdc_n_write(0, "ERROR\n", 6);
            return;

#if HAS_SYNC_OUT
        case 'r':
            tmpl = strtol(&line_buf[1], NULL, 0);
            if (set_sync_div(tmpl))
                tud_cdc_n_write(0, "OK\n", 3);
            else
                tud_cdc_n_write(0, "ERROR\n", 6);
            return;
#endif
        }
    }
    tud_cdc_n_write(0, "Unknown command. ? for help\n", 28);
}

void cdc_task(void) {
    // connected() check for DTR bit
    // Most but not all terminal client set this when making connection
    if (tud_cdc_n_connected(0)) {
        if (tud_cdc_n_available(0)) {
            line_buf_n += tud_cdc_n_read(0, &line_buf[line_buf_n], sizeof(line_buf) - line_buf_n);

            if (line_buf[line_buf_n - 1] == '\r' || line_buf[line_buf_n - 1] == '\n' ||
                line_buf_n >= (sizeof(line_buf) - 1)) {
                // Terminate the string
                line_buf[line_buf_n] = '\0';
                process_command();
                tud_cdc_n_write_flush(0);
                line_buf_n = 0;
            }
        }
    }
}

// Invoked when device is mounted
void tud_mount_cb(void) {}

// Invoked when device is unmounted
void tud_umount_cb(void) {}

// Invoked when cdc when line state changed e.g connected/disconnected
// Use to reset to DFU when disconnect with 1200 bps
void tud_cdc_line_state_cb(uint8_t instance, bool dtr, bool rts) {
    (void)rts;

    // DTR = false is counted as disconnected
    // if (!dtr) {
    //     // touch1200 only with first CDC instance (Serial)
    //     if (instance == 0) {
    //         cdc_line_coding_t coding;
    //         tud_cdc_get_line_coding(&coding);
    //         if (coding.bit_rate == 1200) {
    //             board_reset_to_bootloader();
    //         }
    //     }
    // }
}
