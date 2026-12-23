/* SPDX-License-Identifier: GPL-3.0-only */
/* The foreground input pass owns each encoder read once, including empty reads.
 * A detent that arrives after that read stays in the panel counter for the next
 * pass. An overlay may explicitly consume all roles it leaves unused. */
typedef struct {
    uint32_t buttons, notes, ticks;
} control_frame_t;

#define CONTROL_ACTIVE 0x80u
_Static_assert(NE < 8, "encoder roles must fit the foreground read mask");
static uint8_t control_reads;
static uint32_t control_button_state, control_button_blocked;
static uint16_t control_page_owner, control_gesture_owner;

static uint32_t control_buttons(void)
{
    return control_reads ? control_button_state : fm1_in.buttons;
}

static uint32_t control_button_bit(unsigned label)
{
    return 1u << panel.btn[label];
}

static int control_button_held(unsigned label)
{
    return (control_buttons() & control_button_bit(label)) != 0;
}

static control_frame_t control_begin(void)
{
    control_reads = CONTROL_ACTIVE;
    control_button_state = fm1_in.buttons;
    control_button_blocked &= control_button_state;
    control_button_state &= ~control_button_blocked;
    return (control_frame_t){fm1_input_edges(0) & ~control_button_blocked,
                             fm1_input_note_edges(), fm1_ticks()};
}

static void control_end(void) { control_reads = 0; }

static __attribute__((noinline,minsize)) int32_t control_take(uint32_t role)
{
    unsigned bit = 1u << role;
    if (control_reads & bit)
        return 0;
    if (control_reads)
        control_reads |= (uint8_t)bit;
    return panel_enc(role);
}

static void control_drop(void)
{
    for (unsigned role = 0; role < NE; role++)
        (void)control_take(role);
}

static void control_suspend_buttons(void)
{
    control_button_blocked |= fm1_in.buttons;
}

/* A pending page tap belongs to the page that accepted its press. */
static void control_page_context(uint16_t *pending, unsigned context, int layer)
{
    if (layer || control_page_owner != context)
        *pending = 0;
    control_page_owner = (uint16_t)context;
}

static uint32_t control_page_releases(uint16_t *pending)
{
    uint32_t released = *pending & ~control_buttons();
    *pending &= (uint16_t)~released;
    return released;
}

/* OCT- / OCT+ where they answer (the dialogs, the menu, action pages): on release, and only a press
 * that began there; both down together (UPDATE MODE, main.c) is no tap. Bit 0 OCT-, bit 1 OCT+ */
static uint32_t oct_taps(uint32_t pressed, unsigned context)
{
    static uint16_t owner;
    static uint8_t down, chord, cancelled;
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP];
    uint32_t now = ((control_buttons() >> dn) & 1u) | ((control_buttons() >> up) & 1u) << 1, tap;
    if (!down)
        cancelled = 0;
    else if (context != owner)
        cancelled = 1;
    if (context && !cancelled) {
        owner = (uint16_t)context;
        down |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    }
    if (now == 3u)
        chord = 1;
    tap = cancelled ? 0u : down & ~now;
    down &= (uint8_t)now;
    if (chord) {
        tap = 0;
        chord = now != 0u;
    }
    return tap;
}

/* HOME / SAVE / normal-screen PLAY: tap on release; configured HOLD fires once. t0 = press time | 1,
 * bit 1 = fired (or swallowed: then the release is no tap either) */
enum { BT_NONE, BT_TAP, BT_HOLD };
static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now, int hold_ok)
{
    uint32_t tap;
    if (control_button_held(label)) {
        if (!*t0)
            *t0 = (now | 1u) & ~2u;
        else if (hold_ok && !(*t0 & 2u) && now - (*t0 & ~3u) > (uint32_t)HOLD_MS[settings_hold % 4u] * 1000u * FM1_TICKS_PER_US) {
            *t0 |= 2u;
            return BT_HOLD;
        }
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

