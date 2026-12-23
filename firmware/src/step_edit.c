/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
static void step_clear(step_t *st)
{
    st->n = 0;
    st->time = ST_REST;
    st->flags = 0;
    st->vel = 0;
    st->hit = st->acc = 0;
    st->probability = 0;
    st->cond = 0;                                /* (Undertow: its trig condition too, its NUDGE) */
    st->nudge = 0;
}
static int step_tied(const step_t *s, uint32_t k) { return (step_ties(s) >> k) & 1u; }   /* (2.0, #25) note k goes on */
static int32_t note_at(const step_t *s, uint32_t p)  /* (2.0) the note of pitch p in step s (its index), -1: none */
{
    uint32_t k;
    for (k = 0; k < s->n; k++)
        if (s->note[k] == p)
            return (int32_t)k;
    return -1;
}
/* (2.0, #25) NOTES' edit copy (ui_input.c ed_open, ed_close): the notes of step s a next step can tie (bit k): a
 * NOTE's ((a RATCH or FLAM step's own never tie out), a REST's tied */
static uint32_t ed_cont(const step_t *s)
{
    if (s->time == ST_REST || step_ratchet(s) > 1u || (s->flags & SF_FLAM))
        return step_ties(s);
    return s->time == ST_NOTE ? (1u << s->n) - 1u : 0u;
}
/* stored step o unfolded into d, p the one before unfolded (0: none): a TIE as the notes p can tie, tied */
static void ed_unfold(step_t *d, const step_t *o, const step_t *p)
{
    uint32_t k, m;
    *d = *o;
    if (o->time != ST_TIE || !p)
        return;
    d->time = ST_NOTE;
    d->n = d->hit = d->acc = 0;
    for (m = ed_cont(p), k = 0; k < p->n; k++)
        if ((m >> k) & 1u) {
            d->note[d->n] = p->note[k];
            d->acc |= (uint8_t)(1u << d->n++);
        }
}
/* entry k out (the notes above down a place, their ties along); a step left with nothing: cleared; one left with notes
 * going on only: none of its own values (they were its starts') */
static void ed_del(step_t *s, uint32_t k)
{
    uint32_t x, m = s->acc, lo = (1u << k) - 1u, start = !step_tied(s, k);
    for (x = k; x + 1u < s->n; x++)
        s->note[x] = s->note[x + 1u];
    s->n--;
    if (!s->hit)
        s->acc = (uint8_t)((m & lo) | ((m >> 1) & ~lo));
    if (!s->n && !s->hit) {
        step_clear(s);
    } else if (start && !s->hit && step_ties(s) == (1u << s->n) - 1u) {
        s->flags = s->vel = s->probability = s->cond = 0;
        s->nudge = 0;
    }
}
/* pitch p in, tied (it goes on) or not: 0 = no room (4 notes, p there already, a tie onto hits, the TIE of step 1) */
static int ed_add(step_t *s, uint32_t p, uint32_t tie)
{
    if (s->time == ST_TIE || s->n >= 4u || note_at(s, p) >= 0 || (tie && s->hit))
        return 0;
    if (!s->n && !s->hit)
        s->time = ST_NOTE;
    if (!s->hit)
        s->acc = (uint8_t)((s->acc & ~(1u << s->n)) | (tie ? 1u << s->n : 0u));
    s->note[s->n++] = (uint8_t)p;
    return 1;
}
static uint32_t step_vel(const step_t *s) { return s->vel ? s->vel : 96u; }   /* (0: a hit's, an old step's: seq.c) */
