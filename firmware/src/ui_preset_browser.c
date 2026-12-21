/* SPDX-License-Identifier: GPL-3.0-only */
/* Preset references remain engine/slot pairs. A highlighted sound is a reversible audition. */
#define PB_IDLE_MS 3000u
typedef struct { uint8_t engine, slot; } pb_ref_t;
typedef struct { uint8_t engine_rank, slot; } pb_iter_t;
static const uint8_t PB_ORDER[] = {PC_ALL, PC_FAVORITE, PC_USER, PC_BASS, PC_LEAD,
    PC_PAD, PC_KEYS, PC_PLUCK, PC_WIND, PC_MALLET, PC_DRUM, PC_LOOP, PC_FX};
static const char *const PB_NAME[PC_N] = {
    "ALL", "BASS", "LEADS", "PADS & STRINGS", "KEYS & ORGAN", "PLUCKS & GUITARS",
    "DRUMS & PERC.", "FX & TEXTURES", "BRASS & WINDS", "BELLS & MALLETS",
    "LOOPS & SLICES", "FAVORITES", "USER"
};
static struct {
    uint32_t at, users;
    uint16_t count[PC_N], row[PC_N];
    uint8_t open, track, category, dirty, engine, preset, user, page, home, performance;
} pb;

static int pb_next(pb_iter_t *it, pb_ref_t *ref)
{
    while (it->engine_rank < NENG_SHOWN) {
        unsigned e = eng_vis(it->engine_rank);
        const engine_t *en = ENGINES[e];
        if (eng_allowed(pb.track, e)) {
            while (it->slot < en->npresets) {
                unsigned k = it->slot++;
                if (preset_orig(en, k) == k) {
                    *ref = (pb_ref_t){e, k};
                    return 1;
                }
            }
        }
        it->engine_rank++;
        it->slot = 0;
    }
    while (it->slot < UP_SLOTS) {
        unsigned k = it->slot++;
        if (up_used(k) && eng_allowed(pb.track, up_engine(k))) {
            *ref = (pb_ref_t){NENGINES, k};
            return 1;
        }
    }
    return 0;
}

static unsigned pb_category(pb_ref_t ref)
{
    if (ref.engine == NENGINES)
        return up_category(ref.slot);
    unsigned category = preset_category(&ENGINES[ref.engine]->presets[ref.slot]);
    return category > PC_ALL && category < PC_FAVORITE ? category : PC_FX;
}

static int pb_matches(pb_ref_t ref, unsigned category)
{
    return category == PC_ALL || (category == PC_FAVORITE ? favorite_has(ref.engine, ref.slot) :
           (category == PC_USER && ref.engine == NENGINES) || category == pb_category(ref));
}

static void pb_rows(unsigned first, pb_ref_t *rows, unsigned n)
{
    pb_iter_t it = {0};
    pb_ref_t ref;
    while (n && pb_next(&it, &ref)) {
        if (!pb_matches(ref, pb.category))
            continue;
        if (first)
            first--;
        else {
            *rows++ = ref;
            n--;
        }
    }
}

/* One browser session owns one reversible sound. Runtime voices and the
 * sequencer keep running, and automation events are never rewritten here. */
static uint8_t pb_fm6_patch[FP_SIZE + 1u], pb_fm6_own[FM6_PACKED];
static struct {
    /* The sound parameters use the same signed byte range as user presets. */
    int8_t values[P_COUNT];
    dx_lane_t kit[DV_NLANE];
    uint8_t engine, preset, user, slot, own_ok, revision, active;
    pb_ref_t ref;
} pb_original __attribute__((section(".ramx")));

static int pb_still_audible(void)
{
    const track_t *t = &trk[pb.track];
    return esnd_revision[pb.track] == pb_original.revision &&
           t->eng_req == pb.engine && t->preset == pb.preset && t->user == pb.user;
}

static int pb_same_context(void)
{
    return pb.track == song.sel &&
           pb.page == ui.page && pb.home == ui.home && pb.performance == gn.visible;
}

/* Called under the same guard as applying the next sound. */
static void pb_restore_sound(track_t *t)
{
    unsigned k = pb.track, bit = 1u << k;
    motion_restore(t);
    for (unsigned i = 0; i < P_COUNT; i++)
        if (!param_kept(i))
            t->p[i] = pb_original.values[i];
    t->eng_req = pb_original.engine;
    t->preset = pb_original.preset;
    t->user = pb_original.user;
    memcpy(dx_kit_of(t), pb_original.kit, sizeof pb_original.kit);
    if (t->eng_req == ENGI_FM6 || pb.engine == ENGI_FM6) {
        fm6_set_patch(k, pb_fm6_patch);
        memcpy(fm6_own[k], pb_fm6_own, sizeof pb_fm6_own);
        fm6_slot[k] = pb_original.slot;
        fm6_own_ok = (uint8_t)((fm6_own_ok & ~bit) | pb_original.own_ok);
    }
}

static void pb_apply_ref(track_t *t, pb_ref_t ref)
{
    if (ref.engine == NENGINES) {
        up_apply_sound(t, ref.slot);
    } else {
        t->eng_req = ref.engine;
        apply_preset_sound(t, ref.slot, ref.engine == ENGI_DRUM ? drum_pkit(ref.slot) : 0u);
    }
}

