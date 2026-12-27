/* SPDX-License-Identifier: GPL-3.0-only */
#define UNDERTOW_USB_HOST 1
#define UI_TEST_NO_MAIN 1
static void fm1_wdt_feed(void);
#include "ui_test.c"
#include <assert.h>

int main(void)
{
    ui_power_on();
    sks_t settings_record = {0};
    undertow_host_setting = 1;
    settings_export(&settings_record);
    undertow_host_setting = 0;
    assert(settings_import(&settings_record, sizeof settings_record));
    assert(undertow_host_setting);
    settings_record.room[0] = 0;
    assert(settings_import(&settings_record, sizeof settings_record));
    assert(!undertow_host_setting);

    uh.on = 1;
    assert(mtab_rows(MTAB_MIDI) == 17u && menu_act(MI_USB_HOST));
    assert(str_eq(menu_vname(MI_USB_HOST, menu_get(MI_USB_HOST)), "WAITING"));
    uh.run = 1;
    assert(str_eq(menu_vname(MI_USB_HOST, menu_get(MI_USB_HOST)), "CONNECTED"));

    /* Host note and its sustain pedal share the existing channel routing.
     * A TRS note on the same track must survive a host disconnect. */
    assert(midi_enqueue(0x643C9009u, MIDI_SOURCE_HOST));
    assert(midi_enqueue(0x7F40B00Bu, MIDI_SOURCE_HOST));
    assert(midi_enqueue(0x003C8008u, MIDI_SOURCE_HOST));
    assert(midi_enqueue(0x64409009u, 2));
    events_block(CTL);
    assert((midi_notes[0][60] & MIDI_PEDAL_NOTE) && midi_notes[0][64]);
    assert(midi_enqueue(0x7F7FE00Eu, MIDI_SOURCE_HOST));
    events_block(CTL);
    assert(midi_bend_target[0] > 0);
    undertow_host_lost = 1;
    events_block(CTL);
    assert(!midi_notes[0][60] && midi_notes[0][64] && !midi_ch[0].pedal);

    song.g[G_CLOCK] = MIDI_SOURCE_HOST;
    assert(midi_enqueue(0x0000FA0Fu, 1));
    events_block(CTL);
    assert(!song.playing);
    assert(midi_enqueue(0x0000FA0Fu, MIDI_SOURCE_HOST));
    events_block(CTL);
    assert(song.playing);
    assert(midi_enqueue(0x0000FC0Fu, MIDI_SOURCE_HOST));
    events_block(CTL);
    assert(!song.playing);
    puts("USB host: MIDI menu, source routing, note/pedal release and transport: OK");
    return 0;
}
