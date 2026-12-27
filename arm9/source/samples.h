/*
 * OFFCUT DS -- by Synth Centric
 * Sample memory (the "pool"), WAV import and SoundFont instruments.
 * Plain C and stdio: the host tests build the same files.
 */
#ifndef OFFCUT_SAMPLES_H
#define OFFCUT_SAMPLES_H
#include <stdint.h>
#include "engine.h"

/* one arena: the loop grows from the bottom, the instrument sits at the top  */
extern int16_t *pool;
extern uint32_t pool_len;                       /* samples                      */
void pool_init(int16_t *mem, uint32_t samples);
uint32_t pool_seconds_free10(void);             /* tenths of a second           */

typedef struct {
    char name[32];
    uint32_t len;                               /* samples at FS_HZ             */
    int cut;                                    /* 1 = file did not fit whole   */
} loop_t;
extern loop_t the_loop;

/* results: 0 = fine, or a short reason to show */
typedef void (*progress_fn)(int percent);
const char *wav_load(const char *path, const char *name, progress_fn pr);
const char *loop_set_mem(const int16_t *src, uint32_t n, uint32_t rate, const char *name);

#define SF2_MAX_PRESETS 320
typedef struct { char name[21]; uint16_t bank, prog; uint16_t bag0, bag1; } sfpreset_t;
typedef struct {
    int n;
    sfpreset_t p[SF2_MAX_PRESETS];
} sfbank_t;
extern sfbank_t sf_bank;

typedef struct { uint8_t klo, khi, root; int16_t root_cents; uint32_t rate; uint16_t scale; play_t play; } zone_t;
#define SF2_MAX_ZONES 96
typedef struct {
    char name[21];
    int nz;
    zone_t z[SF2_MAX_ZONES];
    uint32_t samples;                           /* pool used                    */
} instr_t;
extern instr_t the_instr;

const char *sf2_open(const char *path);         /* reads the index, lists presets */
int32_t sf2_cost(int preset);                   /* samples needed, slim; -1 = none */
const char *sf2_load(int preset, progress_fn pr);
void sf2_close(void);
/* fills out[] for a key; returns how many voices the note needs (0..max) */
int instr_note(int key, int vel, play_t *out, int max);
#endif