static void pb_preview(void)
{
    pb_ref_t ref = {NENGINES, UP_SLOTS};
    pb_rows(pb.row[pb.category], &ref, 1);
    if (ref.engine == NENGINES && ref.slot == UP_SLOTS)
        return;
    if (pb_original.active && ref.engine == pb_original.ref.engine && ref.slot == pb_original.ref.slot)
        return;
    uint32_t guard = motion_guard();
    if (!pb_still_audible()) {
        motion_unguard(guard);
        return;
    }
    track_t *t = &trk[pb.track];
    unsigned k = pb.track;
    if (!pb_original.active) {
        for (unsigned i = 0; i < P_COUNT; i++) {
            if (param_kept(i))
                continue;
            int16_t value = motion_base_value(t, i);
            if (value < -128 || value > 127) {
                motion_unguard(guard);
                return;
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
    } else {
        pb_restore_sound(t);
    }
    pb_apply_ref(t, ref);
    motion_rebase(t);
    panic_req |= (uint8_t)(1u << k);
    pb.engine = t->eng_req;
    pb.preset = t->preset;
    pb.user = t->user;
    pb_original.ref = ref;
    pb_original.active = 1;
    preset_audition = (uint8_t)(k + 1u);
    kb_prev &= ~kb_audition;                       /* audition a new candidate with any held audition keys */
    kb_audition = 0;
    motion_unguard(guard);
}

static void pb_close(int load)
{
    if (!pb.open)
        return;
    uint32_t guard = motion_guard();
    int commit = load && pb_same_context() && pb.users == up_gen && pb_original.active;
    if (pb_original.active && pb_still_audible()) {
        track_t *t = &trk[pb.track];
        pb_restore_sound(t);
        if (commit) {
            pb_ref_t ref = pb_original.ref;
            unsigned kit = ref.engine == ENGI_DRUM && drum_pkit(ref.slot);
            load_begin(t, UNDO_SOUND | (kit ? UNDO_KIT : 0u));
            pb_apply_ref(t, ref);
            load_end(t);
            sync_reload = 1;
        } else {
            motion_rebase(t);
            panic_req |= (uint8_t)(1u << pb.track);
        }
    }
    if (!commit) {
        gen_silent_keys |= kb_audition & fm1_in.notes;
        for (unsigned k = 0; k < 27; k++)
            if ((kb_audition >> k) & 1u) kb_note[k] = KB_SILENT;
        kb_audition = 0;
    }
    preset_audition = 0;
    pb.open = 0;
    pb_original.active = 0;
    motion_unguard(guard);
    ui.force = 1;
    gn.dirty = 1;
}

static void pb_turn(int steps)
{
    if (!pb.open) {
        memset(&pb, 0, sizeof pb);
        pb.track = song.sel;
        pb.users = up_gen;
        pb_original.revision = esnd_revision[pb.track];
        pb_original.active = 0;
        pb.engine = TSEL->eng_req;
        pb.preset = TSEL->preset;
        pb.user = TSEL->user;
        pb.page = ui.page;
        pb.home = ui.home;
        pb.performance = gn.visible;
        unsigned user = user_of(TSEL);
        pb_iter_t it = {0};
        pb_ref_t ref;
        while (pb_next(&it, &ref)) {
            unsigned cat = ref.engine == NENGINES ? PC_USER : pb_category(ref);
            if ((user < UP_SLOTS && ref.engine == NENGINES && ref.slot == user) ||
                (user == UP_SLOTS && ref.engine < NENGINES && ref.engine == TSEL->eng_req &&
                 ref.slot == preset_orig(ENGINES[ref.engine], TSEL->preset))) {
                pb.category = cat;
                pb.row[cat] = pb.count[cat];
                pb.row[PC_ALL] = pb.count[PC_ALL];
            }
            pb.count[cat]++;
            unsigned primary = pb_category(ref);
            if (primary != cat)
                pb.count[primary]++;
            pb.count[PC_ALL]++;
            pb.count[PC_FAVORITE] += favorite_has(ref.engine, ref.slot) != 0;
        }
        if (!pb.count[PC_ALL])
            return;
        pb.open = 1;
    }
    unsigned cat = pb.category;
    int32_t count = pb.count[cat];
    pb.row[cat] = (uint16_t)(((int32_t)pb.row[cat] + steps % count + count) % count);
    pb.at = fm1_ms;
    pb.dirty = 1;
    if (steps)
        pb_preview();
}

static void pb_select(int steps)
{
    int i = 0, direction = steps < 0 ? -1 : 1;
    while (PB_ORDER[i] != pb.category)
        i++;
    unsigned remaining = (unsigned)(steps < 0 ? -(int64_t)steps : steps);
    while (remaining-- && i + direction >= 0 && i + direction < (int)NELEM(PB_ORDER)) {
        do {
            i += direction;
        } while (!pb.count[PB_ORDER[i]] && i + direction >= 0 && i + direction < (int)NELEM(PB_ORDER));
        if (pb.count[PB_ORDER[i]])
            pb.category = PB_ORDER[i];
    }
    pb.at = fm1_ms;
    pb.dirty = 1;
    pb_preview();
}
