/*
 * OFFCUT DS -- by Synth Centric
 * Five pages: CHECK, PADS, CHOP, KEYS, FILES.  The top screen says what is
 * happening, the lower one is for the stylus.  L and R change page, START runs
 * the beat, SELECT stops every sound.
 */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "gfx.h"

enum { T_CHECK, T_PADS, T_CHOP, T_KEYS, T_FILES, NTAB };
static const char *const tab_name[NTAB] = { "CHECK", "PADS", "CHOP", "KEYS", "FILES" };
static int tab, dirty_t, dirty_b;
static char note[64];                           /* one line of news, top screen  */
static uint16_t dsp10;

/* ---- pieces ---------------------------------------------------------------- */
static void btn(int x, int y, int w, int h, const char *s, int on)
{
    gfx_rrect(fb_bot, x, y, w, h, on ? COL_ACCENT : COL_SURF2);
    gfx_text_c(fb_bot, x + w / 2, y + (h - 7) / 2, F_MAIN, COL_TEXT, s);
}
static int in(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }
static void readout(int x, int y, const char *k, const char *v)
{
    gfx_text(fb_top, x, y, F_SMALL, COL_TEXT2, k);
    gfx_text(fb_top, x, y + 7, F_MAIN, COL_TEXT, v);
}
static void head(void)
{
    int x;
    gfx_clear(fb_top, COL_BG);
    x = gfx_text(fb_top, 6, 5, F_MAIN, COL_TEXT, "OFFCUT");
    x = gfx_text(fb_top, x + 4, 5, F_MAIN, COL_TEXT3, "DS");
    gfx_vline(fb_top, x + 3, 4, 9, COL_BORDER);
    gfx_text(fb_top, x + 8, 5, F_MAIN, COL_TEXT2, VERSION);
    gfx_text_r(fb_top, 250, 5, F_MAIN, COL_TEXT, app_dsi ? "DSI MODE" : "DS MODE");
    gfx_hline(fb_top, 6, 16, 244, COL_BORDER);
}
static void foot(void)
{
    char b[24];
    uint32_t left = pool_seconds_free10() / 10, all = pool_len / FS_HZ, used = all > left ? all - left : 0;
    int w = dsp10 * 70 / 1000;
    gfx_rect(fb_top, 0, 166, 256, 26, COL_BG);
    gfx_text(fb_top, 6, 168, F_SMALL, COL_TEXT2, note);
    gfx_text(fb_top, 6, 181, F_SMALL, COL_TEXT2, "DSP");
    gfx_rect(fb_top, 22, 182, 70, 3, COL_SURF2);
    gfx_rect(fb_top, 22, 181, w > 70 ? 70 : w, 5, COL_NOTE);
    snprintf(b, sizeof b, "%u%%", dsp10 / 10);
    gfx_text(fb_top, 97, 180, F_MAIN, COL_TEXT, b);
    gfx_text(fb_top, 132, 181, F_SMALL, COL_TEXT2, "POOL");
    gfx_rect(fb_top, 152, 182, 34, 3, COL_SURF2);
    if (all) gfx_rect(fb_top, 152, 181, (int)(used * 34 / all), 5, COL_NOTE);
    snprintf(b, sizeof b, "%lu/%lu S", (unsigned long)used, (unsigned long)all);
    gfx_text_r(fb_top, 250, 180, F_MAIN, COL_TEXT, b);
}
static void say(const char *s) { snprintf(note, sizeof note, "%s", s); foot(); }

void ui_boot(const char *line)
{
    gfx_clear(fb_top, COL_BG);
    gfx_clear(fb_bot, COL_BG);
    gfx_text_scaled(fb_top, 20, 58, F_MAIN, 6, COL_TEXT, "OFF");
    gfx_vline(fb_top, 123, 50, 70, COL_TEXT3);
    gfx_text_scaled(fb_top, 128, 70, F_MAIN, 6, COL_TEXT, "CUT");
    gfx_hline(fb_top, 20, 130, 216, COL_BORDER);
    gfx_text(fb_top, 20, 138, F_MAIN, COL_TEXT, line);
    gfx_text(fb_top, 20, 151, F_SMALL, COL_TEXT2, "BY SYNTH CENTRIC");
    gfx_text_r(fb_top, 236, 151, F_SMALL, COL_TEXT2, VERSION);
}

static const char *prog_what;
void ui_progress(int pc)
{
    static int last = -1;
    if (pc == last) return;
    if (pc < last || last < 0) {
        gfx_rrect(fb_bot, 40, 74, 176, 44, COL_SURF);
        gfx_rframe(fb_bot, 40, 74, 176, 44, COL_BORDER);
        gfx_text_c(fb_bot, 128, 84, F_MAIN, COL_TEXT, prog_what);
        gfx_rect(fb_bot, 52, 101, 152, 5, COL_SURF3);
    }
    last = pc;
    gfx_rect(fb_bot, 52, 101, (pc > 100 ? 100 : pc) * 152 / 100, 5, COL_ACCENT);
}
static void prog_start(const char *what) { prog_what = what; ui_progress(101); ui_progress(0); }

static void wave(uint16_t *fb, int x, int y, int w, int h, const int16_t *d, uint32_t n, uint16_t col)
{
    int i;
    uint32_t k, stride = n / (uint32_t)w / 48 + 1;
    for (i = 0; i < w; i++) {
        uint32_t a = (uint32_t)((uint64_t)n * (uint32_t)i / (uint32_t)w), b = (uint32_t)((uint64_t)n * (uint32_t)(i + 1) / (uint32_t)w);
        int pk = 0, v;
        for (k = a; k < b; k += stride) { v = d[k]; if (v < 0) v = -v; if (v > pk) pk = v; }
        v = pk * h / 65536;
        if (v < 1) v = 1;
        gfx_rect(fb, x + i, y + h / 2 - v, 1, v * 2, col);
    }
}

