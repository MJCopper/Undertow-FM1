/* SPDX-License-Identifier: GPL-3.0-only */
/* One browser session owns one reversible sound. Runtime voices and the
 * sequencer keep running, and automation events are never rewritten here. */
static uint8_t pb_fm6_patch[FP_SIZE + 1u], pb_fm6_own[FM6_PACKED];
static struct {
    /* The sound parameters use the same signed byte range as user presets. */
    int8_t values[P_COUNT];
    dx_lane_t kit[DV_NLANE];
    uint8_t engine, preset, user, slot, own_ok, revision, active;
    pb_ref_t ref;
} pb_original
#if BOARD_SMK37
    __attribute__((section(".ramx")))
#endif
    ;

static void sound_session_begin(unsigned track)
{
    pb_original.active = 0;
    pb_original.revision = esnd_revision[track];
}

static void sound_session_end(void) { pb_original.active = 0; }
static int sound_session_current(unsigned track)
{
    return pb_original.revision == esnd_revision[track];
}

/* A non-null candidate identifies an active audition. */
static const pb_ref_t *sound_candidate(void)
{
    return pb_original.active ? &pb_original.ref : 0;
}

/* Called under the same guard as applying the next sound. */
static void sound_restore(track_t *t, unsigned preview_engine)
{
    unsigned k = (unsigned)(t - trk), bit = 1u << k;
    motion_restore(t);
    for (unsigned i = 0; i < P_COUNT; i++)
        if (!param_kept(i))
            t->p[i] = pb_original.values[i];
    t->eng_req = pb_original.engine;
    t->preset = pb_original.preset;
    t->user = pb_original.user;
    memcpy(dx_kit_of(t), pb_original.kit, sizeof pb_original.kit);
    if (t->eng_req == ENGI_FM6 || preview_engine == ENGI_FM6) {
        fm6_set_patch(k, pb_fm6_patch);
        memcpy(fm6_own[k], pb_fm6_own, sizeof pb_fm6_own);
        fm6_slot[k] = pb_original.slot;
        fm6_own_ok = (uint8_t)((fm6_own_ok & ~bit) | pb_original.own_ok);
    }
}

static void sound_apply_ref(track_t *t, pb_ref_t ref, const uint8_t *patch)
{
    if (ref.engine == NENGINES) {
        up_apply_sound(t, ref.slot, patch);
    } else {
        t->eng_req = ref.engine;
        apply_preset_sound(t, ref.slot, ref.engine == ENGI_DRUM ? drum_pkit(ref.slot) : 0u);
    }
}

/* Caller holds the motion guard across capture and application. */
static int sound_capture(track_t *t, unsigned k)
{
    mom_back(t); /* Snapshot the sound before any momentary knob edits. */
    for (unsigned i = 0; i < P_COUNT; i++) {
        if (param_kept(i))
            continue;
        int16_t value = motion_base_value(t, i);
        if (value < -128 || value > 127) {
            return 0;
        }
        pb_original.values[i] = (int8_t)value;
    }
    pb_original.engine = t->eng_req;
    pb_original.preset = t->preset;
    pb_original.user = t->user;
    pb_original.slot = fm6_slot[k];
    pb_original.own_ok = fm6_own_ok & (1u << k);
    memcpy(pb_fm6_patch, fm6_patch[k], sizeof pb_fm6_patch);
    memcpy(pb_fm6_own, fm6_own[k], sizeof pb_fm6_own);
    memcpy(pb_original.kit, dx_kit_of(t), sizeof pb_original.kit);
    motion_restore(t);
    return 1;
}

static int sound_preview(track_t *t, unsigned k, unsigned previous_engine, pb_ref_t ref, const uint8_t *patch)
{
    if (!pb_original.active) {
        if (!sound_capture(t, k)) {
            return 0;
        }
    } else {
        sound_restore(t, previous_engine);
    }
    sound_apply_ref(t, ref, patch);
    motion_rebase(t);
    panic_req |= (uint8_t)(1u << k);
    pb_original.ref = ref;
    pb_original.active = 1;
    return 1;
}

static void sound_finish_preview(track_t *t, unsigned previous_engine, int commit, const uint8_t *patch)
{
    sound_restore(t, previous_engine);
    if (commit) {
        pb_ref_t ref = pb_original.ref;
        unsigned kit = ref.engine == ENGI_DRUM && drum_pkit(ref.slot);
        load_begin(t, UNDO_SOUND | (kit ? UNDO_KIT : 0u));
        sound_apply_ref(t, ref, patch);
        load_end(t);
        sync_reload = 1;
    } else {
        motion_rebase(t);
        panic_req |= (uint8_t)(1u << trk_index(t));
    }
}
