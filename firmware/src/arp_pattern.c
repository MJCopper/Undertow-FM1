/* SPDX-License-Identifier: GPL-3.0-only */
/* Offline ARP pattern generation. The source and destination must not overlap. */
static uint32_t arp_seq_random(uint32_t *seed, uint32_t n)
{
    return n ? arp_pick_random(seed) % n : 0u;
}

/* A single held pitch can transpose an entire latched chord. Keep the
 * physical input separate from the pitches used on subsequent rebuilds. */
static uint8_t arp_input[16], arp_keys_count, arp_chord[16], arp_chord_count;
static uint8_t arp_seq_spice;


static uint32_t arp_seq_pool(const track_t *t, const step_t *src, uint32_t len, uint32_t *list,
                             uint32_t *last, uint32_t *seed, uint32_t mode)
{
    uint32_t i, j, k, n = 0;
    if (arp_preview.active && arp_chord_count && t == TSEL) {
        for (i = 0; i < arp_chord_count; i++) {
            uint32_t note = arp_chord[i];
            if (note > 127u)
                continue;
            *last = note;
            for (j = 0; j < n && list[j] != note; j++)
                ;
            if (j == n)
                list[n++] = note;
        }
        if (n)
            return n;
    }
    for (i = 0; i < len; i++) {
        const step_t *s = &src[i];
        if (s->time != ST_NOTE)
            continue;
        uint32_t hits = s->hit, notes = s->n < 4u ? s->n : 4u;
        for (j = 0; j < notes || hits; j++) {
            uint32_t x;
            if (j < notes) {
                x = s->note[j];
            } else {
                x = DRUM_LANE_NOTE[__builtin_ctz(hits)];
                hits &= hits - 1u;
            }
            if (x > 127u)
                continue;
            *last = x;
            for (k = 0; k < n && list[k] != x; k++)
                ;
            if (k == n && n < 64u)
                list[n++] = x;
        }
    }
    if (!n) {
        uint32_t mask = scale_mask(t);
        uint32_t root = (uint32_t)t->p[P_ROOT] % 12u;
        /* Ordered modes need a stable chord even before the first key.
         * Prefer the root, a scale third and fifth, including sparse scales. */
        if (mode <= AM_CHORD && mode != AM_RND && mode != AM_WALK) {
            for (i = 0; i < 12 && n < 3; i++)
                if (i >= (n == 0 ? 0u : n == 1 ? 3u : 7u) && (mask & (1u << i)))
                    list[n++] = 48u + root + i;
            if (!n) list[n++] = 48u + root;
            *last = list[n - 1u];
            return n;
        }
        uint32_t candidates[24], count = 0;
        for (i = 48u; i < 72u; i++)
            if ((mask >> ((i + 120u - root) % 12u)) & 1u)
                candidates[count++] = i;
        while (count && n < 3u) {
            k = arp_seq_random(seed, count);
            list[n++] = candidates[k];
            candidates[k] = candidates[--count];
        }
        if (!n)
            list[n++] = 60u + root;
        *last = list[n - 1u];
    }
    return n;
}

static void arp_seq_sort(uint32_t *list, uint32_t n)
{
    uint32_t i, j, x;
    for (i = 1; i < n; i++)
        for (j = i; j && list[j - 1u] > list[j]; j--) {
            x = list[j];
            list[j] = list[j - 1u];
            list[j - 1u] = x;
        }
}

