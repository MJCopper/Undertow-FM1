/* SPDX-License-Identifier: GPL-3.0-only */
#define FM1_TICKS_PER_US 1u
static uint32_t fm1_ticks(void) { return 0; }
static uint32_t fm1_input_edges(uint32_t *released) { if (released) *released = 0; return 0; }
static uint32_t fm1_input_note_edges(void) { return 0; }
