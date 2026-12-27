/*
 * OFFCUT DS -- by Synth Centric
 * The console check: card speed, processor load, and the results file.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "app.h"

check_t chk;
#define CHUNK   (32 * 1024)
#define TMP     DIR_HOME "/speedtst.tmp"

static uint32_t kbs(uint32_t bytes, uint32_t clocks)
{
    return clocks ? (uint32_t)((uint64_t)bytes * BUS_HZ / clocks / 1024) : 0;
}

/* Writes a file of its own, reads it back in order and in random places, and
 * deletes it.  Stops early on a slow card so it never takes much over 10 s. */
void check_card(progress_fn pr)
{
    static const uint32_t FULL = 4u * 1024 * 1024;
    uint8_t *b = memalign(32, CHUNK);
    uint32_t i, t0, t, size = 0, drops = SH->dropouts, seed = 86;
    FILE *f;
    chk.read_kbs = chk.write_kbs = chk.wait_ms = 0;
    chk.card_err = 0;
    chk.done |= 1;
    if (!app_card) { chk.card_err = "NO CARD"; free(b); return; }
    if (!b) { chk.card_err = "NO MEMORY"; return; }
    for (i = 0; i < CHUNK; i++) b[i] = (uint8_t)(i * 7 + (i >> 8));
    mkdir(DIR_HOME, 0777);
    f = fopen(TMP, "wb");
    if (!f) { chk.card_err = "CANNOT WRITE"; free(b); return; }
    setvbuf(f, NULL, _IONBF, 0);
    t0 = clk();
    while (size < FULL) {
        if (fwrite(b, 1, CHUNK, f) != CHUNK) { chk.card_err = "CARD FULL OR LOCKED"; break; }
        size += CHUNK;
        if (pr) pr((int)(size * 40 / FULL));
        if (clk() - t0 > 5 * BUS_HZ) break;
    }
    if (fclose(f)) chk.card_err = "WRITE FAILED";
    chk.write_kbs = kbs(size, clk() - t0);
    f = chk.card_err ? NULL : fopen(TMP, "rb");
    if (f) {
        uint32_t n = 0, wrong = 0;
        setvbuf(f, NULL, _IONBF, 0);
        t0 = clk(); t = 0;
        while (n < size) {
            uint32_t a = clk();
            if (fread(b, 1, CHUNK, f) != CHUNK) { chk.card_err = "READ FAILED"; break; }
            t += clk() - a;
            for (i = 0; i < CHUNK; i += 509) if (b[i] != (uint8_t)(i * 7 + (i >> 8))) wrong++;
            n += CHUNK;
            if (pr) pr((int)(40 + (uint64_t)n * 40 / size));
        }
        chk.read_kbs = kbs(n, t);
        if (wrong) chk.card_err = "READ BACK WRONG DATA";
        for (i = 0; i < 64 && !chk.card_err; i++) {
            uint32_t a;
            seed = seed * 1664525u + 1013904223u;
            a = clk();
            fseek(f, (long)(((seed >> 8) % (size / 4096)) * 4096), SEEK_SET);
            if (fread(b, 1, 4096, f) != 4096) { chk.card_err = "READ FAILED"; break; }
            a = (clk() - a) / (BUS_HZ / 1000);
            if (a > chk.wait_ms) chk.wait_ms = a;
            if (pr) pr((int)(80 + i * 20 / 64));
        }
        fclose(f);
    }
    remove(TMP);
    free(b);
    chk.card_drops = SH->dropouts - drops;
}

static void measure(uint16_t *avg, uint16_t *peak)
{
    int i, old;
    uint32_t s, n, m;
    for (i = 0; i < 12; i++) swiWaitForVBlank();           /* let it settle      */
    old = enterCriticalSection();
    eng_cost_sum = eng_cost_max = eng_cost_blocks = 0;
    leaveCriticalSection(old);
    for (i = 0; i < 50; i++) swiWaitForVBlank();
    old = enterCriticalSection();
    s = eng_cost_sum; n = eng_cost_blocks; m = eng_cost_max;
    leaveCriticalSection(old);
    if (!n) n = 1;
    *avg = (uint16_t)((uint64_t)s * 1000 / n / (AUDIO_BLOCK * 1024));
    if (peak) *peak = (uint16_t)((uint64_t)m * 1000 / (AUDIO_BLOCK * 1024));
}

void check_load(progress_fn pr)
{
    static const uint8_t set[NLOAD][5] = {      /* pads, filtered, notes, bass, fx */
        { 12, 6, 0, 1, 1 }, { 12, 6, 8, 1, 1 }, { 16, 16, 8, 1, 1 } };
    static uint32_t none[32];
    uint8_t line[32];
    int i, k, passes = app_dsi ? 2 : 1;
    uint32_t drops = SH->dropouts;
    for (i = 0; i < 32; i++) line[i] = i & 1 ? BASS_REST : (uint8_t)(29 + (i & 8 ? 3 : 0));
    eng_beat_pads(none);
    eng_bass(line);
    for (k = 0; k < passes; k++) {
        if (app_dsi) setCpuClock(k == 0);
        for (i = 0; i < NLOAD; i++) {
            eng_fx(set[i][4], set[i][4]);
            eng_stress(set[i][0], set[i][1], set[i][2], pool, the_loop.len);
            eng_beat(1);
            if (k == 0) measure(&chk.load[i], &chk.peak[i]);
            else measure(&chk.slow[i], 0);
            if (pr) pr((k * NLOAD + i + 1) * 100 / (NLOAD * passes));
        }
        if (k == 0) chk.load_drops = SH->dropouts - drops;
    }
    if (app_dsi) setCpuClock(true);
    eng_kill_all();
    eng_fx(1, 0);
    chk.done |= 2;
}

const char *check_save(void)
{
    static const char *const what[NLOAD] = { "12 pads, bass, effects", "the same plus 8 instrument notes", "flat out: 24 filtered voices, bass, effects" };
    FILE *f;
    int i;
    if (!app_card) return "NO CARD";
    mkdir(DIR_HOME, 0777);
    f = fopen(DIR_HOME "/results.txt", "w");
    if (!f) return "CANNOT WRITE";
    fprintf(f, "OFFCUT DS %s\nmode            %s\nsample memory   %lu KB, %lu s\n", VERSION, app_dsi ? "DSi" : "DS",
            (unsigned long)(pool_len / 512), (unsigned long)(pool_len / FS_HZ));
    if (chk.done & 1)
        fprintf(f, "card            %s\ncard read       %lu KB/s\ncard write      %lu KB/s\nslowest 4K read %lu ms\ndropouts        %lu\n",
                chk.card_err ? chk.card_err : "OK", (unsigned long)chk.read_kbs, (unsigned long)chk.write_kbs,
                (unsigned long)chk.wait_ms, (unsigned long)chk.card_drops);
    if (chk.done & 2) {
        for (i = 0; i < NLOAD; i++) {
            fprintf(f, "%u.%u%% average, %u.%u%% peak", chk.load[i] / 10, chk.load[i] % 10, chk.peak[i] / 10, chk.peak[i] % 10);
            if (app_dsi) fprintf(f, " (at 67 MHz %u.%u%%)", chk.slow[i] / 10, chk.slow[i] % 10);
            fprintf(f, "   %s\n", what[i]);
        }
        fprintf(f, "dropouts        %lu\n", (unsigned long)chk.load_drops);
    }
    return fclose(f) ? "CANNOT WRITE" : 0;
}