/* ---- CHECK ------------------------------------------------------------------ */
static void chk_row(int y, const char *k, const char *v, const char *say2)
{
    gfx_text(fb_top, 6, y + 1, F_SMALL, COL_TEXT2, k);
    gfx_text(fb_top, 84, y, F_MAIN, COL_TEXT, v);
    gfx_text_r(fb_top, 250, y + 1, F_SMALL, COL_TEXT2, say2);
}
static void top_check(void)
{
    char b[40];
    static const char *const nm[NLOAD] = { "12 PADS + BASS + FX", "THE SAME + 8 NOTES", "FLAT OUT, 24 VOICES" };
    int i;
    snprintf(b, sizeof b, "%lu.%lu MB", (unsigned long)(pool_len / 524288), (unsigned long)(pool_len % 524288 * 10 / 524288));
    chk_row(24, "SAMPLE MEMORY", b, "");
    snprintf(b, sizeof b, "%lu S AT FULL QUALITY", (unsigned long)(pool_len / FS_HZ));
    gfx_text_r(fb_top, 250, 25, F_SMALL, COL_TEXT2, b);
    gfx_hline(fb_top, 6, 36, 244, COL_BORDER);
    if (!(chk.done & 1)) chk_row(42, "CARD", app_card ? "NOT TESTED YET" : "NO CARD FOUND", "");
    else if (chk.card_err) chk_row(42, "CARD", chk.card_err, "");
    else {
        snprintf(b, sizeof b, "%lu KB/S", (unsigned long)chk.read_kbs);
        chk_row(42, "CARD READ", b, chk.read_kbs >= 512 ? "FAST ENOUGH FOR LONG LOOPS" : "TOO SLOW TO STREAM");
        snprintf(b, sizeof b, "%lu KB/S", (unsigned long)chk.write_kbs);
        chk_row(54, "CARD WRITE", b, chk.write_kbs >= 256 ? "CAN RECORD A STEREO MIX" : "TOO SLOW TO RECORD A MIX");
        snprintf(b, sizeof b, "%lu MS", (unsigned long)chk.wait_ms);
        chk_row(66, "LONGEST WAIT", b, "");
    }
    gfx_hline(fb_top, 6, 78, 244, COL_BORDER);
    if (!(chk.done & 2)) chk_row(84, "PROCESSOR", "NOT TESTED YET", "");
    else for (i = 0; i < NLOAD; i++) {
        int y = 84 + i * 12;
        gfx_text(fb_top, 6, y + 1, F_SMALL, COL_TEXT2, nm[i]);
        gfx_rect(fb_top, 100, y + 2, 90, 3, COL_SURF2);
        gfx_rect(fb_top, 100, y + 1, chk.load[i] > 1000 ? 90 : chk.load[i] * 90 / 1000, 5, COL_NOTE);
        snprintf(b, sizeof b, "%u.%u%%", chk.load[i] / 10, chk.load[i] % 10);
        gfx_text_r(fb_top, 250, y, F_MAIN, COL_TEXT, b);
    }
    gfx_hline(fb_top, 6, 122, 244, COL_BORDER);
    if (chk.done) {
        snprintf(b, sizeof b, "%lu", (unsigned long)(chk.card_drops + chk.load_drops));
        chk_row(128, "SOUND DROPOUTS", b, chk.card_drops + chk.load_drops ? "THE SOUND BROKE UP" : "NONE HEARD");
    }
    chk_row(140, "HIT TO SOUND", "10 MS", "BY DESIGN: 8 TO 12");
}
static void bot_check(void)
{
    btn(6, 26, 244, 70, "RUN THE CHECK", 1);
    gfx_text_c(fb_bot, 128, 82, F_SMALL, COL_TEXT, "ABOUT 20 SECONDS. YOU WILL HEAR A CHORD.");
    btn(6, 102, 120, 34, "CARD ONLY", 0);
    btn(130, 102, 120, 34, "PROCESSOR ONLY", 0);
    gfx_text(fb_bot, 6, 148, F_SMALL, COL_TEXT2, "L/R: PAGE.   START: BEAT ON OR OFF.   SELECT: STOP ALL SOUND.");
    gfx_text(fb_bot, 6, 160, F_SMALL, COL_TEXT2, "THE RESULTS ARE SAVED ON THE CARD IN OFFCUT/RESULTS.TXT");
    gfx_text(fb_bot, 6, 172, F_SMALL, COL_TEXT2, "L + R + START + SELECT LEAVES OFFCUT");
}
static void run_check(int what)
{
    const char *e;
    eng_kill_all();
    if (what & 1) { prog_start("TESTING THE CARD"); check_card(ui_progress); }
    if (what & 2) { prog_start("TESTING THE PROCESSOR"); check_load(ui_progress); app_reset_pads(); }
    e = check_save();
    snprintf(note, sizeof note, "%s", e ? e : "SAVED IN OFFCUT/RESULTS.TXT");
    dirty_t = dirty_b = 1;
}
static void touch_check(int x, int y)
{
    if (in(x, y, 6, 26, 244, 70)) run_check(3);
    else if (in(x, y, 6, 102, 120, 34)) run_check(1);
    else if (in(x, y, 130, 102, 120, 34)) run_check(2);
}

/* ---- pads ------------------------------------------------------------------- */
static const char *const drum_name[8] = { "KICK", "SNARE", "HAT", "OPEN", "CLAP", "RIM", "TOM", "SHAKER" };
static const char *const key_name[8] = { "UP", "DOWN", "LEFT", "RIGHT", "X", "Y", "A", "B" };
static int8_t pad_slice[NPAD];                  /* -1 = drum or empty            */
static uint8_t pad_lit[NPAD];
static int last_pad;

