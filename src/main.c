#include "main.h"
#include "flash_slot.h"
#include "font.h"
#include "frame_buffer.h"
#include "graphics.h"
#include "lmx2572.h"
#include "missingplanet.h"
#include "power_cal.h"
#include "profont.h"
#include "ssd1306_i2c.h"
#include "ssd1306_j.h"
#include "tusb.h"
#include "tusb_config.h"
#include "usb_interface.h"
#include "user_input.h"
#include <ch32v20x.h>
#include <ch32v20x_gpio.h>
#include <debug.h>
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
static bool f_set_changed = true;
static bool update_screen = true;
static int g_sync_div = 1;  // R: f_B = f_A / R. 1 = sync mode off

static t_nvm_state loaded_state = {0};
static t_f_plan g_plan = {0};

// Convert the 64 bit integer f_set to 10 characters
// Can't use snprintf as there is no 64 bit support :(
void f_set_to_buf(char *char_buf) {
    int64_t temp = g_f_set;
    char_buf[N_DIGITS] = '\0';

    // Extract digits into char_buf from right to left
    for (int i = N_DIGITS - 1; i >= 0; i--) {
        if (temp <= 0) {
            char_buf[i] = ' ';
        } else {
            char_buf[i] = (char)((temp % 10) + '0');
            temp /= 10;
        }
    }
}

// Set the output power of both outputs
static void set_outputs_pwr(int val) {
    lmx_set_outa_pwr(val);
    lmx_set_outb_pwr(HAS_SYNC_OUT ? val : 0);
}

// RF On / Off switches both outputs
static void set_outputs_enable(bool on) { lmx_set_output_enable(on, HAS_SYNC_OUT && on); }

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
    if (val != 1 && !lmx_sync_div_valid(g_f_set, val))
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

static void display_f_set(bool is_cursor) {
    char char_buf[N_DIGITS + 1];
    f_set_to_buf(char_buf);

    // Micro-manage the gaps between number-groups
    const int gap = 3;
    fnt_init_from_header(&f_profont);
    fnt_bbox_t bb = fnt_draw_text(0, FB_HEIGHT / 2, char_buf, 1, H_LEFT);
    bb = fnt_draw_text(bb.right + 2 + gap, FB_HEIGHT / 2, &char_buf[1], 3, H_LEFT);
    bb = fnt_draw_text(bb.right + 2 + gap, FB_HEIGHT / 2, &char_buf[4], 3, H_LEFT);
    bb = fnt_draw_text(bb.right + 2 + gap, FB_HEIGHT / 2, &char_buf[7], 3, H_LEFT);

    // Draw a line above and below the selected digit
    if (is_cursor) {
        int x_start = (N_DIGITS - g_digit_select - 1) * 12;
        if (g_digit_select < 3)
            x_start += 3 * gap;
        else if (g_digit_select < 6)
            x_start += 2 * gap;
        else if (g_digit_select < 9)
            x_start += gap;
        int x_end = x_start + 9;
        draw_line(x_start, 0, x_end, 0);
        draw_line(x_start, 17, x_end, 17);
    }
}

// Bottom line of the display: power, RF on / off and the sync state
static void draw_status_line(bool is_cursor, bool is_pwr_sel, bool is_sync_sel) {
    static char buf[16];
    char *p = buf;

    // Output power: [-10dBm] or [Off]. Without calibration: PWR [40] or PWR [Off]
    if (!power_cal_valid()) {
        memcpy(p, "PWR ", 4);
        p += 4;
    }
    if (is_cursor && is_pwr_sel)
        *p++ = '[';
    if (!g_pwr_a_on) {
        memcpy(p, "Off", 3);
        p += 3;
    } else if (power_cal_valid()) {
        itoa(power_cal_dbm(g_f_set, g_pwr_a_set), p, 10);
        p += strlen(p);
        memcpy(p, "dBm", 3);
        p += 3;
    } else {
        itoa(g_pwr_a_set, p, 10);
        p += strlen(p);
    }
    if (is_cursor && is_pwr_sel)
        *p++ = ']';
    *p = '\0';
    fnt_draw_text(0, FB_HEIGHT, buf, sizeof(buf), H_LEFT);

#if HAS_SYNC_OUT
    // Sync divider, f_B = f_A / R. Only shown when sync is on or selected.
    is_sync_sel = is_cursor && is_sync_sel;
    if (g_sync_div > 1 || is_sync_sel) {
        p = buf;
        if (is_sync_sel)
            *p++ = '[';
        *p++ = '/';
        itoa(g_sync_div, p, 10);
        p += strlen(p);
        if (is_sync_sel)
            *p++ = ']';
        *p = '\0';
        fnt_draw_text(60, FB_HEIGHT, buf, sizeof(buf), H_LEFT);
    }
#endif
}

