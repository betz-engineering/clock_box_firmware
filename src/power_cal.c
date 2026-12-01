#include "power_cal.h"
#include "power_cal_table.h"

#if POWER_CAL_VALID

bool power_cal_valid(uint64_t f_hz) { return f_hz <= POWER_CAL_F_MAX; }

// Find the index i with axis[i] <= x < axis[i + 1] and the 8 bit fraction t (0 .. 256)
// of x in between. Clamps to the ends of the axis.
// Must match axis_frac() in util/power_cal.py
static int axis_frac(const uint32_t *axis, int n, uint32_t x, int32_t *t) {
    if (x <= axis[0]) {
        *t = 0;
        return 0;
    }
    if (x >= axis[n - 1]) {
        *t = 256;
        return n - 2;
    }
    int i = 0;
    while (x >= axis[i + 1])
        i++;
    *t = (uint64_t)(x - axis[i]) * 256 / (axis[i + 1] - axis[i]);
    return i;
}

int power_cal_dbm(uint64_t f_hz, int code) {
    int32_t tf, tc;
    int i = axis_frac(power_cal_f_khz, POWER_CAL_N_F, f_hz / 1000, &tf);
    int j = axis_frac(power_cal_code, POWER_CAL_N_CODE, code < 0 ? 0 : code, &tc);

    // Bilinear interpolation, result in 0.5 dB units * 65536
    const int8_t *r0 = power_cal_dbm_x2[i];
    const int8_t *r1 = power_cal_dbm_x2[i + 1];
    int32_t v0 = r0[j] * (256 - tc) + r0[j + 1] * tc;
    int32_t v1 = r1[j] * (256 - tc) + r1[j + 1] * tc;
    int32_t v = v0 * (256 - tf) + v1 * tf;

    // Round to integer dBm (half away from zero)
    return (v + (v >= 0 ? 65536 : -65536)) / 131072;
}

#else

bool power_cal_valid(uint64_t f_hz) { return false; }

int power_cal_dbm(uint64_t f_hz, int code) { return 0; }

#endif