static void pad_box(int i, int on)
{
    int x = 6 + (i & 3) * 48, y = 22 + (i >> 2) * 42;
    char b[8];
    const play_t *p = &eng_pad[i];
    gfx_rrect(fb_bot, x, y, 45, 39, on ? COL_ACCENT : p->data ? COL_SURF2 : COL_SURF);
    snprintf(b, sizeof b, "%02d", i + 1);
    gfx_text(fb_bot, x + 4, y + 4, F_MAIN, p->data ? COL_TEXT : COL_TEXT3, b);
    if (i < 8) gfx_text_r(fb_bot, x + 41, y + 5, F_SMALL, on ? COL_TEXT : COL_TEXT2, key_name[i]);
    if (!p->data) return;
    wave(fb_bot, x + 4, y + 13, 37, 14, p->data + p->start, p->end - p->start, on ? COL_HOT : COL_NOTE);
    if (pad_slice[i] >= 0) snprintf(b, sizeof b, "S%d", pad_slice[i] + 1);
    else snprintf(b, sizeof b, "%s", i < 8 ? drum_name[i] : "");
    gfx_text(fb_bot, x + 4, y + 31, F_SMALL, on ? COL_TEXT : COL_TEXT2, b);
}
#define ERRN 16
static int err_ms[ERRN], err_n;
static void bot_pads(void)
{
    int i;
    for (i = 0; i < NPAD; i++) pad_box(i, 0);
    btn(200, 22, 50, 60, "BEAT", (int)eng_beat_on);
    btn(200, 86, 50, 39, "DRUMS", 0);
    btn(200, 129, 50, 57, "RESET", 0);
    gfx_text_c(fb_bot, 225, 170, F_SMALL, COL_TEXT2, "TIMING");
}
static void top_timing(void)
{
    char b[24];
    int i, sum = 0, spread = 0, avg, n = err_n > ERRN ? ERRN : err_n;
    gfx_rect(fb_top, 0, 104, 256, 60, COL_BG);
    gfx_text(fb_top, 6, 106, F_SMALL, COL_TEXT2, "YOUR TIMING");
    gfx_text_r(fb_top, 250, 106, F_SMALL, COL_TEXT2, "PLAY 8TH NOTES ON THE BUTTONS WITH THE BEAT ON");
    gfx_rrect(fb_top, 6, 115, 244, 22, COL_SURF);
    gfx_rect(fb_top, 108, 116, 41, 20, COL_SURF2);
    gfx_vline(fb_top, 128, 115, 22, COL_TEXT3);
    for (i = 0; i < n; i++) {
        int e = err_ms[(err_n - 1 - i) & (ERRN - 1)], x = 128 + e;
        sum += e;
        if (x < 8) x = 8;
        if (x > 246) x = 246;
        gfx_rect(fb_top, x, 119, 2, 14, i ? COL_NOTE : COL_ACCENT);
    }
    if (!n) return;
    avg = sum / n;
    for (i = 0; i < n; i++) spread += abs(err_ms[i] - avg);
    i = err_ms[(err_n - 1) & (ERRN - 1)];
    snprintf(b, sizeof b, "%d MS %s", abs(i), i < 0 ? "EARLY" : "LATE");
    readout(6, 143, "LAST HIT", b);
    snprintf(b, sizeof b, "%d MS %s", abs(avg), avg < 0 ? "EARLY" : "LATE");
    readout(90, 143, "AVERAGE", b);
    snprintf(b, sizeof b, "+/- %d MS", spread / n);
    readout(174, 143, "STEADINESS", b);
}
static void top_pad(void)
{
    char b[40];
    const play_t *p = &eng_pad[last_pad];
    gfx_rrect(fb_top, 6, 22, 244, 54, COL_SURF);
    gfx_rect(fb_top, 0, 80, 256, 20, COL_BG);
    if (p->data) wave(fb_top, 8, 24, 240, 50, p->data + p->start, p->end - p->start, COL_HOT);
    if (pad_slice[last_pad] >= 0) snprintf(b, sizeof b, "SLICE %d", pad_slice[last_pad] + 1);
    else snprintf(b, sizeof b, "%s", last_pad < 8 && p->data ? drum_name[last_pad] : "EMPTY");
    gfx_textf(fb_top, 6, 84, F_MAIN, COL_TEXT, "%02d", last_pad + 1);
    gfx_text(fb_top, 26, 84, F_MAIN, COL_TEXT2, b);
    gfx_hline(fb_top, 6, 98, 244, COL_BORDER);
}

/* ---- slices ------------------------------------------------------------------ */
static int nslice = 16, sel = -1, drag, dx, dy;
static uint16_t under[34 * 24];
static int8_t undo_slice[NPAD];
static play_t undo_pad[NPAD];

