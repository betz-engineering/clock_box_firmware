#include "main.h"
#include "flash_slot.h"
#include "frame_buffer.h"
#include "graphics.h"
#include "lmx2572.h"
#include "power_cal.h"
#include "sdi_print.h"
#include "ssd1306_i2c.h"
#include "ssd1306_j.h"
#include "tusb.h"
#include "tusb_config.h"
#include "usb_interface.h"
#include "user_input.h"
#include <ch32v20x.h>
#include <ch32v20x_gpio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N_DIGITS 10
#define CURSOR_TIMEOUT_VAL 5000  // [ms]

static int64_t g_f_set = 25000000;
static int g_pwr_a_set = 0x1f;
static bool g_pwr_a_on = true;
static int g_digit_select = 0;
static int64_t digit_multiplier = 1;

// Unsigned 64 bit division. Not inlined, so GCC can not turn (a / b) * b back into
// a - a % b, which would pull in __umoddi3 (~1 kB of flash)
static __attribute__((noinline)) uint64_t udiv64(uint64_t a, uint64_t b) { return a / b; }
static bool f_set_changed = true;
static bool update_screen = true;
static int g_sync_div = 1;  // R: f_B = f_A / R. 1 = sync mode off (B = A), 0 = B off

static t_nvm_state loaded_state = {0};
static t_f_plan g_plan = {0};

// Convert the 64 bit integer f_set to N_DIGITS characters, right-aligned with leading spaces.
// char_buf must hold at least N_DIGITS + 1 characters.
void f_set_to_buf(char *char_buf) {
    snprintf(char_buf, N_DIGITS + 1, "%*lld", N_DIGITS, (long long)g_f_set);
}

// Set the output power of both outputs
static void set_outputs_pwr(int val) {
    lmx_set_outa_pwr(val);
    lmx_set_outb_pwr(HAS_SYNC_OUT ? val : 0);
}

// RF On / Off switches both outputs
// RFoutB is also off when the sync divider R is 0
static void set_outputs_enable(bool on) {
    lmx_set_output_enable(on, HAS_SYNC_OUT && on && g_sync_div != 0);
}

bool set_f_set(int64_t f_set) {
    if (f_set < F_MIN || f_set > F_MAX)
        return false;
    g_f_set = f_set;
    f_set_changed = true;
    update_screen = true;
    return true;
}

bool set_p_set(int val) {
    if (val < 0 || val > 0x3f)
        return false;
    g_pwr_a_set = val;
    set_outputs_pwr(val);
    update_screen = true;
    return true;
}

int get_p_set(void) { return g_pwr_a_set; }

#if HAS_SYNC_OUT
bool set_sync_div(int val) {
    // 1 = sync mode off, always valid
    // 0 = RFoutB off, 1 = sync mode off: always valid
    if (val != 0 && val != 1 && !lmx_sync_div_valid(g_f_set, val))
        return false;
    if (val != g_sync_div) {
        g_sync_div = val;
        f_set_changed = true;  // re-tune, sync mode changes the reference path and dividers
        update_screen = true;
    }
    return true;
}

int get_sync_div(void) { return g_sync_div; }
#endif

static void store_flash() {
    t_nvm_state current_state = {
        .f_set = g_f_set,
        .digit_select = g_digit_select,
        .pwr_a_set = g_pwr_a_set,
        .pwr_on_flags = g_pwr_a_on,
        .sync_div = g_sync_div,
    };

    // Only store if something changed
    if (memcmp(&loaded_state, &current_state, sizeof(t_nvm_state)) != 0) {
        save_slot((uint8_t *)(&current_state));
        memcpy(&loaded_state, &current_state, sizeof(t_nvm_state));
    }
}

// Frequency line: x position of digit i (0 = leftmost, the GHz digit).
// ProFont is monospaced, so the digits sit on a fixed grid. The digits are grouped
// as 1 | 3 | 3 | 3 with an extra gap between the groups. Positions don't depend on
// the drawn text, so the cursor always lines up with the digits.
#define F_GROUP_GAP 3  // extra space between digit groups [pixels]
static int f_digit_x(int i) {
    int adv = f_profont.glyph_description_table[0].advance;
    int group = (i + 2) / 3;  // 0: digit 0, 1: digits 1-3, 2: digits 4-6, 3: digits 7-9
    return i * adv + group * F_GROUP_GAP;
}

