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
    uint8_t open, track, category, dirty, engine, preset, user, page, home, performance, filter, paused;
} pb;

static int pb_next(pb_iter_t *it, pb_ref_t *ref)
{
    while (it->engine_rank < NENG_SHOWN) {
        unsigned e = eng_vis(it->engine_rank);
        const engine_t *en = ENGINES[e];
        if ((!pb.filter || eng_vis(pb.filter-1) == e) && eng_allowed(pb.track, e)) {
            while (it->slot < en->npresets) {
                unsigned k = it->slot++;
                if (preset_orig(en, k) == k && (!list_mode() || preset_in_list(e,k))) {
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
        if (up_used(k) && eng_allowed(pb.track, up_engine(k)) &&
            (!pb.filter || eng_vis(pb.filter-1) == up_engine(k)) && (!list_mode() || preset_in_list(NENGINES,k))) {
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

#include "sound_audition.c"

static int pb_still_audible(void)
{
    const track_t *t = &trk[pb.track];
    return sound_session_current(pb.track) &&
           t->eng_req == pb.engine && t->preset == pb.preset && t->user == pb.user;
}

static int pb_same_context(void)
{
    return pb.track == song.sel &&
           pb.page == ui.page && pb.home == ui.home && pb.performance == gn.visible;
}

static void pb_preview(void)
{
    pb_ref_t ref = {NENGINES, UP_SLOTS};
    uint8_t patch[FP_SIZE + 1u];
    pb_rows(pb.row[pb.category], &ref, 1);
    if (ref.engine == NENGINES && ref.slot == UP_SLOTS)
        return;
    const pb_ref_t *candidate = sound_candidate();
    if (candidate && ref.engine == candidate->engine && ref.slot == candidate->slot)
        return;
    if (ref.engine == NENGINES) {
        up_prepare_patch(ref.slot, patch);
        if (up_storage_error()) {
            ui_message("SOUND READ ERROR");
            return;
        }
    }
    uint32_t guard = motion_guard();
    if (!pb_still_audible()) {
        motion_unguard(guard);
        return;
    }
    track_t *t = &trk[pb.track];
    unsigned k = pb.track;
    if (!sound_preview(t, k, pb.engine, ref, patch)) {
        motion_unguard(guard);
        return;
    }
    pb.engine = t->eng_req;
    pb.preset = t->preset;
    pb.user = t->user;
    preset_audition = (uint8_t)(k + 1u);
    kb_prev &= ~kb_audition;                       /* audition a new candidate with any held audition keys */
    kb_audition = 0;
    motion_unguard(guard);
}

static void pb_close(int load)
{
    if (!pb.open)
        return;
    uint8_t patch[FP_SIZE + 1u];
    int patch_ok = 1;
    const pb_ref_t *candidate = sound_candidate();
    if (load && pb.users == up_gen && candidate && candidate->engine == NENGINES) {
        up_prepare_patch(candidate->slot, patch);
        patch_ok = !up_storage_error();
    }
    uint32_t guard = motion_guard();
    int commit = load && pb.count[pb.category] && patch_ok && pb_same_context() && pb.users == up_gen && candidate;
    if (!patch_ok) ui_message("SOUND READ ERROR");
    if (candidate && pb_still_audible()) {
        track_t *t = &trk[pb.track];
        sound_finish_preview(t, pb.engine, commit, patch);
    }
    if (!commit) {
        gen_silent_keys |= kb_audition & fm1_in.notes;
        for (unsigned k = 0; k < 27; k++)
            if ((kb_audition >> k) & 1u) kb_note[k] = KB_SILENT;
        kb_audition = 0;
    }
    preset_audition = 0;
    pb.open = 0;
    sound_session_end();
    motion_unguard(guard);
    ui.force = 1;
    gn.dirty = 1;
}

static void pb_index(void)
{
    memset(pb.count, 0, sizeof pb.count);
    memset(pb.row, 0, sizeof pb.row);
    pb.category = PC_ALL;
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
    pb.dirty = 1;
}

/* Library edits must never commit a sound just because the player paused. */
static void pb_library(int engine, int mark, int list)
{
    unsigned category = pb.category, row = pb.row[category];
    if (mark && pb.count[pb.category]) {
        pb_ref_t ref;
        pb_rows(pb.row[pb.category], &ref, 1);
        if (favorite_set(ref.engine, ref.slot, mark > 0)) settings_later();
    }
    if (list) {
        unsigned v = clamp((int)list_mode() + list, 0, PT_N);
        favorites.filter = v == 1;
        ui_ptag = v > 1 ? v - 1 : 0;
        settings_later();
    }
    if (engine) {
        int dir = engine > 0 ? 1 : -1;
        do {
            pb.filter = (pb.filter + NENG_SHOWN + 1 + dir) % (NENG_SHOWN + 1);
        } while (pb.filter && !eng_allowed(pb.track, eng_vis(pb.filter-1)));
    }
    pb_index();
    if (list || engine) pb.category = PC_ALL;
    else if (pb.count[category]) {
        pb.category = category;
        pb.row[category] = row < pb.count[category] ? row : pb.count[category]-1;
    }
    pb.paused = 1;
    if (pb.count[pb.category] && (list || engine || sound_candidate())) pb_preview();
}

static void pb_turn(int steps)
{
    if (!pb.open) {
        memset(&pb, 0, sizeof pb);
        pb.track = song.sel;
        pb.users = up_gen;
        sound_session_begin(pb.track);
        pb.engine = TSEL->eng_req;
        pb.preset = TSEL->preset;
        pb.user = TSEL->user;
        pb.page = ui.page;
        pb.home = ui.home;
        pb.performance = gn.visible;
        pb_index();
        pb.open = 1;
    }
    if (!pb.count[pb.category]) { pb.paused = pb.dirty = 1; return; }
    pb.paused = 0;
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
    if (!pb.count[PC_ALL]) return;
    unsigned old = pb.category;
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
    if (pb.category == old && pb.paused) return;
    pb.paused = 0;
    pb.at = fm1_ms;
    pb.dirty = 1;
    pb_preview();
}
