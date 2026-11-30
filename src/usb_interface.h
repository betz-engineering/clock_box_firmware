#pragma once

// Poll this in the main-loop
void cdc_task(void);

// Copy debug log output to the CDC terminal, if enabled with the `d` command
void usb_log_write(const char *buf, int n);