static void display_f_set(bool is_cursor) {
    char char_buf[N_DIGITS + 1];
    f_set_to_buf(char_buf);

    fnt_init_from_header(&f_profont);
    static const int groups[][2] = {{0, 1}, {1, 3}, {4, 3}, {7, 3}};  // first digit, length
    for (int g = 0; g < 4; g++) {
        int i = groups[g][0];
        fnt_draw_text(f_digit_x(i), FB_HEIGHT / 2, &char_buf[i], groups[g][1], H_LEFT);
    }

    // Draw a line above and below the selected digit
    if (is_cursor) {
        int x_start = f_digit_x(N_DIGITS - 1 - g_digit_select);
        int x_end = x_start + f_profont.glyph_description_table[0].width - 1;
        draw_line(x_start, 0, x_end, 0);
        draw_line(x_start, 17, x_end, 17);
    }
}

// Which value the cursor is on
typedef enum {
    M_ADJ_DIGITS,    // a digit of the frequency (top line)
    M_ADJ_POWER,     // output power (bottom line)
    M_ADJ_SYNC_100,  // sync divider R, steps of 100
    M_ADJ_SYNC_1,    // sync divider R, steps of 1
} t_mode;

// Bottom line of the display. Hand-tuned on the OLED.
// #define FONT_STATUS f_chikarego2
#define FONT_STATUS f_missingplanet
#define Y_STATUS (FB_HEIGHT - 2)   // text baseline
#define Y_CUR_TOP (Y_STATUS - 11)  // cursor line above the text
#define Y_CUR_BOT (FB_HEIGHT - 1)  // cursor line below the text
#define CUR_X0 0                   // cursor line: offset of the left end
#define CUR_X1 (-2)                // cursor line: offset of the right end
#define Y_OVERLINE Y_CUR_TOP       // line over the A on variant A
#define X_SYNC 61                  // x position of the B=A/R field

// Width in pixels of the first n characters of s, including the spacing after them
static int text_adv(const char *s, int n) {
    const font_header_t *f = &FONT_STATUS;
    int w = 0;
    for (int i = 0; i < n && s[i]; i++)
        w += f->glyph_description_table[s[i] - f->map_start].advance;
    return w;
}

// Draw the cursor (a line above and below) over characters [i0, i1) of string s drawn at x
static void draw_cursor(int x, const char *s, int i0, int i1) {
    int x0 = x + text_adv(s, i0) + CUR_X0;
    int x1 = x + text_adv(s, i1) + CUR_X1;
    draw_line(x0, Y_CUR_TOP, x1, Y_CUR_TOP);
    draw_line(x0, Y_CUR_BOT, x1, Y_CUR_BOT);
}

// Bottom line of the display: output power and what output B does
static void draw_status_line(bool is_cursor, t_mode mode) {
    static char buf[16];

    // Output power: -10dBm or Off. Without calibration: PWR 40 or PWR Off
    int x = 0;
    if (!power_cal_valid(g_f_set)) {
        fnt_draw_text(x, Y_STATUS, "PWR", 3, H_LEFT);
        x += text_adv("PWR ", 4);
    }
    if (!g_pwr_a_on) {
        strcpy(buf, "Off");
    } else if (power_cal_valid(g_f_set)) {
        itoa(power_cal_dbm(g_f_set, g_pwr_a_set), buf, 10);
        strcat(buf, " dBm");
    } else {
        itoa(g_pwr_a_set, buf, 10);
    }
    fnt_draw_text(x, Y_STATUS, buf, sizeof(buf), H_LEFT);
    if (is_cursor && mode == M_ADJ_POWER)
        draw_cursor(x, buf, 0, strlen(buf));

#if HAS_SYNC_OUT
    // Draw the /<R>
    const char *prefix = "/";
    fnt_draw_text(X_SYNC, Y_STATUS, prefix, 4, H_LEFT);
    x = X_SYNC + text_adv(prefix, 4);

    // R. The 100s cursor sits over the digits left of the last two.
    // For R < 100 there are none, so it marks an empty digit position instead.
    if (g_sync_div == 0)
        strcpy(buf, "Off");
    else
        itoa(g_sync_div, buf, 10);
    int n = strlen(buf);
    if (is_cursor && mode == M_ADJ_SYNC_100 && n <= 2) {
        draw_cursor(x, "0", 0, 1);
        x += text_adv("0", 1);
    }
    fnt_draw_text(x, Y_STATUS, buf, sizeof(buf), H_LEFT);
    if (is_cursor && mode == M_ADJ_SYNC_100 && n > 2)
        draw_cursor(x, buf, 0, n - 2);
    if (is_cursor && mode == M_ADJ_SYNC_1)
        draw_cursor(x, buf, n > 2 ? n - 2 : 0, n);
#endif
}

