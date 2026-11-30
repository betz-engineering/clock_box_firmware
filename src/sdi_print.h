#pragma once

// printf() over the SDI debug interface of the CH32V (WCH-Link with --enable-sdi-print).
// Replaces the SDK's Debug/debug.c (board_build.use_builtin_debug_code = no).
//
// Unlike the SDK version, output never blocks: if no debugger empties the SDI mailbox
// within SDI_TIMEOUT_LOOPS, the output is dropped until a debugger shows up again.
// So a debug build runs normally with or without the WCH-Link connected.

// Call once at startup, before the first printf()
void sdi_print_init(void);
