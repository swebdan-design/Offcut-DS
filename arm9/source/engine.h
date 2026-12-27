/*
 * OFFCUT DS -- by Synth Centric
 * The sound engine: 24 sample voices (16 for pads, 8 for the instrument), a
 * bass voice, drive, delay and a limiter.  Everything here except eng_render
 * is called from the main loop; notes reach the render interrupt by a queue.
 */
#ifndef OFFCUT_ENGINE_H
#define OFFCUT_ENGINE_H
#include <stdint.h>
#include "ipc.h"

#ifdef __NDS__
#include <nds.h>
#define AUDIO_CODE ITCM_CODE
#define AUDIO_BSS  DTCM_BSS
#else
#define AUDIO_CODE
#define AUDIO_BSS
#endif

#define NPAD     16
#define V_PAD    16                    /* voices 0..15                            */
#define V_INS    8                     /* voices 16..23                           */
#define NVOICE   (V_PAD + V_INS)
#define VOL_ONE  32768

/* What to play: filled in by the main loop, copied whole by the interrupt.
 * data must stay readable to data[end] (one guard sample). */
typedef struct {
    const int16_t *data;
    uint32_t start, end;               /* samples                                 */
    uint32_t loop_start, loop_len;     /* loop_len 0 = no loop; loop ends at end  */
    uint32_t step;                     /* 16.16 samples per output sample         */
    uint32_t safe;                     /* (1 << 24) / step, see mix_voice         */
    int32_t  vol_l, vol_r;             /* VOL_ONE = full                          */
    int32_t  f, q;                     /* filter, Q14; f 0 = off                  */
    /* envelope, levels 0..65536, per block.  atk 0 = starts at full level      */
    int32_t  atk, sustain;
    uint32_t dec, rel;                 /* multiply by dec/65536 each block        */
    uint16_t hold;                     /* blocks                                  */
    uint8_t  loop_rel;                 /* keep looping after release              */
    uint8_t  choke;                    /* 0 = none                                */
    uint8_t  gated;                    /* follows note-off                        */
} play_t;

extern play_t eng_pad[NPAD];           /* .data NULL = empty pad                  */
extern volatile uint8_t eng_pad_hit[NPAD];      /* set by the interrupt           */
extern volatile uint8_t eng_keys_live;          /* buttons play pads 1-8          */
extern volatile uint32_t eng_beat_on;
extern volatile uint32_t eng_step;              /* 0..31, the step now sounding   */
extern volatile int32_t  eng_hit_err;           /* last button hit against the beat, samples */
extern volatile uint32_t eng_hit_count;
extern volatile uint32_t eng_voices;

/* cost of rendering, in bus clocks (33.5 MHz); a block lasts 131072 */
extern volatile uint32_t eng_cost_sum, eng_cost_max, eng_cost_blocks;

void eng_init(void);
void eng_prepare(play_t *p);                    /* fills in p->safe               */
int  eng_note_on(uint8_t id, const play_t *p);  /* instrument voice; id for off   */
void eng_note_off(uint8_t id);
void eng_pad_on(int pad);
void eng_kill_all(void);                        /* returns once nothing plays     */
void eng_beat(int on);
void eng_beat_pads(const uint32_t mask[32]);    /* which pads play on each step   */
#define BASS_REST 0xFF
void eng_bass(const uint8_t notes[32]);         /* MIDI notes, or BASS_REST       */
void eng_fx(int drive, int delay);
/* load test: n_pad + n_ins sustained voices, n_filt pad voices filtered */
void eng_stress(int n_pad, int n_filt, int n_ins, const int16_t *data, uint32_t len);

void eng_render(int16_t *l, int16_t *r, uint32_t keys);

uint32_t step_for(uint32_t rate, int32_t cents);        /* 16.16 step              */
#endif
