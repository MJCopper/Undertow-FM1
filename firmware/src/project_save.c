/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Foreground project save. The caller presents the outcome after storage and
 * runtime state agree. PS_SAVE_RAM distinguishes the volatile fallback. */
static project_result_t project_store_slot(uint32_t slot, const char *name)
{
    if (slot >= PROJECT_SLOTS) return PS_SAVE_SLOT;
#if UNDERTOW_FLASH
    if (slot >= 4u && !flash_ok) return PS_SAVE_NO_FLASH;
#endif
    if (transport_busy()) return PS_SAVE_BUSY;
    if (PS_ENABLED && ps_ensure()) return PS_SAVE_STORAGE;
    int kept = keep_all();
    if (kept) return kept == 1 ? PS_SAVE_PATTERNS : PS_SAVE_IO;
    project_t *p = &proj_scratch;
    project_capture(p);
    if (name) {
        memset(p->name, 0, sizeof p->name);
        memcpy(p->name, name, str_len(name) < PROJ_NAME_LEN ? str_len(name) : PROJ_NAME_LEN);
    }
    proj_wire_gen++;
    if (!proj_pack2(&proj_wire, p, PROJ_SKF)) return PS_SAVE_FORMAT;
    if(PS_ENABLED && ps_snapshot(proj_wire.raw,1))return PS_SAVE_FULL;

#if UNDERTOW_FLASH
    if (flash_ok && st_save(proj_object(slot), &proj_wire, PROJ_SKF->size))
        return PS_SAVE_IO;
#endif
    memcpy(proj_at(slot), &proj_wire, sizeof proj_wire);
    project_slots_generation++;
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = (uint8_t)slot;
    project_clean();
#if UNDERTOW_FLASH
    if (flash_ok) return PS_SAVE_OK;
#endif
    return PS_SAVE_RAM;
}
