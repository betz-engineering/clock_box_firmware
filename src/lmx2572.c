// LMX2572 driver
//
// Sync output: on PCB variant B (HAS_SYNC_OUT = 1), RFoutB can output a phase
// synchronous, divided copy of RFoutA: f_B = f_A / R. R is the sync divider
// (sync_div). R = 1 means sync mode is off and RFoutB is a plain copy of RFoutA.
// For R > 1 the LMX runs in sync mode and RFoutB comes from the SYSREF divider
// chain: f_B = f_VCO / (4 * SYSREF_DIV_PRE * SYSREF_DIV) = f_VCO / (R * CHDIV).
// Only some R are possible for a given f_A (CHDIV), see lmx_sync_div_valid().

#include "lmx2572.h"
#include "main.h"
#include "user_input.h"
#include <ch32v20x.h>
#include <stdint.h>
#include <stdio.h>

#define MASH_ORDER 3

const static unsigned config_25MHz[] = {
    0x727802, 0x682710, 0x642710, 0x5F0000, 0x55D800,
    0x540001, 0x522800, 0x50CCCC, 0x4F004C, 0x4E0107,
    0x4C000C, 0x4B0B00, 0x470081,
    0x3EFCAF,  // 0xFC: enable all double buffering
    0x3A9001, 0x390020, 0x340421, 0x2DC61F, 0x2C1FE0 | MASH_ORDER,
    0x270001, 0x260000, 0x240032, 0x1E18A6, 0x1D0000,
    0x144848, 0x11008A, 0x0E1820, 0x091004, 0x0538C8,
    0x00209C,
};

// Phase detector frequency when locked in [Hz]
// Normal mode: 32 MHz OSCin with the doubler enabled.
// Sync mode: the doubler is disabled. Part of the channel divider (/2) is in the
// feedback path, so the N / NUM / DEN values end up the same as in normal mode.
static const uint64_t F_PD = 64000000;
static const uint64_t F_PD_SYNC = 32000000;
static const uint64_t F_VCO_MAX = 6400000000;  // Max. frequency limit of the VCO
static const uint64_t F_VCO_MIN = 3200000000;  // Min. frequency limit of the VCO

// Register values which change between normal and sync mode
#define R9_NORMAL 0x1004           // OSC_2X = 1
#define R9_SYNC 0x0004             // OSC_2X = 0
#define R14_NORMAL 0x1820          // CPG = 4 (2.5 mA)
#define R14_SYNC 0x1840            // CPG = 8 (5 mA), compensates for the halved f_PD
#define R58_NORMAL 0x9001          // INPIN_IGNORE = 1
#define R58_SYNC 0x1001            // INPIN_IGNORE = 0, SYNC = SysRefReq = CMOS
#define R71_OFF 0x0081             // SYSREF_EN = 0
#define R46_BASE 0x07F0            // OUTB_MUX in bits [1:0]
#define R73_DLY0 ((27 << 6) | 36)  // JESD_DAC2_CTRL = 27, JESD_DAC1_CTRL = 36: delay step 0
#define R74_DLY0 0x0000            // JESD_DAC4_CTRL = 0, JESD_DAC3_CTRL = 0

// Shadow copy: Last written values of the LMX registers. 0xFFFF = never written.
static uint16_t shadow[128];

// These get overwritten with the values from config_25MHz
static uint16_t config_r0 = 0, config_r44 = 0x22a2, config_r45 = 0xc622;

static void lmx_write_reg(uint8_t addr, uint16_t value) {
    CS_N(0);
    spi_rxtx(addr);
    spi_rxtx(value >> 8);
    spi_rxtx(value & 0xFF);
    CS_N(1);
    shadow[addr & 0x7F] = value;
}

// Only write the register if its value changed
static void lmx_update_reg(uint8_t addr, uint16_t value) {
    if (shadow[addr & 0x7F] != value)
        lmx_write_reg(addr, value);
}