int main() {
    SystemInit();
    peripherals_init();
    sys_tick_config(SystemCoreClock / 1000);  // sys tick every 1 ms

#if (LOG_ENABLE)
    sdi_print_init();
#endif

    D("Hello World! This is clock_box!!\n");
    D("SystemClk: %ld Hz\n", SystemCoreClock);

    // Init tiny-USB
    const tusb_rhport_init_t rh_init = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    tusb_init(BOARD_TUD_RHPORT, &rh_init);

    lmx_init();
    // lmx_dump();

    ssd1306_i2c_init();
    delay_ms(30);  // Give the OLED some time to come up

    ssd1306_init();
    fnt_init_from_header(&f_profont);
    fnt_print_info();

    // Load last set-point from NVS
    if (load_slot((uint8_t *)(&loaded_state))) {
        g_f_set = loaded_state.f_set;
        g_digit_select = loaded_state.digit_select;
        g_pwr_a_on = loaded_state.pwr_on_flags & 1;
        g_pwr_a_set = loaded_state.pwr_a_set;
#if HAS_SYNC_OUT
        g_sync_div = loaded_state.sync_div;
#endif
    }
    // Sanitize, the flash slot might be from an older firmware
    if (g_f_set < F_MIN || g_f_set > F_MAX)
        g_f_set = 25000000;
    if (g_digit_select < 0 || g_digit_select >= N_DIGITS)
        g_digit_select = 0;
    if (g_pwr_a_set < 0 || g_pwr_a_set > 0x3f)
        g_pwr_a_set = 0x1f;
    if (g_sync_div < 0 || g_sync_div > SYNC_DIV_MAX)
        g_sync_div = 1;
    D("g_digit_select: %d\n", g_digit_select);
    D("g_pwr_a_on: %d\n", g_pwr_a_on);
    D("g_pwr_a_set: %d\n", g_pwr_a_set);
    D("g_sync_div: %d\n", g_sync_div);

    int cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
    unsigned store_timeout = 0;  // when to store settings to flash. 0 = nothing to do
    bool is_cursor_on = false;
    unsigned frame = 0;
    t_mode mode_select = M_ADJ_DIGITS;

    while (1) {
        tud_task();
        cdc_task();

        poll_inputs();
        unsigned event_flags = get_event_flags();

        // Store settings to flash some time after the last change.
        // This also covers changes made over USB while the cursor is off.
        if (store_timeout && millis() > store_timeout) {
            store_flash();
            store_timeout = 0;
        }

        if (!is_cursor_on) {
            // We are in IDLE mode, if there was an event, enable the cursor and swallow it
            if (event_flags &
                (EV_ENC_SW_S | EV_ROCK_SW_S | EV_ROCK_B_P | EV_ROCK_A_P | EV_ROT_CCW | EV_ROT_CW)) {
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
                get_encoder_ticks(true);  // discard potential encoder tick
                is_cursor_on = true;
                update_screen = true;
                continue;
            }
            if (millis() > 3000 && !update_screen)
                continue;
        }

        if (event_flags & EV_ENC_SW_S) {
            g_pwr_a_on = !g_pwr_a_on;
            set_outputs_enable(g_pwr_a_on);
            update_screen = true;
            cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
        }

        // Rocker left / right moves the cursor through all editable values.
        // Positions from left to right: frequency digits (MSB first), power, R x100, R x1
        if (event_flags & (EV_ROCK_A_P | EV_ROCK_B_P)) {
            const int n_pos = N_DIGITS + 1 + 2 * HAS_SYNC_OUT;
            int pos = N_DIGITS;  // M_ADJ_POWER
            if (mode_select == M_ADJ_DIGITS)
                pos = N_DIGITS - 1 - g_digit_select;
            else if (mode_select == M_ADJ_SYNC_100)
                pos = N_DIGITS + 1;
            else if (mode_select == M_ADJ_SYNC_1)
                pos = N_DIGITS + 2;

            if (event_flags & EV_ROCK_B_P)
                pos--;
            if (event_flags & EV_ROCK_A_P)
                pos++;
            if (pos < 0)
                pos = n_pos - 1;
            if (pos >= n_pos)
                pos = 0;

            if (pos < N_DIGITS) {
                mode_select = M_ADJ_DIGITS;
                g_digit_select = N_DIGITS - 1 - pos;
            } else if (pos == N_DIGITS) {
                mode_select = M_ADJ_POWER;
            } else if (pos == N_DIGITS + 1) {
                // Entering the R widget from outside with R = Off or < 2 digits:
                // start in x1 mode, the x100 field is empty anyway
                if (mode_select != M_ADJ_SYNC_1 && g_sync_div < 100)
                    mode_select = M_ADJ_SYNC_1;
                else
                    mode_select = M_ADJ_SYNC_100;
            } else {
                mode_select = M_ADJ_SYNC_1;
            }
            cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            update_screen = true;
        }

        if (mode_select == M_ADJ_DIGITS) {
            if (event_flags & (EV_ROCK_A_P | EV_ROCK_B_P) || frame == 0) {
                digit_multiplier = 1;
                for (int i = 0; i < g_digit_select; i++)
                    digit_multiplier *= 10;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
                update_screen = true;
            }

            int enc = get_encoder_ticks(true);
            if (enc != 0) {
                g_f_set += enc * digit_multiplier;
                f_set_changed = true;
            }

            // Reset all digits on the right of digit_select
            if (event_flags & (EV_ROCK_SW_L | EV_ENC_SW_L)) {
                // Division instead of % to save 1 kB of flash
                if (g_f_set > 0)
                    g_f_set = udiv64(g_f_set, digit_multiplier) * digit_multiplier;
                f_set_changed = true;
            }
            if (event_flags & EV_ROCK_SW_S) {
                mode_select = M_ADJ_POWER;
                update_screen = true;
            }

        } else if (mode_select == M_ADJ_POWER) {
            if (event_flags & EV_ROCK_SW_S) {
                // Into the R widget, in x1 mode if R = Off or a single digit
                if (!HAS_SYNC_OUT)
                    mode_select = M_ADJ_DIGITS;
                else
                    mode_select = (g_sync_div < 100) ? M_ADJ_SYNC_1 : M_ADJ_SYNC_100;
                update_screen = true;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            }
            int enc = get_encoder_ticks(true);
            if (enc != 0) {
                if (power_cal_valid(g_f_set)) {
                    // Each tick steps to the next code which changes the displayed dBm
                    while (enc != 0) {
                        int dir = (enc > 0) ? 1 : -1;
                        int dbm = power_cal_dbm(g_f_set, g_pwr_a_set);
                        int c = g_pwr_a_set + dir;
                        while (c >= 0 && c <= 0x3f && power_cal_dbm(g_f_set, c) == dbm)
                            c += dir;
                        if (c >= 0 && c <= 0x3f)
                            g_pwr_a_set = c;
                        enc -= dir;
                    }
                } else {
                    g_pwr_a_set += enc;
                }
                if (g_pwr_a_set > 0x3f)
                    g_pwr_a_set = 0x3f;
                if (g_pwr_a_set < 0)
                    g_pwr_a_set = 0;
                set_outputs_pwr(g_pwr_a_set);
                update_screen = true;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            }
        }
#if HAS_SYNC_OUT
        else if (mode_select == M_ADJ_SYNC_100 || mode_select == M_ADJ_SYNC_1) {
            if (event_flags & EV_ROCK_SW_S) {
                mode_select = (mode_select == M_ADJ_SYNC_100) ? M_ADJ_SYNC_1 : M_ADJ_DIGITS;
                update_screen = true;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            }
            // Long push: reset the divider to 1 (sync off)
            if (event_flags & EV_ROCK_SW_L) {
                set_sync_div(1);
                update_screen = true;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            }

            // Step R by 100 or 1, then on to the next valid divider in that direction.
            // 0 = RFoutB off and 1 = sync off (B = A) are always reachable.
            int step = (mode_select == M_ADJ_SYNC_100) ? 100 : 1;
            int enc = get_encoder_ticks(true);
            while (enc != 0) {
                int dir = (enc > 0) ? 1 : -1;
                int target = g_sync_div + dir * step;
                int r = -1;  // -1 = no change
                if (target <= 0)
                    r = 0;
                else if (target == 1)
                    r = 1;
                else if (target <= SYNC_DIV_MAX) {
                    r = lmx_next_sync_div(g_f_set, target, dir);
                    if (r == 0)
                        r = (dir < 0) ? 1 : -1;  // no valid divider in that direction
                }
                if (r >= 0)
                    set_sync_div(r);
                enc -= dir;
                update_screen = true;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            }
        }
#endif

        if (f_set_changed) {
            // Enforce absolute frequency limits
            if (g_f_set < F_MIN)
                g_f_set = F_MIN;
            if (g_f_set > F_MAX)
                g_f_set = F_MAX;

            // Snap the sync divider to the next valid value for this frequency
            // (round up, or down if there is none above, or sync off if there is none at all)
            if (g_sync_div > 1 && !lmx_sync_div_valid(g_f_set, g_sync_div)) {
                int r = lmx_next_sync_div(g_f_set, g_sync_div, 1);
                if (r == 0)
                    r = lmx_next_sync_div(g_f_set, g_sync_div, -1);
                g_sync_div = (r > 1) ? r : 1;
            }

            bool sync = HAS_SYNC_OUT && g_sync_div > 1;
            if (!get_f_plan(g_f_set, sync ? g_sync_div : 0, &g_plan))
                get_f_plan(g_f_set, 0, &g_plan);
            g_plan.outb_off = !HAS_SYNC_OUT || g_sync_div == 0;
            print_f_plan(&g_plan);
            lmx_write_f_plan(&g_plan);

            // R = 0 powers down RFoutB, so update the output enables on every change
            set_outputs_enable(g_pwr_a_on);
            if (frame == 0)
                set_outputs_pwr(g_pwr_a_set);

            f_set_changed = false;
            cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            update_screen = true;
        }

        // Timeout for disabling the cursor
        if (millis() > cursor_timeout) {
            is_cursor_on = false;
            update_screen = true;
        }

        if (update_screen) {
            // Something changed, schedule storing the settings
            store_timeout = millis() + CURSOR_TIMEOUT_VAL;
            fill(0);
            display_f_set(is_cursor_on && (mode_select == M_ADJ_DIGITS));
            fnt_init_from_header(&FONT_STATUS);

            if (millis() > 2500 || is_cursor_on) {
                if (g_digit_select <= 2 || !is_cursor_on || mode_select != M_ADJ_DIGITS)
                    fnt_draw_text(FB_WIDTH, Y_STATUS, "Hz", 4, H_RIGHT);
                else if (g_digit_select <= 5)
                    fnt_draw_text(FB_WIDTH, Y_STATUS, "kHz", 4, H_RIGHT);
                else if (g_digit_select <= 8)
                    fnt_draw_text(FB_WIDTH, Y_STATUS, "MHz", 4, H_RIGHT);
                else if (g_digit_select <= 11)
                    fnt_draw_text(FB_WIDTH, Y_STATUS, "GHz", 4, H_RIGHT);

                draw_status_line(is_cursor_on, mode_select);
                update_screen = false;
            } else {
                int x = 200 - frame * 2;
                if (x <= (FB_WIDTH / 2))
                    x = FB_WIDTH / 2;
                fnt_draw_text(x, FB_HEIGHT - 2, TITLE_STR, sizeof(TITLE_STR), H_MIDDLE);
            }

            ssd1306_refresh();
        }

        frame++;
    }
}
