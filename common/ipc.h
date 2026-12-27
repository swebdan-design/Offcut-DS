/*
 * OFFCUT DS -- by Synth Centric
 * ARM9 <-> ARM7 contract: the shared block and the audio clock.
 *
 * One shared_t lives in main RAM.  The ARM7 has no cache; the ARM9 only touches
 * it through the uncached mirror.  The ARM7 owns the clock: TIMER0 at bus/1024
 * is one tick per output sample and interrupts once per block.  In that
 * interrupt it reads the buttons and rings the ARM9, which renders the block
 * AUDIO_LEAD ahead of the one now playing.
 */
#ifndef OFFCUT_IPC_H
#define OFFCUT_IPC_H
#include <stdint.h>

#define SND_TIMER   512u              /* channel period in bus/2 clocks          */
#define BUS_HZ      33513982u
#define FS_HZ       32728u            /* 16 756 991 / 512 = 32 728.5 Hz          */
#define AUDIO_BLOCK 128u              /* samples per block: 3.91 ms              */
#define AUDIO_NBLK  4u                /* blocks in the hardware ring             */
#define AUDIO_LEAD  2u                /* blocks rendered ahead of playback       */
#define AUDIO_RING  (AUDIO_BLOCK * AUDIO_NBLK)

typedef struct {
    uint32_t magic;
    int16_t *buf_l, *buf_r;
    volatile uint32_t blk_played;     /* block the speakers are on               */
    volatile uint32_t blk_requested;  /* ARM9 must render [.., blk_requested)    */
    volatile uint32_t blk_done;       /* ARM9 has rendered [0, blk_done)         */
    volatile uint32_t dropouts;       /* blocks that started before being ready  */
    volatile uint32_t keys;           /* buttons held (KEY_* bits), every block  */
} shared_t;

#define SHARED_MAGIC 0x0FFC0701u
#ifdef __NDS__
#define FIFO_OFFCUT  FIFO_USER_01
#endif
#endif
