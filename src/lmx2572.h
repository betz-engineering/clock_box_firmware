#pragma once

#include <stdbool.h>
#include <stdint.h>

// Largest sync divider R offered to the user (keeps the OLED tag short)
#define SYNC_DIV_MAX 9999

// All divider values needed to generate a specific frequency
typedef struct {
    uint32_t ch_div;
    uint32_t pll_n;
    uint32_t pll_num;
    uint32_t pll_den;
    uint64_t f_vco;
    uint64_t f_out;
    uint64_t f_pd;

    // Sync output on RFoutB (SYSREF divider in continuous master mode)
    uint32_t sync_div;    // R: f_b = f_out / R. 0 = sync mode off
    uint32_t sysref_pre;  // SYSREF_DIV_PRE: 2 or 4
    uint32_t sysref_div;  // Post-SR divider: 4, 6, 8, ..., 4098
    uint64_t f_b;         // Frequency on RFoutB [Hz] (0 when sync is off)
    bool outb_off;        // RFoutB not used: don't let it keep the channel divider running
} t_f_plan;

// Send initial config generated with TI tool for 25 MHz with outputs disabled
void lmx_init();

// Dump all register values from 0 - 128 to stdout
void lmx_dump();

// Calculate divider values for a given frequency set-point.
// sync_div = 0: normal mode (RFoutB is a copy of RFoutA)
// sync_div > 0: sync mode, RFoutB = f_set / sync_div
// Set plan->outb_off afterwards if RFoutB is not used at all.
// returns true on success and writes results to plan.
bool get_f_plan(uint64_t f_set, uint32_t sync_div, t_f_plan *plan);

// Returns true if RFoutB can output f_set / sync_div
bool lmx_sync_div_valid(uint64_t f_set, int sync_div);

// Search from sync_div (inclusive) in direction dir (+1 / -1) for the first valid R, 0 if none.
int lmx_next_sync_div(uint64_t f_set, int sync_div, int dir);

// print all values of a plan to stdout
void print_f_plan(t_f_plan *plan);

// Set frequency on the LMX according to the specified plan
void lmx_write_f_plan(t_f_plan *plan);

// Set output power on the LMX. Directly writes val to OUTx_PWR
// Check Figure 166 in LMX2572 datasheet for mapping to output power.
void lmx_set_outa_pwr(int val);
void lmx_set_outb_pwr(int val);

// Enable / disable the RF
void lmx_set_output_enable(bool en_a, bool en_b);

// Returns true if the PLL reports lock (needs MUXout readback enabled)
bool lmx_is_locked(void);
