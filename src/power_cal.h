#pragma once
#include <stdbool.h>
#include <stdint.h>

// Calibration is only measured up to this frequency. Above, the display shows the raw
// register value. Above 3.2 GHz, RFoutA comes directly from the VCO (different output path).
#define POWER_CAL_F_MAX 3000000000ULL

// Returns true if a calibration table is compiled in and f_hz is within its range
bool power_cal_valid(uint64_t f_hz);

// Approximate output power of RFoutA in [dBm], rounded to an integer.
// Interpolated from the calibration table in power_cal_table.h
int power_cal_dbm(uint64_t f_hz, int code);