static uint32_t slice_at(int i) { return (uint32_t)((uint64_t)the_loop.len * (uint32_t)i / (uint32_t)nslice); }
static void slice_play(int i, play_t *p)
{
    uint32_t a = slice_at(i), b = slice_at(i + 1);
    int k;
    memset(p, 0, sizeof *p);
    p->data = pool;
    /* start on a quiet crossing so neighbouring cuts do not click */
    for (k = 0; k < 160 && a + 1 < b; k++, a++) if ((pool[a] < 0) != (pool[a + 1] < 0)) break;
    p->start = a; p->end = b;
    p->step = 65536;
    p->vol_l = p->vol_r = 24000;
    p->dec = p->rel = p->sustain = 65536;
    p->choke = 2;
    eng_prepare(p);
}
static void keep_undo(void) { memcpy(undo_slice, pad_slice, sizeof undo_slice); memcpy(undo_pad, eng_pad, sizeof undo_pad); }
static void put_slice(int pad, int s)
{
    play_t p;
    int old;
    slice_play(s, &p);
    old = enterCriticalSection();
    eng_pad[pad] = p;
    leaveCriticalSection(old);
    pad_slice[pad] = (int8_t)s;
}
static void clear_slices(void)                  /* the loop changed or goes away */
{
    int i, old = enterCriticalSection();
    for (i = 0; i < NPAD; i++) if (pad_slice[i] >= 0) { eng_pad[i].data = 0; pad_slice[i] = -1; }
    leaveCriticalSection(old);
    sel = -1;
}
static void default_pads(void)
{
    int i;
    for (i = 0; i < NPAD; i++) pad_slice[i] = -1;
    app_reset_pads();
    if (the_loop.len > 4000) for (i = 8; i < NPAD; i++) put_slice(i, (i - 8) * nslice / 8);
    keep_undo();
}
static int sx(int i) { return 6 + i * 244 / nslice; }
static void chop_pad(int i)
{
    int x = 6 + (i & 3) * 46, y = 76 + (i >> 2) * 28, full = eng_pad[i].data != 0;
    char b[8];
    gfx_rrect(fb_bot, x, y, 43, 25, full ? COL_SURF2 : COL_SURF);
    if (!full) gfx_rframe(fb_bot, x, y, 43, 25, COL_SURF3);
    snprintf(b, sizeof b, "%02d", i + 1);
    gfx_text(fb_bot, x + 4, y + 3, F_MAIN, full ? COL_TEXT : COL_TEXT3, b);
    if (!full) return;
    if (pad_slice[i] >= 0) snprintf(b, sizeof b, "S%d", pad_slice[i] + 1);
    else snprintf(b, sizeof b, "%s", i < 8 ? drum_name[i] : "");
    gfx_text_r(fb_bot, x + 40, y + 4, F_SMALL, COL_TEXT2, b);
    wave(fb_bot, x + 4, y + 12, 35, 11, eng_pad[i].data + eng_pad[i].start, eng_pad[i].end - eng_pad[i].start, COL_NOTE);
}
static void strip(uint16_t *fb, int y, int h)
{
    int i;
    gfx_rrect(fb, 6, y, 244, h, COL_SURF);
    if (sel >= 0) gfx_rect(fb, sx(sel), y + 1, sx(sel + 1) - sx(sel), h - 2, COL_TINT);
    if (the_loop.len) wave(fb, 8, y + 2, 240, h - 4, pool, the_loop.len, COL_NOTE);
    for (i = 1; i < nslice; i++) gfx_vline(fb, sx(i), y, h, sel >= 0 && (i == sel || i == sel + 1) ? COL_ACCENT : COL_TEXT3);
}
static void bot_chop(void)
{
    char b[8];
    int i;
    strip(fb_bot, 22, 50);
    for (i = 0; i < NPAD; i++) chop_pad(i);
    snprintf(b, sizeof b, "%d", nslice);
    gfx_text(fb_bot, 194, 76, F_SMALL, COL_TEXT2, "SLICES");
    btn(194, 83, 56, 18, b, 0);
    btn(194, 104, 56, 25, "FILL ALL", 0);
    btn(194, 132, 56, 25, "CLEAR", 0);
    btn(194, 160, 56, 25, "UNDO", 0);
}
static void top_chop(void)
{
    char b[24];
    int i;
    strip(fb_top, 22, 62);
    gfx_text(fb_top, 6, 90, F_MAIN, COL_TEXT, the_loop.name);
    snprintf(b, sizeof b, "%lu.%02lu S", (unsigned long)(the_loop.len / FS_HZ), (unsigned long)(the_loop.len % FS_HZ * 100 / FS_HZ));
    gfx_text_r(fb_top, 250, 90, F_MAIN, COL_TEXT2, b);
    if (sel >= 0) {
        uint32_t a = slice_at(sel), l = slice_at(sel + 1) - a;
        snprintf(b, sizeof b, "%d", sel + 1); readout(6, 105, "SLICE", b);
        snprintf(b, sizeof b, "%lu.%03lu", (unsigned long)(a / FS_HZ), (unsigned long)(a % FS_HZ * 1000 / FS_HZ)); readout(66, 105, "START", b);
        snprintf(b, sizeof b, "%lu.%03lu", (unsigned long)(l / FS_HZ), (unsigned long)(l % FS_HZ * 1000 / FS_HZ)); readout(126, 105, "LENGTH", b);
        readout(186, 105, "PLAYS", "ONE SHOT");
    } else gfx_text(fb_top, 6, 108, F_MAIN, COL_TEXT2, "TAP A SLICE, OR DRAG IT ONTO A PAD");
    gfx_hline(fb_top, 6, 124, 244, COL_BORDER);
    gfx_text(fb_top, 6, 130, F_SMALL, COL_TEXT2, "WHERE EACH SLICE WENT");
    for (i = 0; i < nslice; i++) {
        int p, x = sx(i), bw = sx(i + 1) - x - 2, at = -1;
        for (p = 0; p < NPAD; p++) if (pad_slice[p] == i) { at = p; break; }
        gfx_rrect(fb_top, x, 138, bw, 22, i == sel ? COL_ACCENT : at >= 0 ? COL_SURF2 : COL_SURF);
        snprintf(b, sizeof b, "%d", i + 1);
        gfx_text_c(fb_top, x + bw / 2 + 1, 141, F_SMALL, at >= 0 ? COL_TEXT : COL_TEXT3, b);
        if (at >= 0) { snprintf(b, sizeof b, "%02d", at + 1); gfx_text_c(fb_top, x + bw / 2 + 1, 151, F_SMALL, COL_TEXT, b); }
    }
}
/* the slice under the stylus while it is dragged */
static void ghost(int on)
{
    static int gx, gy, shown;
    int i, j;
    if (shown) {
        for (j = 0; j < 24; j++) for (i = 0; i < 34; i++) fb_bot[(gy + j) * 256 + gx + i] = under[j * 34 + i];
        shown = 0;
    }
    if (!on) return;
    gx = dx - 17; gy = dy - 20;
    if (gx < 0) gx = 0;
    if (gx > 222) gx = 222;
    if (gy < 18) gy = 18;
    if (gy > 168) gy = 168;
    for (j = 0; j < 24; j++) for (i = 0; i < 34; i++) under[j * 34 + i] = fb_bot[(gy + j) * 256 + gx + i];
    gfx_rrect(fb_bot, gx, gy, 34, 24, COL_ACCENT);
    wave(fb_bot, gx + 3, gy + 3, 28, 18, pool + slice_at(sel), slice_at(sel + 1) - slice_at(sel), COL_HOT);
    shown = 1;
}
static int chop_pad_at(int x, int y)
{
    if (!in(x, y, 6, 76, 184, 112)) return -1;
    return (x - 6) / 46 + (y - 76) / 28 * 4;
}
static void hear(int s)
{
    play_t p;
    slice_play(s, &p);
    eng_note_on(200, &p);
}
static void touch_chop(int phase, int x, int y)          /* 0 down, 1 move, 2 up */
{
    int p, i;
    if (phase == 0) {
        dx = x; dy = y;
        if (in(x, y, 6, 20, 244, 54) && the_loop.len > 4000) {
            for (i = 0; i < nslice && x >= sx(i + 1); i++) {}
            sel = i < nslice ? i : nslice - 1;
            drag = 1;
            hear(sel);
            strip(fb_bot, 22, 50);
            dirty_t = 1;
        } else if ((p = chop_pad_at(x, y)) >= 0) {
            if (sel >= 0) { keep_undo(); put_slice(p, sel); sel = -1; strip(fb_bot, 22, 50); chop_pad(p); dirty_t = 1; }
            eng_pad_on(p);
        } else if (in(x, y, 194, 83, 56, 18)) {
            nslice = nslice == 16 ? 8 : nslice == 8 ? 32 : 16;
            clear_slices(); keep_undo(); dirty_t = dirty_b = 1;
        } else if (in(x, y, 194, 104, 56, 25) && the_loop.len > 4000) {
            int s = 0;
            keep_undo();
            if (sel >= 0) sel = -1;
            for (p = 0; p < NPAD; p++) {               /* the rest, in order, on empty pads */
                if (eng_pad[p].data) continue;
                for (; s < nslice; s++) {
                    for (i = 0; i < NPAD && pad_slice[i] != s; i++) {}
                    if (i == NPAD) break;
                }
                if (s >= nslice) break;
                put_slice(p, s++);
            }
            dirty_t = dirty_b = 1;
        } else if (in(x, y, 194, 132, 56, 25)) {
            int old;
            keep_undo();
            old = enterCriticalSection();
            for (i = 0; i < NPAD; i++) { eng_pad[i].data = 0; pad_slice[i] = -1; }
            leaveCriticalSection(old);
            say("PADS EMPTY. DRUMS ON THE PADS PAGE BRINGS THE KIT BACK.");
            sel = -1; dirty_t = dirty_b = 1;
        } else if (in(x, y, 194, 160, 56, 25)) {
            int old = enterCriticalSection();
            memcpy(eng_pad, undo_pad, sizeof undo_pad);
            leaveCriticalSection(old);
            memcpy(pad_slice, undo_slice, sizeof undo_slice);
            dirty_t = dirty_b = 1;
        }
    } else if (phase == 1 && drag) {
        if (y > 72 && (x != dx || y != dy || drag == 1)) { dx = x; dy = y; drag = 2; ghost(1); }
        else if (y <= 72 && drag == 2) { ghost(0); drag = 1; }
    } else if (phase == 2 && drag) {
        ghost(0);
        if (drag == 2 && (p = chop_pad_at(dx, dy)) >= 0) {
            keep_undo(); put_slice(p, sel); sel = -1;
            strip(fb_bot, 22, 50); chop_pad(p); eng_pad_on(p);
            dirty_t = 1;
        }
        drag = 0;
    }
}

