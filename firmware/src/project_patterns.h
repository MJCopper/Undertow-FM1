/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* Project-local IDs map to immutable records. This occupies previously unused SKF5 padding. */
#define PS_MAP_AT 2984u
#define PS_MAP_MAGIC 0x324c5053u
#define PS_RECORDS 192u
#define PS_ENABLED (UNDERTOW_FLASH && !BOARD_SMK37)
static uint8_t ps_active[NPAT],ps_transfer[NPAT];
static uint8_t ps_local,ps_importing,ps_exporting;
static int ps_map_ok(const uint8_t *map);
static int ps_boot(void);
static int ps_ensure(void);
static void fm1_wdt_feed(void);
static int ps_read_key(uint32_t key,void *dst);
static int ps_put(const uint8_t *record);
static int ps_select(const uint8_t *raw);
static int ps_snapshot(uint8_t *raw,int all);

static void ps_attach(uint8_t *raw,const uint8_t *map);
static int ps_raw_local(const uint8_t *raw);
static void ps_copy_map(uint8_t *out,const uint8_t *raw);