/* mode is AM_* for a basic pattern, or AM_CHORD + 1 through + 9 for a profile. */
static int arp_seq_generate(const track_t *t, const step_t *src, step_t *dst, uint32_t mode, uint32_t seed)
{
    uint32_t list[65], n, base, oct, i, j, last = 0, len, p, left = 0;
    uint8_t walk = 0;
    if (drum_track(t) || mode <= AM_OFF || mode > AM_CHORD + 9u || src == dst)
        return 0;
    /* Stored pitches already include any keyboard transpose. SEQ+T still
     * applies its own transpose at playback, as it does to the source. */
    seed = seed ? seed : 1u;
    len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    n = arp_seq_pool(t, src, len, list, &last, &seed, mode);
    if (!t->p[P_AORDER])
        arp_seq_sort(list, n);
    base = n;
    oct = (uint32_t)clamp(t->p[P_AOCT], 1, 8);
    n = arp_expand(list, base, oct, mode, t->p[P_AORDER]);
    if (mode == AM_REPEAT)
        list[0] = last, n = 1u;
    memcpy(dst, src, sizeof(step_t) * NSTEP);
    for (i = 0; i < len; i++) {
        step_t *s = &dst[i];
        uint32_t count = 1u, selected = 0, st = AS_ON;
        int32_t transpose = 0;
        s->n = 0;
        s->probability = 0;
        s->cond = TC_NONE;
        s->flags &= SF_ACCENT;
        s->hit = s->acc = 0;
        s->nudge = 0;
        s->time = ST_REST;
        uint32_t tick = i;
        if (mode <= AM_CHORD) {
            uint32_t a = trk_index(t), sp = tick % arp_len(a);
            st = arp_pat[a].st[sp] % AS_N;
            transpose = arp_pat[a].tr[sp];
            if (mode == AM_CHORD) {
                count = base < 4u ? base : 4u;
            } else {
                selected = arp_pick_from(mode, tick, oct, &walk, list, n, &seed);
            }
            if (st == AS_OFF || !t->p[P_APROB] || (arp_seq_random(&seed, 128u) > (uint32_t)t->p[P_APROB]))
                continue;
        } else {
            p = mode - AM_CHORD - 1u;
            if (left) {
                s->time = ST_TIE;
                left--;
                continue;
            }
            if (!t->p[P_APROB] || arp_seq_random(&seed, 100u) >= arp_profile_density[p] ||
                (t->p[P_APROB] < 127 && arp_seq_random(&seed,128u) > (unsigned)t->p[P_APROB]))
                continue;
            selected = arp_seq_random(&seed, n);
            if (p >= 5u && arp_seq_random(&seed, 100u) < (p == 5u ? 20u : 70u + 10u * (p - 6u)) && base > 1u)
                count = 2u + (p >= 7u && base > 2u);
            if ((p == 3u && arp_seq_random(&seed, 4u) == 0u) ||
                (p == 4u && arp_seq_random(&seed, 4u) != 0u) ||
                (p >= 7u && arp_seq_random(&seed, 100u) < (p == 7u ? 70u : 90u)))
                left = 1u + (p == 8u ? 1u + arp_seq_random(&seed, 3u) :
                             p >= 4u && arp_seq_random(&seed, 3u) == 0u);
        }
        for (j = 0; j < count && j < 4u; j++) {
            uint32_t at = mode == AM_CHORD ? j : mode <= AM_CHORD ? selected : (selected + j) % n;
            int32_t shift = mode == AM_CHORD ? 12 * (int32_t)(tick % oct) : 0;
            uint32_t note = (uint32_t)clamp((int32_t)list[at] + transpose + shift + arp_live.transpose[trk_index(t)], 0, 127), k;
            for (k = 0; k < s->n && s->note[k] != note; k++)
                ;
            if (k == s->n)
                s->note[s->n++] = (uint8_t)note;
        }
        if (s->n) {
            /* Independent draws keep changing expression from changing the melody. */
            uint32_t r = seed ^ (i+1u)*2654435761u;
            unsigned spice = arp_seq_spice;
            int delay = (tick & 1u) ? t->p[P_ASWING]*25/100 : 0;
            if (arp_seq_random(&r,100) < spice) {
                unsigned v = arp_seq_random(&r,100);
                if (v < 35) s->flags |= SF_ACCENT;
                else s->vel = 96 - spice/2;
                if (spice > 25 && i%4 && v < (spice-25)/3) {
                    s->n = left = 0;
                    continue;
                }
                if (spice > 25 && v >= 35 && v < 65) {
                    st = AS_STACC;
                    left = 0;
                }
                if (spice > 50 && v > 65)
                    delay += (spice-50)/3;
            }
            if (st == AS_STACC) s->probability = STEP_STACC;
            unsigned hits = arp_seq_random(&r,100) < arp_live.repeat ? 2u : 1u;
            if (spice > 50 && arp_seq_random(&r,100) < spice-50)
                hits = spice > 85 && (r&1u) ? 3u : 2u;
            if (hits > 1) {
                step_set_ratchet(s,hits);
                left = 0;
            }
            s->nudge = (int8_t)clamp(delay,0,60/(int)hits < 31 ? 60/(int)hits : 31);
            if (s->n)
                s->time = ST_NOTE;
        }
    }
    return 1;
}

static void arp_seq_mutate(step_t *steps, uint32_t len, uint32_t amount, uint32_t *seed)
{
    uint8_t positions[NSTEP], notes[4], count;
    uint32_t i, n = 0, chosen;
    for (i = 0; i < len && i < NSTEP; i++)
        if (steps[i].time == ST_NOTE && steps[i].n)
            positions[n++] = (uint8_t)i;
    chosen = n * (amount > 100u ? 100u : amount) / 100u;
    if (chosen < 2u)
        return;
    for (i = 0; i < chosen; i++) {
        uint32_t j = i + arp_seq_random(seed, n - i);
        uint8_t p = positions[i];
        positions[i] = positions[j];
        positions[j] = p;
    }
    /* Remember the permutation so changing the input chord retains the phrasing. */
    uint8_t *order = steps == arp_live.work ? arp_live.order : steps == arp_live.evolved ? arp_live.evolved_order : 0;
    if (order) {
        uint8_t first = order[positions[0]];
        for (i=0; i+1u<chosen; i++) order[positions[i]] = order[positions[i+1u]];
        order[positions[chosen-1u]] = first;
    }
    memcpy(notes, steps[positions[0]].note, sizeof notes);
    count = steps[positions[0]].n;
    for (i = 0; i + 1u < chosen; i++) {
        step_t *dst = &steps[positions[i]], *src = &steps[positions[i + 1u]];
        memcpy(dst->note, src->note, sizeof dst->note);
        dst->n = src->n;
    }
    memcpy(steps[positions[chosen - 1u]].note, notes, sizeof notes);
    steps[positions[chosen - 1u]].n = count;
}