/* ---- keys -------------------------------------------------------------------- */
static int octave = 4, chord, keydown = -1;
static const char *const chord_name[5] = { "SINGLE", "MAJOR", "MINOR", "MINOR 7", "MAJOR 7" };
static const int8_t chord_iv[5][4] = { { 0, -1, -1, -1 }, { 0, 4, 7, -1 }, { 0, 3, 7, -1 }, { 0, 3, 7, 10 }, { 0, 4, 7, 11 } };
static const uint8_t white[7] = { 0, 2, 4, 5, 7, 9, 11 };
#define KW 17
static int key_at(int x, int y)
{
    int w, k;
    if (!in(x, y, 8, 22, 14 * KW, 118)) return -1;
    if (y < 92) {                                        /* black keys             */
        for (w = 0; w < 14; w++) {
            if (w % 7 == 2 || w % 7 == 6) continue;
            if (in(x, y, 8 + w * KW + 12, 22, 11, 70)) return (octave + 1) * 12 + w / 7 * 12 + white[w % 7] + 1;
        }
    }
    k = (x - 8) / KW;
    return (octave + 1) * 12 + k / 7 * 12 + white[k % 7];
}
static int key_on(int k)
{
    int i;
    for (i = 0; keydown >= 0 && i < 4; i++) if (chord_iv[chord][i] >= 0 && keydown + chord_iv[chord][i] == k) return 1;
    return 0;
}
static void draw_keys(void)
{
    int w, base = (octave + 1) * 12;
    char b[4];
    for (w = 0; w < 14; w++) {
        int k = base + w / 7 * 12 + white[w % 7];
        gfx_rrect(fb_bot, 8 + w * KW, 22, KW - 1, 118, key_on(k) ? COL_ACCENT : COL_SURF2);
        if (w % 7 == 0) { snprintf(b, sizeof b, "C%d", octave + w / 7); gfx_text(fb_bot, 12 + w * KW, 130, F_SMALL, COL_TEXT2, b); }
    }
    for (w = 0; w < 14; w++) {
        int k = base + w / 7 * 12 + white[w % 7] + 1;
        if (w % 7 == 2 || w % 7 == 6) continue;
        gfx_rect(fb_bot, 8 + w * KW + 12, 22, 11, 70, key_on(k) ? COL_ACCENT : COL_HOT);
    }
}
static void bot_keys(void)
{
    draw_keys();
    btn(6, 146, 40, 40, "OCT -", 0);
    btn(50, 146, 40, 40, "OCT +", 0);
    btn(94, 146, 76, 40, chord_name[chord], 0);
    btn(174, 146, 76, 40, "SOUNDS", 0);
}
static void top_keys(void)
{
    char b[24];
    int i, r;
    gfx_text(fb_top, 6, 22, F_SMALL, COL_TEXT2, "INSTRUMENT");
    gfx_text_scaled(fb_top, 6, 31, F_MAIN, gfx_text_w(F_MAIN, the_instr.name) > 118 ? 1 : 2, COL_TEXT, the_instr.nz ? the_instr.name : "NONE LOADED");
    gfx_text(fb_top, 6, 56, F_SMALL, COL_TEXT2, "NOTES EACH SAMPLE COVERS, C2 TO C6");
    gfx_rrect(fb_top, 6, 64, 244, 46, COL_SURF);
    for (i = 0; i < the_instr.nz; i++) {
        const zone_t *z = &the_instr.z[i];
        int x = 8 + (z->klo - 36) * 240 / 49, x2 = 8 + (z->khi + 1 - 36) * 240 / 49;
        gfx_rect(fb_top, x, 66, x2 - x - 1, 42, COL_SURF2);
        if (x2 - x > 6) wave(fb_top, x + 2, 68, x2 - x - 5, 38, z->play.data, z->play.end, COL_NOTE);
    }
    snprintf(b, sizeof b, "%d", the_instr.nz); readout(6, 118, "SAMPLES", b);
    r = (int)((uint64_t)the_instr.samples * 10 / FS_HZ);
    snprintf(b, sizeof b, "%d.%d S", r / 10, r % 10); readout(66, 118, "USES", b);
    readout(126, 118, "CHORD", chord_name[chord]);
    snprintf(b, sizeof b, "%d", octave); readout(196, 118, "OCTAVE", b);
    gfx_hline(fb_top, 6, 137, 244, COL_BORDER);
    gfx_text(fb_top, 6, 144, F_SMALL, COL_TEXT2, the_instr.nz ? "EIGHT NOTES AT ONCE. SLIDE THE STYLUS TO RUN UP AND DOWN." :
             "PUT A SOUNDFONT (.SF2) IN THE OFFCUT FOLDER, THEN OPEN FILES.");
}
static void key_play(int k)
{
    int i;
    play_t p[4];
    if (k == keydown) return;
    if (keydown >= 0) eng_note_off((uint8_t)keydown);
    keydown = k;
    if (k >= 0)
        for (i = 0; i < 4; i++) {
            int m, n, note_n = k + chord_iv[chord][i];
            if (chord_iv[chord][i] < 0) break;
            n = instr_note(note_n, 100, p, chord ? 2 : 4);
            for (m = 0; m < n; m++) eng_note_on((uint8_t)k, &p[m]);
        }
    draw_keys();
}
static void set_octave(int o)
{
    if (o < 2 || o > 5) return;
    key_play(-1);
    octave = o; dirty_b = dirty_t = 1;
}
static void touch_keys(int phase, int x, int y)
{
    if (phase == 2) { key_play(-1); return; }
    if (y < 140 && y > 18) { int k = key_at(x, y); if (k >= 0) key_play(k); return; }
    if (phase) return;
    if (in(x, y, 6, 146, 40, 40)) set_octave(octave - 1);
    else if (in(x, y, 50, 146, 40, 40)) set_octave(octave + 1);
    else if (in(x, y, 94, 146, 76, 40)) { chord = (chord + 1) % 5; dirty_b = dirty_t = 1; }
    else if (in(x, y, 174, 146, 76, 40)) { tab = T_FILES; dirty_b = dirty_t = 1; }
}

