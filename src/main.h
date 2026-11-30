#pragma once
#include "font.h"
#include <stdbool.h>
#include <stdint.h>

extern const font_header_t f_missingplanet;
extern const font_header_t f_chikarego2;
extern const font_header_t f_profont;

#ifndef GIT_REV
#define GIT_REV "?"
#endif

#define TITLE_STR ("clock_box " GIT_REV)

// Build with -D LOG_ENABLE=0 to remove debug log if flash gets tight.
#ifndef LOG_ENABLE
#define LOG_ENABLE 1
#endif

#if (LOG_ENABLE)
#include <stdio.h>
#define D(format, ...) printf(format, ##__VA_ARGS__)
#else
#define D(X...)
#endif

// Assembly variant of the PCB (selected by populating resistors)
// 0: the 2 SMAs output RFoutA_P and RFoutA_N
// 1: the 2 SMAs output RFoutA_P and RFoutB_P. RFoutB can be used as sync output.
#ifndef HAS_SYNC_OUT
#define HAS_SYNC_OUT 0
#endif

#define F_MIN 12500000
#define F_MAX 6400000000

// PORTA
#define PINA_LMX_SREF (1 << 1)
#define PINA_LMX_SYNC (1 << 2)
#define PINA_LMX_CE (1 << 3)
#define PINA_LMX_CSB (1 << 4)
#define PINA_LMX_SCK (1 << 5)
#define PINA_LMX_SDO (1 << 6)
#define PINA_LMX_SDI (1 << 7)
#define PINA_LMX_RCLK (1 << 9)
#define PINA_LMX_RDIR (1 << 15)

// PORTB
#define PINB_ENC_A (1 << 0)
#define PINB_ENC_B (1 << 1)
#define PINB_ENC_SW (1 << 3)
#define PINB_ROCK_A (1 << 4)
#define PINB_ROCK_B (1 << 5)
#define PINB_SCL (1 << 6)
#define PINB_SDA (1 << 7)
#define PINB_BOOT0 (1 << 8)

// PORTD
#define PIND_ROCK_SW (1 << 0)

bool set_p_set(int val);
int get_p_set(void);

void f_set_to_buf(char *char_buf);
bool set_f_set(int64_t f_set);

#if HAS_SYNC_OUT
// Set the sync output divider R (f_B = f_A / R). Returns false if invalid.
// R = 1 disables sync mode, then RFoutB is a copy of RFoutA.
bool set_sync_div(int val);
int get_sync_div(void);
#endif
