/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static int project_present(project_result_t result)
{
    switch (result) {
    case PS_SAVE_OK: ui_message("SAVED"); return 0;
    case PS_SAVE_RAM: ui_message("SAVED UNTIL POWER OFF"); return 0;
    case PS_SAVE_SLOT: return 1;
    case PS_SAVE_NO_FLASH: ui_message("NO PROJECT FLASH"); return 1;
    case PS_SAVE_BUSY: ui_message("STOP TO SAVE"); return 1;
    case PS_SAVE_PATTERNS: ui_way("PATTERNS FULL", WAY_PATTERNS); return 1;
    case PS_SAVE_FORMAT: ui_message("SAVE FORMAT ERROR"); return 2;
    case PS_SAVE_FULL: ui_message("PROJECT STORAGE FULL"); return 2;
    case PS_SAVE_STORAGE: ui_message("PROJECT STORAGE ERROR"); return 2;
    case PS_EMPTY: ui_message("EMPTY SLOT"); return 1;
    case PS_RENAMED: ui_message("RENAMED"); return 0;
    case PS_RENAMED_RAM: ui_message("RENAMED UNTIL POWER OFF"); return 0;
    case PS_DELETE_BUSY: ui_message("STOP TO DELETE"); return 1;
    case PS_DELETE_IO: ui_message("DELETE ERROR"); return 2;
    case PS_DELETED: ui_message("PROJECT DELETED"); return 0;
    case PS_DELETED_RAM: ui_message("DELETED UNTIL POWER OFF"); return 0;
    case PS_LOADED:
        ui.force = 1;
        ui_message("LOADED");
        return 0;
    case PS_PATTERN_DATA: ui_message("PATTERN DATA ERROR"); return 2;
    default: ui_message("SAVE ERROR"); return 2;
    }
}
static int project_save(uint32_t slot) { return project_save_as(slot, 0); }
static int project_save_as(uint32_t slot, const char *name)
{
    return project_present(project_store_slot(slot, name));
}
static int project_rename(uint32_t slot, const char *name)
{
    return project_present(project_rename_slot(slot, name));
}
static int project_erase(uint32_t slot)
{
    return project_present(project_delete_slot(slot));
}
static void project_load(uint32_t slot)
{
    if (slot >= PROJECT_SLOTS) return;
    pb_close(0);
    if (!project_present(project_load_slot(slot)))
        memset(snd_said, 0, sizeof snd_said);
}
static int project_restore_runtime(const project_t *input)
{
    if (project_apply_runtime(input)) return 1;
    project_present(PS_LOADED);
    memset(snd_said, 0, sizeof snd_said);
    return 0;
}