int main() {
    SystemInit();
    peripherals_init();
    encoder_init();
    sys_tick_config(SystemCoreClock / 1000);  // sys tick every 1 ms

#if (SDI_PRINT == 1)
    SDI_Printf_Enable();
    // restore SysTick config overwritten by debug.c
    sys_tick_config(SystemCoreClock / 1000);
    delay_ms(1000);
#endif

    D("Hello World! This is clock_box!!\n");
    D("SystemClk: %ld Hz\n", SystemCoreClock);

    // Init tiny-USB
    tud_init(BOARD_TUD_RHPORT);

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
    if (g_sync_div < 1 || g_sync_div > SYNC_DIV_MAX)
        g_sync_div = 1;
    D("g_digit_select: %d\n", g_digit_select);
    D("g_pwr_a_on: %d\n", g_pwr_a_on);
    D("g_pwr_a_set: %d\n", g_pwr_a_set);
    D("g_sync_div: %d\n", g_sync_div);

    int cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
    unsigned store_timeout = 0;  // when to store settings to flash. 0 = nothing to do
    bool is_cursor_on = DEBUG;
    unsigned frame = 0;
    enum { M_ADJ_DIGITS, M_ADJ_POWER, M_ADJ_SYNC } mode_select = M_ADJ_DIGITS;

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
        // Positions from left to right: frequency digits (MSB first), power, sync
        if (event_flags & (EV_ROCK_A_P | EV_ROCK_B_P)) {
            const int n_pos = N_DIGITS + 1 + HAS_SYNC_OUT;
            int pos = N_DIGITS + 1;
            if (mode_select == M_ADJ_DIGITS)
                pos = N_DIGITS - 1 - g_digit_select;
            else if (mode_select == M_ADJ_POWER)
                pos = N_DIGITS;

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
            } else {
                mode_select = M_ADJ_SYNC;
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
                g_f_set -= g_f_set % (digit_multiplier);
                f_set_changed = true;
            }
            if (event_flags & EV_ROCK_SW_S) {
                mode_select = M_ADJ_POWER;
                update_screen = true;
            }


        } else if (mode_select == M_ADJ_POWER) {
            if (event_flags & EV_ROCK_SW_S) {
                mode_select = HAS_SYNC_OUT ? M_ADJ_SYNC : M_ADJ_DIGITS;
                update_screen = true;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            }
            int enc = get_encoder_ticks(true);
            if (enc != 0) {
                if (power_cal_valid()) {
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
        else if (mode_select == M_ADJ_SYNC) {
            if (event_flags & EV_ROCK_SW_S) {
                mode_select = M_ADJ_DIGITS;
                update_screen = true;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            }
            // Long push: reset the divider to 1 (sync off)
            if (event_flags & EV_ROCK_SW_L) {
                set_sync_div(1);
                update_screen = true;
                cursor_timeout = millis() + CURSOR_TIMEOUT_VAL;
            }

            // Step through the valid sync dividers only. 1 = sync off, always reachable
            int enc = get_encoder_ticks(true);
            while (enc != 0) {
                int dir = (enc > 0) ? 1 : -1;
                int r = lmx_next_sync_div(g_f_set, g_sync_div + dir, dir);
                if (r == 0 && dir < 0)
                    r = 1;
                if (r > 0)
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
            print_f_plan(&g_plan);
            lmx_write_f_plan(&g_plan);

            if (frame == 0) {
                set_outputs_enable(g_pwr_a_on);
                set_outputs_pwr(g_pwr_a_set);
            }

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
            fnt_init_from_header(&f_missingplanet);

            if (millis() > 2500 || is_cursor_on) {
                if (g_digit_select <= 2 || !is_cursor_on || mode_select != M_ADJ_DIGITS)
                    fnt_draw_text(FB_WIDTH, FB_HEIGHT, "Hz", 4, H_RIGHT);
                else if (g_digit_select <= 5)
                    fnt_draw_text(FB_WIDTH, FB_HEIGHT, "kHz", 4, H_RIGHT);
                else if (g_digit_select <= 8)
                    fnt_draw_text(FB_WIDTH, FB_HEIGHT, "MHz", 4, H_RIGHT);
                else if (g_digit_select <= 11)
                    fnt_draw_text(FB_WIDTH, FB_HEIGHT, "GHz", 4, H_RIGHT);

                draw_status_line(is_cursor_on, mode_select == M_ADJ_POWER,
                                 mode_select == M_ADJ_SYNC);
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