static uint16_t lmx_read_reg(uint8_t addr) {
    CS_N(0);
    spi_rxtx(addr | 0x80);
    uint8_t val_h = spi_rxtx(0);
    uint8_t val_l = spi_rxtx(0);
    CS_N(1);
    return (val_h << 8) | val_l;
}

void lmx_init() {
    for (int i = 0; i < 128; i++)
        shadow[i] = 0xFFFF;

    lmx_write_reg(0, 2);  // Reset all registers to initial values

    // write initial config
    for (int i = 0; i < sizeof(config_25MHz) / sizeof(config_25MHz[0]); i++) {
        uint8_t adr = config_25MHz[i] >> 16;
        uint16_t val = config_25MHz[i];
        if (adr == 0) {
            val &= ~(1 << 2);  // reset MUXOUT_LD_SEL, enable register readback
            config_r0 = val;
        } else if (adr == 44) {
            config_r44 = val;
        } else if (adr == 45) {
            config_r45 = val;
        }
        lmx_write_reg(adr, val);
    }
}

void lmx_dump() {
    for (int i = 0; i < 128; i++)
        D("R%03d: %04x\n", i, lmx_read_reg(i));
}

bool lmx_is_locked(void) {
    // rb_LD_VTUNE: 2 = locked
    return ((lmx_read_reg(110) >> 9) & 3) == 2;
}

// Return the output channel divider value to get the
// VCO frequency close to the max. limit
static int get_ch_div(uint64_t f_set) {
    int ch_div = 1;
    uint64_t f_vco = F_VCO_MAX >> 1;
    while (ch_div < 256) {
        if (f_set >= f_vco)
            return ch_div;
        ch_div <<= 1;
        f_vco >>= 1;
    }
    return ch_div;
}

// The SYSREF output frequency is f_vco / d, with d = 4 * SYSREF_DIV_PRE * SYSREF_DIV
// SYSREF_DIV_PRE = 2 or 4, SYSREF_DIV = 4, 6, 8, ..., 4098
// Prefer SYSREF_DIV_PRE = 2 as it gives finer delay steps.
// Returns false if d can not be realized.
static bool get_sysref_divs(uint32_t d, uint32_t *pre, uint32_t *div) {
    if (d >= 32 && (d % 16) == 0 && (d / 8) <= 4098) {
        *pre = 2;
        *div = d / 8;
        return true;
    }
    if (d >= 64 && (d % 32) == 0 && (d / 16) <= 4098) {
        *pre = 4;
        *div = d / 16;
        return true;
    }
    return false;
}

bool lmx_sync_div_valid(uint64_t f_set, int sync_div) {
    if (sync_div < 1 || sync_div > SYNC_DIV_MAX)
        return false;
    uint32_t pre, div;
    return get_sysref_divs(sync_div * get_ch_div(f_set), &pre, &div);
}

// Search from sync_div (inclusive) in direction dir (+1 / -1) for the first valid R, 0 if none.
// Used by main.c to step R with the encoder and to snap R when the frequency changes.
int lmx_next_sync_div(uint64_t f_set, int sync_div, int dir) {
    dir = (dir < 0) ? -1 : 1;
    for (int r = sync_div; r >= 1 && r <= SYNC_DIV_MAX; r += dir)
        if (lmx_sync_div_valid(f_set, r))
            return r;
    return 0;
}

