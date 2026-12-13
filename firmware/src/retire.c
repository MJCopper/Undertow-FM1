/* SPDX-License-Identifier: GPL-3.0-only */

static void retired_note_on(struct track *t, voice_t *v) { (void)t; (void)v; }
static void retired_render(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    (void)t; (void)v; (void)out; (void)n; (void)m;
}
#define RT_P {"-", 0, 0, 127, 0, F_INT, 0}
static const engine_t ENG_RETIRED = {
    .name = "-",
    .page_title = {"-", "-"},
    .edit = {RT_P, RT_P, RT_P, RT_P, RT_P, RT_P, RT_P, RT_P},   /* (0..127: a stored value fits until it converts) */
    .note_on = retired_note_on,
    .render = retired_render,
    .knob = {P_E0, P_E1, P_E2, P_E3},
};
#undef RT_P

static int eng_retired(uint32_t e)
{
    if (e >= NENGINES)                   /* (not an engine: never one, as eng_ok) */
        return 0;
    return e == ENGI_ANALOG || e == ENGI_TRIO || e == ENGI_WHEEL || e == ENGI_NOISE || e == ENGI_DRUMX ||
           (!UNDERTOW_SAMPLER && e == ENGI_SAMPLE) || (!UNDERTOW_SLICE && e == ENGI_SLICE);
}
