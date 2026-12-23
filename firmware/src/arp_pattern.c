/* SPDX-License-Identifier: GPL-3.0-only */
/* Offline ARP pattern generation. The source and destination must not overlap. */
static uint32_t arp_seq_random(uint32_t *seed, uint32_t n)
{
    return n ? arp_pick_random(seed) % n : 0u;
}

static uint32_t arp_keys_down, arp_keys_mask;
static uint8_t arp_seq_hold = 1, arp_seq_spice;
static uint8_t arp_keys_order[27], arp_keys_count;

static uint32_t arp_seq_pool(const track_t *t, const step_t *src, uint32_t len, uint32_t *list,
                             uint32_t *last, uint32_t *seed)
{
    uint32_t i, j, k, n = 0;
    if (arp_preview.active == 2u && arp_keys_count) {
        for (i = 0; i < arp_keys_count; i++) {
            uint32_t note = kb_map(t, arp_keys_order[i]);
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
    n = arp_seq_pool(t, src, len, list, &last, &seed);
    if (!t->p[P_AORDER])
        arp_seq_sort(list, n);
    base = n;
    oct = (uint32_t)clamp(t->p[P_AOCT], 1, 8);
    for (i = 1u; i < oct; i++)
        for (j = 0; j < base && n < 64u; j++)
            list[n++] = (uint32_t)clamp((int32_t)list[j] + 12 * (int32_t)i, 0, 127);
    if (mode == AM_REPEAT)
        list[0] = last, n = 1u;
    uint32_t grid = div_samples((uint32_t)t->p[P_SDIV]);
    uint32_t rate = arp_period((uint32_t)t->p[P_ARATE]);
    if (rate < grid)
        rate = grid;
    uint32_t next = 0, event = 0;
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
        if (i * grid + grid / 2u < next && !left)
            continue;
        uint32_t tick = event;
        if (i * grid + grid / 2u >= next) {
            next += rate;
            event++;
        }
        if (mode <= AM_CHORD) {
            uint32_t a = trk_index(t), sp = tick % arp_len(a);
            st = arp_pat[a].st[sp] % AS_N;
            transpose = arp_pat[a].tr[sp];
            if (mode == AM_CHORD) {
                count = base < 4u ? base : 4u;
            } else {
                selected = arp_pick_from(mode, tick, oct, &walk, list, n, &seed);
            }
            if (st == AS_OFF || (arp_seq_random(&seed, 128u) > (uint32_t)t->p[P_APROB]))
                continue;
        } else {
            p = mode - AM_CHORD - 1u;
            if (left) {
                s->time = ST_TIE;
                left--;
                continue;
            }
            if (arp_seq_random(&seed, 100u) >= arp_profile_density[p])
                continue;
            selected = arp_seq_random(&seed, n);
            if (p >= 5u && base > 1u &&
                arp_seq_random(&seed, 100u) < (p == 5u ? 20u : 70u + 10u * (p - 6u)))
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
            uint32_t note = (uint32_t)clamp((int32_t)list[at] + transpose + shift, 0, 127), k;
            for (k = 0; k < s->n && s->note[k] != note; k++)
                ;
            if (k == s->n)
                s->note[s->n++] = (uint8_t)note;
        }
        if (s->n) {
            unsigned variation = (unsigned)((seed + i * 2654435761u) >> 24);
            if (arp_seq_spice && variation < arp_seq_spice) {
                if (variation & 1u)
                    s->flags |= SF_ACCENT;
                else
                    s->n = 0;
            }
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