/* ---- files ---------------------------------------------------------------- */
#define MAXF 200
#define ROWS 7
typedef struct { char name[60]; uint8_t kind; uint32_t size; } ent_t;    /* 0 folder 1 wav 2 sf2 */
static ent_t ent[MAXF];
static int nent, scroll, cur, in_bank;
static char cwd[256] = DIR_HOME, bank_name[60];
static int32_t cost_of = -2;

static int ends(const char *s, const char *e)
{
    size_t a = strlen(s), b = strlen(e);
    return a > b && !strcasecmp(s + a - b, e);
}
static int by_name(const void *a, const void *b)
{
    const ent_t *x = a, *y = b;
    if (!x->kind != !y->kind) return x->kind ? 1 : -1;
    return strcasecmp(x->name, y->name);
}
static void list_dir(void)
{
    DIR *d;
    struct dirent *e;
    nent = scroll = cur = 0;
    if (!app_card) return;
    d = opendir(cwd);
    if (!d) { strcpy(cwd, "/"); d = opendir(cwd); }
    if (!d) return;
    while (nent < MAXF && (e = readdir(d))) {
        ent_t *q = &ent[nent];
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof q->name) continue;
        if (e->d_type == DT_DIR) q->kind = 0;
        else if (ends(e->d_name, ".wav")) q->kind = 1;
        else if (ends(e->d_name, ".sf2")) q->kind = 2;
        else continue;
        strcpy(q->name, e->d_name);
        nent++;
    }
    closedir(d);
    qsort(ent, (size_t)nent, sizeof ent[0], by_name);
}
static int count(void) { return in_bank ? sf_bank.n : nent; }
static void clip(char *d, const char *s, int w)           /* fits text to w pixels */
{
    int n = 0;
    d[0] = 0;
    while (*s && n < 58) { d[n++] = *s++; d[n] = 0; if (gfx_text_w(F_MAIN, d) > w) { d[n - 1] = 0; break; } }
}
static void bot_files(void)
{
    static const char *const kind[3] = { "FOLDER", "WAV", "SOUNDFONT" };
    int i, n = count();
    char b[60];
    clip(b, in_bank ? bank_name : cwd, 180);
    gfx_text(fb_bot, 6, 21, F_MAIN, COL_TEXT2, b);
    snprintf(b, sizeof b, "%d", n);
    gfx_text_r(fb_bot, 250, 21, F_MAIN, COL_TEXT2, b);
    for (i = 0; i < ROWS && scroll + i < n; i++) {
        int k = scroll + i, y = 31 + i * 17;
        if (k == cur) { gfx_rrect(fb_bot, 6, y, 244, 16, COL_TINT); gfx_rframe(fb_bot, 6, y, 244, 16, COL_ACCENT); }
        clip(b, in_bank ? sf_bank.p[k].name : ent[k].name, 180);
        gfx_text(fb_bot, 11, y + 5, F_MAIN, COL_TEXT, b);
        if (in_bank) {
            snprintf(b, sizeof b, "%u", sf_bank.p[k].prog + 1);
            gfx_text_r(fb_bot, 245, y + 5, F_MAIN, COL_TEXT2, b);
        } else gfx_text_r(fb_bot, 245, y + 6, F_SMALL, COL_TEXT2, kind[ent[k].kind]);
    }
    if (!n) {
        gfx_text(fb_bot, 12, 50, F_MAIN, COL_TEXT, app_card ? "NOTHING HERE YET" : "NO CARD FOUND");
        gfx_text(fb_bot, 12, 66, F_SMALL, COL_TEXT2, app_card ? "COPY .WAV AND .SF2 FILES INTO THE OFFCUT FOLDER ON YOUR CARD." : "OFFCUT CAN PLAY ITS OWN SOUNDS WITHOUT ONE.");
    }
    btn(6, 156, 58, 30, "BACK", 0);
    btn(68, 156, 38, 30, "UP", 0);
    btn(110, 156, 38, 30, "DOWN", 0);
    btn(152, 156, 98, 30, n && (in_bank || ent[cur].kind) ? (in_bank ? "LOAD" : ent[cur].kind == 2 ? "OPEN" : "LOAD") : "OPEN", n != 0);
}
static void top_files(void)
{
    char b[60];
    int n = count();
    if (in_bank) {
        gfx_text(fb_top, 6, 22, F_SMALL, COL_TEXT2, "SOUND");
        gfx_text_scaled(fb_top, 6, 31, F_MAIN, gfx_text_w(F_MAIN, sf_bank.p[cur].name) > 118 ? 1 : 2, COL_TEXT, sf_bank.p[cur].name);
        if (cost_of == -2) cost_of = sf2_cost(cur);
        if (cost_of < 0) readout(6, 60, "MEMORY", "NOTHING FROM C2 TO C6");
        else {
            int r = (int)((int64_t)cost_of * 10 / FS_HZ), f = (int)(pool_seconds_free10() + (uint64_t)the_instr.samples * 10 / FS_HZ);
            snprintf(b, sizeof b, "%d.%d S", r / 10, r % 10); readout(6, 60, "USES", b);
            snprintf(b, sizeof b, "%d.%d S", f / 10, f % 10); readout(90, 60, "ROOM FOR IT", b);
            readout(174, 60, "FITS", r < f ? "YES" : "NO");
        }
        gfx_text(fb_top, 6, 88, F_SMALL, COL_TEXT2, "ONE LOUDNESS LAYER, IN MONO, FROM C2 TO C6.");
        gfx_text(fb_top, 6, 98, F_SMALL, COL_TEXT2, "IT REPLACES THE INSTRUMENT YOU HAVE LOADED.");
        return;
    }
    gfx_text(fb_top, 6, 22, F_SMALL, COL_TEXT2, "LOADED LOOP");
    gfx_text(fb_top, 6, 30, F_MAIN, COL_TEXT, the_loop.name);
    snprintf(b, sizeof b, "%lu.%lu S", (unsigned long)(the_loop.len / FS_HZ), (unsigned long)(the_loop.len % FS_HZ * 10 / FS_HZ));
    gfx_text_r(fb_top, 250, 30, F_MAIN, COL_TEXT2, b);
    gfx_rrect(fb_top, 6, 42, 244, 44, COL_SURF);
    if (the_loop.len) wave(fb_top, 8, 44, 240, 40, pool, the_loop.len, COL_NOTE);
    gfx_text(fb_top, 6, 94, F_SMALL, COL_TEXT2, "LOADED INSTRUMENT");
    gfx_text(fb_top, 6, 102, F_MAIN, COL_TEXT, the_instr.nz ? the_instr.name : "NONE");
    gfx_hline(fb_top, 6, 116, 244, COL_BORDER);
    gfx_text(fb_top, 6, 122, F_SMALL, COL_TEXT2, "SELECTED");
    if (n) { clip(b, ent[cur].name, 240); gfx_text(fb_top, 6, 130, F_MAIN, COL_TEXT, b); }
    gfx_text(fb_top, 6, 146, F_SMALL, COL_TEXT2, "A WAV IS THE LOOP YOU CHOP. AN SF2 HOLDS SOUNDS FOR KEYS.");
}
static void files_back(void)
{
    char *s;
    if (in_bank) { in_bank = 0; sf2_close(); list_dir(); }
    else if (strcmp(cwd, "/")) {
        s = strrchr(cwd, '/');
        if (s == cwd) cwd[1] = 0; else *s = 0;
        list_dir();
    }
    dirty_b = dirty_t = 1;
}
static void files_move(int d)
{
    int n = count();
    if (!n) return;
    cur += d;
    if (cur < 0) cur = 0;
    if (cur >= n) cur = n - 1;
    if (cur < scroll) scroll = cur;
    if (cur >= scroll + ROWS) scroll = cur - ROWS + 1;
    cost_of = -2;
    dirty_b = dirty_t = 1;
}
static void files_go(void)
{
    char path[330];
    const char *e;
    ent_t *f = &ent[cur];
    if (!count()) return;
    if (in_bank) {
        prog_start("LOADING THE INSTRUMENT");
        eng_kill_all();
        keydown = -1;
        e = sf2_load(cur, ui_progress);
        say(e ? e : "INSTRUMENT LOADED. PLAY IT ON KEYS.");
        cost_of = -2;
        if (!e) { octave = 4; tab = T_KEYS; }
        dirty_b = dirty_t = 1;
        return;
    }
    if (f->kind == 0) {
        if (strlen(cwd) + strlen(f->name) + 2 < sizeof cwd) {
            if (strcmp(cwd, "/")) strcat(cwd, "/");
            strcat(cwd, f->name);
            list_dir();
        }
        dirty_b = dirty_t = 1;
        return;
    }
    snprintf(path, sizeof path, "%s%s%s", strcmp(cwd, "/") ? cwd : "", "/", f->name);
    if (f->kind == 1) {
        prog_start("LOADING THE LOOP");
        eng_kill_all();
        clear_slices();
        e = wav_load(path, f->name, ui_progress);
        default_pads();
        say(e ? e : the_loop.cut ? "LOADED THE FIRST PART: IT IS LONGER THAN THE POOL." : "LOOP LOADED. CUT IT ON CHOP.");
        if (!e) tab = T_CHOP;
    } else {
        prog_start("READING THE SOUNDFONT");
        e = sf2_open(path);
        if (e) say(e);
        else { strcpy(bank_name, f->name); in_bank = 1; cur = scroll = 0; cost_of = -2; say("CHOOSE A SOUND, THEN LOAD."); }
    }
    dirty_b = dirty_t = 1;
}
static void touch_files(int x, int y)
{
    int k;
    if (in(x, y, 6, 31, 244, ROWS * 17)) {
        k = scroll + (y - 31) / 17;
        if (k >= count()) return;
        if (k == cur && !in_bank && ent[k].kind == 0) files_go();
        else files_move(k - cur);
    } else if (in(x, y, 6, 156, 58, 30)) files_back();
    else if (in(x, y, 68, 156, 38, 30)) files_move(-ROWS);
    else if (in(x, y, 110, 156, 38, 30)) files_move(ROWS);
    else if (in(x, y, 152, 156, 98, 30)) files_go();
}

