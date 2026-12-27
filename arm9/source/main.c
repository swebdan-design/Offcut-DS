/*
 * OFFCUT DS -- by Synth Centric
 * ARM9: start-up, the render interrupt, the main loop.
 */
#include <fat.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "app.h"
#include "gfx.h"
#include "kick_bin.h"
#include "snare_bin.h"
#include "hat_bin.h"
#include "open_bin.h"
#include "clap_bin.h"
#include "rim_bin.h"
#include "tom_bin.h"
#include "shaker_bin.h"
#include "loop_bin.h"

static shared_t shared_store __attribute__((aligned(32)));
static int16_t ring_l[AUDIO_RING] __attribute__((aligned(32)));
static int16_t ring_r[AUDIO_RING] __attribute__((aligned(32)));
shared_t *SH;
int app_card, app_dsi;
static uint32_t rendered;

uint32_t clk(void)
{
    uint32_t h, l;
    do { h = TIMER_DATA(3); l = TIMER_DATA(2); } while (h != TIMER_DATA(3));
    return h << 16 | l;
}

static void render_irq(void)
{
    uint32_t req = SH->blk_requested;
    while (rendered < req) {
        uint32_t slot = rendered & (AUDIO_NBLK - 1), t = clk();
        int16_t *l = ring_l + slot * AUDIO_BLOCK, *r = ring_r + slot * AUDIO_BLOCK;
        if (req - rendered > AUDIO_NBLK - 1) {              /* hopelessly late: skip ahead */
            rendered = req - 1;
            continue;
        }
        eng_render(l, r, SH->keys);
        DC_FlushRange(l, AUDIO_BLOCK * 2);
        DC_FlushRange(r, AUDIO_BLOCK * 2);
        SH->blk_done = ++rendered;
        t = clk() - t;
        eng_cost_sum += t;
        eng_cost_blocks++;
        if (t > eng_cost_max) eng_cost_max = t;
        req = SH->blk_requested;
    }
}

static void pad_mem(int i, const void *data, uint32_t bytes, int choke, int vol, int pan)
{
    play_t p;
    int old;
    memset(&p, 0, sizeof p);
    p.data = data;
    p.end = bytes / 2 - 1;
    p.step = 65536;
    p.vol_l = vol * (64 - (pan > 0 ? pan : 0)) / 64;
    p.vol_r = vol * (64 + (pan < 0 ? pan : 0)) / 64;
    p.dec = p.rel = p.sustain = 65536;
    p.choke = (uint8_t)choke;
    eng_prepare(&p);
    old = enterCriticalSection();
    eng_pad[i] = p;
    leaveCriticalSection(old);
}

void app_reset_pads(void)
{
#define D(i, n, ch, v, pan) pad_mem(i, n##_bin, n##_bin_size, ch, v, pan)
    static uint32_t beat[32];
    static uint8_t bass[32];
    int s;
    D(0, kick, 0, 27000, 0);   D(1, snare, 0, 20000, 0); D(2, hat, 1, 9000, 20);   D(3, open, 1, 9000, 20);
    D(4, clap, 0, 14000, -12); D(5, rim, 0, 14000, 24);  D(6, tom, 0, 20000, -24); D(7, shaker, 0, 12000, -30);
    for (s = 0; s < 32; s++) {
        beat[s] = (s % 16 == 0 || s % 16 == 7 || s % 16 == 10 ? 1u : 0) | (s % 8 == 4 ? 2u : 0) |
                  (s % 2 == 0 && s != 30 ? 4u : 0) | (s == 30 ? 8u : 0) | (s == 28 ? 16u : 0) | (s % 4 == 3 ? 128u : 0);
        bass[s] = BASS_REST;
    }
    bass[0] = 29; bass[7] = 29; bass[10] = 32; bass[16] = 25; bass[23] = 25; bass[26] = 27;
    eng_beat_pads(beat);
    eng_bass(bass);
}

/* the biggest single piece of memory, leaving `keep` for everything else */
static void take_pool(uint32_t keep)
{
    uint32_t size = 16u << 20;
    void *volatile spare = malloc(keep);          /* volatile: or the pair is optimised away */
    void *m = 0;
    while (size > 65536 && !(m = memalign(32, size))) size -= 32768;
    free(spare);
    pool_init(m, m ? size / 2 - 32 : 0);
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    app_dsi = isDSiMode();
    if (app_dsi) setCpuClock(true);
    gfx_init();
    ui_boot("STARTING");
    TIMER_CR(2) = TIMER_CR(3) = 0;
    TIMER_DATA(2) = TIMER_DATA(3) = 0;
    TIMER_CR(3) = TIMER_ENABLE | TIMER_CASCADE;
    TIMER_CR(2) = TIMER_ENABLE | TIMER_DIV_1;

    eng_init();
    app_card = fatInitDefault();
    take_pool(app_dsi ? 1024 * 1024 : 448 * 1024);
    loop_set_mem((const int16_t *)loop_bin, loop_bin_size / 2, 16364, "BUILT-IN LOOP");
    app_reset_pads();
    eng_fx(1, 0);

    DC_FlushRange(&shared_store, sizeof shared_store);
    DC_InvalidateRange(&shared_store, sizeof shared_store);
    SH = (shared_t *)memUncached(&shared_store);
    memset(SH, 0, sizeof *SH);
    DC_FlushRange(ring_l, sizeof ring_l);
    DC_FlushRange(ring_r, sizeof ring_r);
    SH->buf_l = ring_l; SH->buf_r = ring_r;
    SH->magic = SHARED_MAGIC;
    irqSet(IRQ_IPC_SYNC, render_irq);
    REG_IPC_SYNC = IPC_SYNC_IRQ_ENABLE;
    irqEnable(IRQ_IPC_SYNC);
    fifoSendAddress(FIFO_OFFCUT, &shared_store);
    while (!fifoCheckValue32(FIFO_OFFCUT)) swiWaitForVBlank();
    fifoGetValue32(FIFO_OFFCUT);

    if (app_card) {
        mkdir(DIR_HOME, 0777);
        ui_boot("READING THE CARD");
        if (!sf2_open(DIR_HOME "/STARTER.SF2")) sf2_load(0, 0);
        sf2_close();
    }
    ui_init();
    while (1) {
        touchPosition t;
        swiWaitForVBlank();
        scanKeys();
        touchRead(&t);
        ui_frame(keysDown(), keysHeld(), &t);
    }
    return 0;
}
