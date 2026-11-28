#pragma once
#include <stdbool.h>
#include <stdint.h>

// Returns true if a calibration table is compiled in
bool power_cal_valid(void);

// Approximate output power of RFoutA in [dBm], rounded to an integer.
// Interpolated from the calibration table in power_cal_table.h
int power_cal_dbm(uint64_t f_hz, int code);