/* ---- frame ------------------------------------------------------------------ */
static void draw_bot(void)
{
    int i;
    gfx_clear(fb_bot, COL_BG);
    for (i = 0; i < NTAB; i++) {
        int x = 6 + i * 49, w = gfx_text_w(F_MAIN, tab_name[i]);
        gfx_text_c(fb_bot, x + 24, 5, F_MAIN, i == tab ? COL_TEXT : COL_TEXT3, tab_name[i]);
        if (i == tab) gfx_rect(fb_bot, x + 24 - w / 2 - 1, 14, w + 2, 2, COL_ACCENT);
    }
    gfx_hline(fb_bot, 6, 16, 244, COL_BORDER);
    switch (tab) {
    case T_CHECK: bot_check(); break;
    case T_PADS: bot_pads(); break;
    case T_CHOP: bot_chop(); break;
    case T_KEYS: bot_keys(); break;
    default: bot_files(); break;
    }
}
static void draw_top(void)
{
    head();
    switch (tab) {
    case T_CHECK: top_check(); break;
    case T_PADS: top_pad(); top_timing(); break;
    case T_CHOP: top_chop(); break;
    case T_KEYS: top_keys(); break;
    default: top_files(); break;
    }
    foot();
}
static void go_tab(int t)
{
    if (t < 0 || t >= NTAB || t == tab) return;
    key_play(-1);
    ghost(0);
    drag = 0;
    tab = t;
    note[0] = 0;
    dirty_b = dirty_t = 1;
}