// Greatest common divisor from the Euclidean algorithm
static uint32_t calculate_gcd(uint32_t a, uint32_t b) {
    while (b != 0) {
        uint32_t temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}

bool get_f_plan(uint64_t f_set, uint32_t sync_div, t_f_plan *plan) {
    int ch_div = get_ch_div(f_set);
    if (ch_div <= 0)
        return false;

    uint64_t f_vco = f_set * ch_div;
    if (f_vco > F_VCO_MAX || f_vco < F_VCO_MIN)
        return false;

    uint32_t sysref_pre = 0, sysref_div = 0;
    if (sync_div > 0) {
        if (!get_sysref_divs(sync_div * ch_div, &sysref_pre, &sysref_div))
            return false;
    }

    // In sync mode, there is an extra /2 in the feedback path
    uint64_t f_pd = sync_div ? F_PD_SYNC : F_PD;
    uint64_t f_fb = sync_div ? 2 * F_PD_SYNC : F_PD;

    int pll_n = f_vco / f_fb;
    uint32_t pll_num = f_vco - pll_n * f_fb;

    uint32_t gcd = calculate_gcd(pll_num, f_fb);

    plan->ch_div = ch_div;
    plan->pll_n = pll_n;
    plan->pll_num = pll_num / gcd;
    plan->pll_den = f_fb / gcd;
    plan->f_vco = f_vco;
    plan->f_out = f_set;
    plan->f_pd = f_pd;
    plan->sync_div = sync_div;
    plan->sysref_pre = sysref_pre;
    plan->sysref_div = sysref_div;
    plan->f_b = sync_div ? f_vco / (4 * sysref_pre * sysref_div) : 0;
    plan->outb_off = false;
    return true;
}

void print_f_plan(t_f_plan *plan) {
    D("  f_out: %llu Hz\n", plan->f_out);
    D("  f_vco: %llu Hz\n", plan->f_vco);
    D("   f_pd: %llu Hz\n", plan->f_pd);
    D(" ch_div: %ld\n", plan->ch_div);
    D("  pll_n: %ld\n", plan->pll_n);
    D("pll_num: %ld\n", plan->pll_num);
    D("pll_den: %ld\n", plan->pll_den);
    if (plan->sync_div) {
        D("   sync: /%ld (pre: %ld, div: %ld)\n",
          plan->sync_div,
          plan->sysref_pre,
          plan->sysref_div);
        D("    f_b: %llu Hz\n", plan->f_b);
    }
    D("\n");
}

void lmx_set_output_enable(bool en_a, bool en_b) {
    config_r44 |= (1 << 6) | (1 << 7);
    if (en_a)
        config_r44 &= ~(1 << 6);  // reset OUTA_PD
    if (en_b)
        config_r44 &= ~(1 << 7);  // reset OUTB_PD
    lmx_write_reg(44, config_r44);
}

void lmx_set_outa_pwr(int val) {
    config_r44 &= ~0x3F00;
    config_r44 |= (val & 0x3F) << 8;
    lmx_write_reg(44, config_r44);
}

void lmx_set_outb_pwr(int val) {
    config_r45 &= ~0x003F;
    config_r45 |= val & 0x3F;
    lmx_write_reg(45, config_r45);
}

static void lmx_set_ch_div(int divider) {
    // ch_div is a frequency division factor within 1 to 256
    // only the divider = 2^x values are valid

    // Set the OUTA_MUX. 0 = use channel divider
    config_r45 &= ~((1 << 11) | (1 << 12));
    if (divider == 1)
        config_r45 |= (1 << 11);  // directly use VCO
    lmx_write_reg(45, config_r45);

    // we don't use the divider and we are done.
    if (divider == 1)
        return;

    // Set the channel divider value
    unsigned code = 14;
    if (divider == 2)
        code = 0;
    else if (divider == 4)
        code = 1;
    else if (divider == 8)
        code = 3;
    else if (divider == 16)
        code = 5;
    else if (divider == 32)
        code = 7;
    else if (divider == 64)
        code = 9;
    else if (divider == 128)
        code = 12;
    else if (divider == 256)
        code = 14;
    else
        D("Error: Illegal output divider value: %d. Falling back to 256.\n", divider);

    lmx_write_reg(75, (1 << 11) | (code << 6));
}

// Configure reference path, charge pump, sync pins and RFoutB source
static void lmx_set_sync_mode(t_f_plan *plan) {
    bool sync = plan->sync_div > 0;

    // In sync mode, the reference doubler is disabled, the PLL runs at half the phase
    // detector frequency. To keep the same loop gain, the PFD charge-pump current is doubled.
    lmx_update_reg(9, sync ? R9_SYNC : R9_NORMAL);     // reference doubler and multiplier
    lmx_update_reg(14, sync ? R14_SYNC : R14_NORMAL);  // PFD charge pump current
    lmx_update_reg(58, sync ? R58_SYNC : R58_NORMAL);  // SYNC input pin function

    if (sync) {
        // Setup the SYSREF block for continuous master mode on RFoutB
        lmx_update_reg(71, (plan->sysref_pre << 5) | (1 << 3) | 1);  // SYSREF_EN = 1
        lmx_update_reg(72, (plan->sysref_div - 4) / 2);
        lmx_update_reg(73, R73_DLY0);
        lmx_update_reg(74, R74_DLY0);
        lmx_update_reg(46, R46_BASE | 2);  // OUTB_MUX = SYSREF
    } else {
        // Disable the SYSREF block
        lmx_update_reg(71, R71_OFF);
        if (plan->outb_off) {
            // RFoutB unused: OUTB_MUX = VCO, so it doesn't keep the channel divider powered.
            // The RFoutB buffer itself is powered down with lmx_set_output_enable().
            lmx_update_reg(46, R46_BASE | 1);
        } else {
            // Set OUTB_MUX to output the channel divider, or the VCO directly when ch_div == 1
            // that means RFoutB = RFoutA (in phase!)
            lmx_update_reg(46, R46_BASE | ((plan->ch_div == 1) ? 1 : 0));
        }
    }
}

// Pulse the SYNC and SYSREF pin
static void lmx_sync_pulse(void) {
    GPIO_WriteBit(GPIOA, PINA_LMX_SREF, 0);
    GPIO_WriteBit(GPIOA, PINA_LMX_SYNC, 1);
    for (volatile int i = 0; i < 100; i++)
        ;
    GPIO_WriteBit(GPIOA, PINA_LMX_SREF, 1);
    GPIO_WriteBit(GPIOA, PINA_LMX_SYNC, 0);
}

void lmx_write_f_plan(t_f_plan *plan) {
    bool sync = plan->sync_div > 0;

    lmx_set_ch_div(plan->ch_div);
    lmx_set_sync_mode(plan);

    lmx_write_reg(43, plan->pll_num);
    lmx_write_reg(42, plan->pll_num >> 16);
    lmx_write_reg(39, plan->pll_den);
    lmx_write_reg(38, plan->pll_den >> 16);

    // Adjust PH_DLY_SEL according to the N divider
    unsigned pfd_dly_sel;
#if MASH_ORDER == 0
    pfd_dly_sel = (plan->f_vco < 4000000000) ? 0 : 1;
#elif MASH_ORDER == 1
    pfd_dly_sel = (plan->f_vco < 4000000000) ? 1 : 2;
#elif MASH_ORDER == 2
    pfd_dly_sel = (plan->f_vco < 4000000000) ? 1 : 2;
#elif MASH_ORDER == 3
    pfd_dly_sel = (plan->f_vco < 4900000000) ? 2 : 3;
#elif MASH_ORDER == 4
    pfd_dly_sel = (plan->f_vco < 4900000000) ? 4 : 5;
#endif
    lmx_write_reg(37, (pfd_dly_sel << 8) | 5);

    lmx_write_reg(36, plan->pll_n);
    lmx_write_reg(34, 0x0010 | ((plan->pll_n >> 16) & 7));

    // Set FCAL_EN to latch the double-buffered values
    config_r0 |= (1 << 3);
    if (sync)
        config_r0 |= (1 << 14);  // VCO_PHASE_SYNC_EN
    else
        config_r0 &= ~(1 << 14);
    lmx_write_reg(0, config_r0);

    if (sync) {
        // Wait for lock (up to ~10 ms), then align the dividers
        for (unsigned t_end = millis() + 10; millis() < t_end;)
            if (lmx_is_locked())
                break;
        lmx_sync_pulse();
    }
}
