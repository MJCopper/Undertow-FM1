/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define __attribute__(x)
#define NENGINES 9u
#define UP_SLOTS 32u
#define ENGI_DIGITAL 1u                          /* (core.h: DIGITAL, retired: its row MIDI LEARN's; SAMPLE, DRUM, the retired PERC set) */
#define ENGI_SAMPLE 4u
#define ENGI_DRUM 10u
#define SMP_SET_PERC 4u
static uint8_t fx_lowcut;
static void fm1_led_key(unsigned k, int on) { (void)k; (void)on; }
static int fm1_enc_take(unsigned k) { (void)k; return 0; }
static void fm1_irq_off(void) {}                     /* ((2.5) panel.c panel_enc: REMOTE's turns taken with IRQs off) */
static void fm1_irq_on(void) {}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }   /* (MENU > SCREEN OFF: lcd.c) */
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
static void settings_save(void) {}
static void theme_apply(void) { palette_set(settings.palette); }   /* (ui.c's: THEME CUSTOM is editor_test's) */
#if __has_include("../firmware/src/favorites.c")
#include "../firmware/src/favorites.c"
#endif
#include "../firmware/src/settings_persist.c"
int main(void)
{
    sks_t saved = {0}, copy = {0};
    settings_init(); panel = PANEL_DEFAULT;
    assert(!practice_key_guide_off);
    practice_key_guide_off = 1;
    favorites.factory[8][0] = 1;
    favorites.user = 1u << 31; favorites.filter = 1;
    settings.palette = UI_NEON_INDEX; settings.lowcut = 2;
    settings_hold = 1; settings_leds = 1;
    settings_export(&saved);
    memset(&favorites, 0, sizeof favorites);
    memset(&settings, 0, sizeof settings);
    assert(settings_import(&saved, sizeof saved));
    assert(practice_key_guide_off == 1);
    settings_export(&copy);
    assert(!memcmp(&saved, &copy, sizeof saved));
    sks_t invalid = saved; invalid.panel.btn[1] = invalid.panel.btn[0];
    panel_t before = panel;
    assert(settings_import(&invalid, sizeof invalid));
    assert(!memcmp(&before, &panel, sizeof panel));
    assert(settings.palette == UI_UNDERTOW_INDEX && settings.lowcut == 2 && favorites.user == (1u << 31));
    for (uint32_t i = 0; i < NPALETTES; i++) assert(palette_from_stored(palette_to_stored(i)) == i);
    assert(!settings_import(&saved, sizeof saved - 1));
    saved.magic ^= 1; assert(!settings_import(&saved, sizeof saved));
    puts("settings: current format round trip, palettes and incompatible records passed");
    return 0;
}