void ui_init(void)
{
    strcpy(cwd, DIR_HOME);
    list_dir();
    default_pads();
    tab = T_CHECK;
    snprintf(note, sizeof note, "%s", "TAP RUN THE CHECK, OR LOOK AROUND FIRST.");
    dirty_t = dirty_b = 1;
}

void ui_frame(uint32_t down, uint32_t held, const touchPosition *t)
{
    static uint32_t frames, hits, beat_was;
    static int rep, touching, lx, ly;
    int i;

    if (down & KEY_START) { eng_beat(!eng_beat_on); }
    if (down & KEY_SELECT) { eng_kill_all(); keydown = -1; if (tab == T_KEYS) draw_keys(); }
    if (down & KEY_L) go_tab(tab ? tab - 1 : NTAB - 1);
    if (down & KEY_R) go_tab(tab < NTAB - 1 ? tab + 1 : 0);
    if (tab == T_KEYS) {
        if (down & KEY_LEFT) set_octave(octave - 1);
        if (down & KEY_RIGHT) set_octave(octave + 1);
    }
    if (tab == T_FILES) {
        uint32_t go = down;
        rep = held & (KEY_UP | KEY_DOWN) ? rep + 1 : 0;
        if (rep > 20 && rep % 5 == 0) go |= held & (KEY_UP | KEY_DOWN);
        if (go & KEY_UP) files_move(-1);
        if (go & KEY_DOWN) files_move(1);
        if (go & KEY_LEFT) files_move(-ROWS);
        if (go & KEY_RIGHT) files_move(ROWS);
        if (down & KEY_A) files_go();
        else if (down & KEY_B) files_back();
    }

    if (down & KEY_TOUCH) {
        lx = t->px; ly = t->py; touching = 1;
        if (ly < 18) { go_tab((lx - 6) / 49 < NTAB ? (lx < 6 ? 0 : (lx - 6) / 49) : NTAB - 1); touching = 0; }
        else switch (tab) {
        case T_CHECK: touch_check(lx, ly); break;
        case T_PADS:
            if (in(lx, ly, 6, 22, 192, 168)) eng_pad_on((lx - 6) / 48 + (ly - 22) / 42 * 4);
            else if (in(lx, ly, 200, 22, 50, 60)) eng_beat(!eng_beat_on);
            else if (in(lx, ly, 200, 86, 50, 39)) { default_pads(); dirty_b = dirty_t = 1; }
            else if (in(lx, ly, 200, 129, 50, 57)) { err_n = 0; dirty_t = 1; }
            break;
        case T_CHOP: touch_chop(0, lx, ly); break;
        case T_KEYS: touch_keys(0, lx, ly); break;
        default: touch_files(lx, ly); break;
        }
    } else if ((held & KEY_TOUCH) && touching) {
        lx = t->px; ly = t->py;
        if (tab == T_CHOP) touch_chop(1, lx, ly);
        else if (tab == T_KEYS) touch_keys(1, lx, ly);
    } else if (touching) {
        touching = 0;
        if (tab == T_CHOP) touch_chop(2, lx, ly);
        else if (tab == T_KEYS) touch_keys(2, lx, ly);
    }

    eng_keys_live = tab == T_PADS || tab == T_CHOP;
    if (dirty_b) { dirty_b = 0; draw_bot(); }
    if (dirty_t) { dirty_t = 0; draw_top(); }

    for (i = 0; i < NPAD; i++) {
        if (eng_pad_hit[i]) {
            eng_pad_hit[i] = 0;
            if (tab == T_PADS) {
                if (!pad_lit[i]) pad_box(i, 1);
                if (!eng_beat_on || eng_hit_count != hits) if (i != last_pad) { last_pad = i; top_pad(); }
            }
            pad_lit[i] = 6;
        } else if (pad_lit[i] && !--pad_lit[i] && tab == T_PADS) pad_box(i, 0);
    }
    if (eng_hit_count != hits) {
        hits = eng_hit_count;
        if (eng_beat_on && tab == T_PADS) { err_ms[err_n++ & (ERRN - 1)] = (int)(eng_hit_err * 1000 / (int)FS_HZ); top_timing(); }
    }
    if (eng_beat_on != beat_was) { beat_was = eng_beat_on; if (tab == T_PADS) btn(200, 22, 50, 60, "BEAT", (int)beat_was); }
    if (++frames % 30 == 0) {
        int old = enterCriticalSection();
        uint32_t s = eng_cost_sum, n = eng_cost_blocks;
        eng_cost_sum = eng_cost_blocks = eng_cost_max = 0;
        leaveCriticalSection(old);
        if (n) dsp10 = (uint16_t)((uint64_t)s * 1000 / n / (AUDIO_BLOCK * 1024));
        foot();
    }
}
