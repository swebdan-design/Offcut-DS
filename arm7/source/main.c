/*
 * OFFCUT DS -- by Synth Centric
 * ARM7: the audio clock, the two streaming channels, buttons and touch.
 * Buttons are read in the audio interrupt (every 3.91 ms), not once a frame.
 */
#include <nds.h>
#include "ipc.h"

static shared_t *volatile SH;
static volatile bool exit_loop;
static uint32_t blk;

static void block_irq(void)
{
    uint32_t k = ++blk, ext;
    /* the block that starts now must already have been rendered */
    if (k > AUDIO_LEAD && SH->blk_done < k + 1) SH->dropouts++;
    SH->blk_played = k;
    ext = ~REG_KEYXY;                                  /* bit 0 = X, bit 1 = Y */
    SH->keys = (~REG_KEYINPUT & 0x3FFu) | ((ext & 3u) << 10);
    SH->blk_requested = k + AUDIO_LEAD + 1;
    REG_IPC_SYNC = IPC_SYNC_IRQ_REQUEST | IPC_SYNC_IRQ_ENABLE;
}

static void start_stream(void)
{
    int ch, old;
    for (ch = 0; ch < 2; ch++) {
        SCHANNEL_CR(ch) = 0;
        SCHANNEL_SOURCE(ch) = (u32)(ch ? SH->buf_r : SH->buf_l);
        SCHANNEL_TIMER(ch) = (u16)(0x10000u - SND_TIMER);
        SCHANNEL_REPEAT_POINT(ch) = 0;
        SCHANNEL_LENGTH(ch) = (AUDIO_RING * 2) / 4;
    }
    TIMER_CR(0) = 0;
    TIMER_DATA(0) = (u16)(0x10000u - AUDIO_BLOCK);
    old = enterCriticalSection();
    SCHANNEL_CR(0) = SCHANNEL_ENABLE | SOUND_REPEAT | SOUND_FORMAT_16BIT | SOUND_VOL(127) | SOUND_PAN(0);
    SCHANNEL_CR(1) = SCHANNEL_ENABLE | SOUND_REPEAT | SOUND_FORMAT_16BIT | SOUND_VOL(127) | SOUND_PAN(127);
    TIMER_CR(0) = TIMER_ENABLE | TIMER_IRQ_REQ | TIMER_DIV_1024;
    leaveCriticalSection(old);
}

static void vblank_handler(void) { inputGetAndSend(); }
static void power_button_callback(void) { exit_loop = true; }

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    enableSound();
    REG_SOUNDCNT = SOUND_ENABLE | SOUND_VOL(127);
    readUserSettings();
    ledBlink(LED_ALWAYS_ON);
    touchInit();
    irqInit();
    fifoInit();
    installSystemFIFO();
    setPowerButtonCB(power_button_callback);
    initClockIRQTimer(3);
    irqSet(IRQ_VBLANK, vblank_handler);
    irqSet(IRQ_TIMER0, block_irq);
    irqEnable(IRQ_VBLANK | IRQ_VCOUNT);

    while (!fifoCheckAddress(FIFO_OFFCUT)) swiWaitForVBlank();
    {
        shared_t *sh = (shared_t *)fifoGetAddress(FIFO_OFFCUT);
        if (sh->magic == SHARED_MAGIC) {
            SH = sh;
            start_stream();
            irqEnable(IRQ_TIMER0);
        }
    }
    fifoSendValue32(FIFO_OFFCUT, 1);

    while (!exit_loop) {
        const uint16_t mask = KEY_SELECT | KEY_START | KEY_L | KEY_R;
        if ((~REG_KEYINPUT & mask) == mask) exit_loop = true;
        swiWaitForVBlank();
    }
    irqDisable(IRQ_TIMER0);
    SCHANNEL_CR(0) = 0;
    SCHANNEL_CR(1) = 0;
    return 0;
}
