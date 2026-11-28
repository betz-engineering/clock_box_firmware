#pragma once
#include <stdint.h>

// Simple wear leveling
// Divide the flash page into N slots. Write them sequentially. Always load
// the last slot by checking if a slot is empty or not.
// When all slots are written, erase the whole page and start again.

typedef struct {
    int64_t f_set;
    uint8_t pwr_a_set;
    uint8_t pwr_b_set;
    uint8_t pwr_on_flags;
    uint8_t digit_select;
    uint16_t sync_div;  // R of the sync output (f_B = f_A / R)
    uint16_t pad;
} t_nvm_state;

// #define FLASH_SAVE_ADDR 0x08007C00  // last page in fast 32 kB program memory
// #define FLASH_SAVE_ADDR 0x08008000  // first page in slow flash
#define FLASH_SAVE_ADDR 0x08037c00             // last page in slow 224 kB flash
#define FLASH_SLOT_SIZE (sizeof(t_nvm_state))  // [bytes] better be divisible by 4

// Loads the last slot into buf. Writes FLASH_SLOT_SIZE bytes into buf.
// Returns 1 on success, 0 on failure (or empty flash)
int load_slot(uint8_t *buf);

// writes FLASH_SLOT_SIZE + 4 byte checksum into the next slot.
// Erases flash page if all slots are full.
void save_slot(uint8_t *buf);
