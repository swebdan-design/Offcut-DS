/*
 * OFFCUT DS -- by Synth Centric
 * The render path (see engine.h).  No division, no floating point in here.
 */
#include <string.h>
#include "engine.h"

typedef struct {
    play_t   p;
    uint32_t pos, frac;
    int32_t  gl, gr;                   /* gain now (ramps to the target)          */
    int32_t  lp, bp;
    int32_t  env;
    uint32_t age;
    uint16_t hold;
    uint8_t  on, stage, id, dying;
} voice_t;
enum { E_ATTACK, E_HOLD, E_DECAY, E_RELEASE };

#define N ((int)AUDIO_BLOCK)
static AUDIO_BSS int32_t bus_l[AUDIO_BLOCK], bus_r[AUDIO_BLOCK];
static voice_t vc[NVOICE];
static uint32_t age;

play_t eng_pad[NPAD];
volatile uint8_t eng_pad_hit[NPAD], eng_keys_live;
volatile uint32_t eng_beat_on, eng_step, eng_hit_count, eng_voices;
volatile int32_t eng_hit_err;
volatile uint32_t eng_cost_sum, eng_cost_max, eng_cost_blocks;

/* ---- queue: main loop -> interrupt -------------------------------------- */
enum { Q_ON, Q_OFF, Q_PAD, Q_KILL, Q_BEAT };
#define QN 32
static struct { uint8_t type, id; play_t p; } q[QN];
static volatile uint32_t q_head, q_tail;
static uint32_t beat_mask[32];
static uint8_t bass_seq[32];
static volatile int32_t fx_drive_on, fx_delay_on;
static uint32_t bass_inc[128];

/* ---- beat: 86 BPM, 16ths, bars of 16 ------------------------------------- */
#define STEP_LEN 5708u                 /* FS_HZ * 60 / 86 / 4                     */
static uint32_t beat_pos, beat_step;

/* ---- mixing ---------------------------------------------------------------- */
static AUDIO_CODE void run_lin(voice_t *v, int32_t *l, int32_t *r, uint32_t n, int32_t dl, int32_t dr)
{
    const int16_t *s = v->p.data + v->pos;
    uint32_t pos = v->frac, step = v->p.step;
    int32_t gl = v->gl, gr = v->gr;
    do {
        const int16_t *p = s + (pos >> 16);
        int32_t a = p[0], x = a + (((p[1] - a) * (int32_t)((pos >> 1) & 0x7FFF)) >> 15);
        pos += step;
        *l++ += (x * gl) >> 15; *r++ += (x * gr) >> 15;
        gl += dl; gr += dr;
    } while (--n);
    v->pos += pos >> 16; v->frac = pos & 0xFFFF;
    v->gl = gl; v->gr = gr;
}

static AUDIO_CODE void run_filt(voice_t *v, int32_t *l, int32_t *r, uint32_t n, int32_t dl, int32_t dr)
{
    const int16_t *s = v->p.data + v->pos;
    uint32_t pos = v->frac, step = v->p.step;
    int32_t gl = v->gl, gr = v->gr, lp = v->lp, bp = v->bp, f = v->p.f, res = v->p.q;
    do {
        const int16_t *p = s + (pos >> 16);
        int32_t a = p[0], h, x = a + (((p[1] - a) * (int32_t)((pos >> 1) & 0x7FFF)) >> 15);
        pos += step;
        lp += (bp * f) >> 14;
        h = x - lp - ((bp * res) >> 14);
        bp += (h * f) >> 14;
        *l++ += (lp * gl) >> 15; *r++ += (lp * gr) >> 15;
        gl += dl; gr += dr;
    } while (--n);
    v->pos += pos >> 16; v->frac = pos & 0xFFFF;
    v->gl = gl; v->gr = gr; v->lp = lp; v->bp = bp;
}

/* one block of one voice.  p.safe turns "samples left" into "output samples
 * that cannot run past the end" without dividing. */
static AUDIO_CODE void mix_voice(voice_t *v, int32_t dl, int32_t dr)
{
    uint32_t i = 0, looping = v->p.loop_len && (v->stage != E_RELEASE || v->p.loop_rel);
    while (i < AUDIO_BLOCK) {
        uint32_t left, n;
        while (v->pos >= v->p.end) {
            if (!looping) { v->on = 0; return; }
            v->pos -= v->p.loop_len;
        }
        left = v->p.end - v->pos;
        if (left > 32000) left = 32000;
        n = (uint32_t)(((uint64_t)(left - 1) * v->p.safe) >> 8);
        if (n < 1) n = 1;
        if (n > AUDIO_BLOCK - i) n = AUDIO_BLOCK - i;
        if (v->p.f) run_filt(v, bus_l + i, bus_r + i, n, dl, dr);
        else run_lin(v, bus_l + i, bus_r + i, n, dl, dr);
        i += n;
    }
}

static AUDIO_CODE void env_step(voice_t *v)
{
    switch (v->stage) {
    case E_ATTACK:
        v->env += v->p.atk;
        if (!v->p.atk || v->env >= 65536) { v->env = 65536; v->stage = E_HOLD; v->hold = v->p.hold; }
        break;
    case E_HOLD:
        if (v->hold) { v->hold--; break; }
        v->stage = E_DECAY;
        /* fall through */
    case E_DECAY:
        v->env = (int32_t)(((uint64_t)(uint32_t)v->env * v->p.dec) >> 16);
        if (v->env < v->p.sustain) v->env = v->p.sustain;
        break;
    default:
        v->env = (int32_t)(((uint64_t)(uint32_t)v->env * v->p.rel) >> 16);
        break;
    }
    if (v->env < 24 && v->stage != E_ATTACK) v->dying = 1;
}

static AUDIO_CODE void voice_start(int lo, int n, uint8_t id, const play_t *p)
{
    int i, best = lo;
    uint32_t oldest = 0;
    voice_t *v;
    if (!p->data) return;
    if (p->choke)
        for (i = lo; i < lo + n; i++)
            if (vc[i].on && vc[i].p.choke == p->choke) vc[i].dying = 1;     /* fades over one block */
    for (i = lo; i < lo + n; i++) {
        uint32_t a = age - vc[i].age;
        if (!vc[i].on) { best = i; break; }
        if (vc[i].dying) a += 0x40000000u;
        if (a >= oldest) { oldest = a; best = i; }
    }
    v = &vc[best];
    v->p = *p;
    v->pos = p->start; v->frac = 0;
    v->lp = v->bp = 0;
    v->stage = E_ATTACK; v->env = 0; v->hold = 0; v->dying = 0;
    v->id = id; v->age = ++age;
    if (p->atk) v->gl = v->gr = 0;
    else { v->gl = p->vol_l; v->gr = p->vol_r; }
    v->on = 1;
}

static AUDIO_CODE void pad_start(int i)
{
    voice_start(0, V_PAD, (uint8_t)i, &eng_pad[i]);
    eng_pad_hit[i] = 1;
}

/* ---- bass: a saw through the resonant filter ------------------------------- */
static uint32_t bs_ph, bs_inc;
static int32_t bs_lp, bs_bp, bs_env, bs_gate, bs_amp;

static AUDIO_CODE void bass_render(void)
{
    int32_t f, i, amp = bs_amp, target = bs_gate ? 11000 : 0, d;
    if (!amp && !target) return;
    d = (target - amp) >> 7;
    if (!d && target != amp) amp = target;
    bs_env -= bs_env >> 5;
    f = 700 + (bs_env >> 3);
    for (i = 0; i < N; i++) {
        int32_t x = ((int32_t)bs_ph >> 17) + ((int32_t)(bs_ph << 1) >> 19), h;
        bs_ph += bs_inc;
        bs_lp += (bs_bp * f) >> 14;
        h = x - bs_lp - ((bs_bp * 7000) >> 14);
        bs_bp += (h * f) >> 14;
        h = (bs_lp * amp) >> 15;
        bus_l[i] += h; bus_r[i] += h;
        amp += d;
    }
    bs_amp = amp < 0 ? 0 : amp;
}

/* ---- effects -------------------------------------------------------------- */
#define DLY 8192                       /* 250 ms                                  */
static int16_t dly_l[DLY], dly_r[DLY];
static uint32_t dly_w;
static int32_t lim_gain = 32768;

static AUDIO_CODE void fx_drive(void)
{
    int32_t *b = bus_l, i, k;
    for (k = 0; k < 2; k++, b = bus_r)
        for (i = 0; i < N; i++) {
            int32_t x = b[i] + (b[i] >> 1);
            if (x > 30000) x = 30000; else if (x < -30000) x = -30000;
            b[i] = x - (((((x * x) >> 15) * x) >> 15) >> 2);
        }
}

static AUDIO_CODE void fx_delay(void)
{
    uint32_t w = dly_w, i;
    for (i = 0; i < AUDIO_BLOCK; i++) {
        int32_t a = dly_l[w], b = dly_r[w], l = bus_l[i], r = bus_r[i];
        int32_t fl = (l >> 2) + ((b * 3) >> 3), fr = (r >> 2) + ((a * 3) >> 3);
        if (fl > 32767) fl = 32767; else if (fl < -32768) fl = -32768;
        if (fr > 32767) fr = 32767; else if (fr < -32768) fr = -32768;
        dly_l[w] = (int16_t)fl; dly_r[w] = (int16_t)fr;
        bus_l[i] = l + a; bus_r[i] = r + b;
        w = (w + 1) & (DLY - 1);
    }
    dly_w = w;
}

static AUDIO_CODE void limit(int16_t *ol, int16_t *or)
{
    int32_t i, pk = 0, g = lim_gain, want = 32768, d;
    for (i = 0; i < N; i++) {
        int32_t a = bus_l[i], b = bus_r[i];
        if (a < 0) a = -a;
        if (b < 0) b = -b;
        if (b > a) a = b;
        if (a > pk) pk = a;
    }
    /* lower the gain until the peak fits: shifts and adds, no divide */
    if (pk > 31000) { want = g; while (want > 256 && (((int64_t)pk * want) >> 15) > 31000) want -= (want >> 4) + 1; }
    d = want < g ? (want - g) >> 5 : (want - g) >> 13;      /* down within 1 ms, back slowly */
    if (want > g && !d) g = want;
    for (i = 0; i < N; i++) {
        int32_t a, b;
        if (d < 0 ? g > want : g < want) g += d;
        a = (int32_t)(((int64_t)bus_l[i] * g) >> 15);
        b = (int32_t)(((int64_t)bus_r[i] * g) >> 15);
        if (a > 32767) a = 32767; else if (a < -32768) a = -32768;
        if (b > 32767) b = 32767; else if (b < -32768) b = -32768;
        ol[i] = (int16_t)a; or[i] = (int16_t)b;
    }
    lim_gain = g;
}

/* ---- one block ------------------------------------------------------------ */
static const uint8_t key_bit[8] = { 6, 7, 5, 4, 10, 11, 0, 1 };  /* UP DOWN LEFT RIGHT X Y A B */
static uint32_t keys_was;

AUDIO_CODE void eng_render(int16_t *ol, int16_t *or, uint32_t keys)
{
    uint32_t i, live = 0, down = keys & ~keys_was;
    keys_was = keys;
    for (i = 0; i < AUDIO_BLOCK; i++) bus_l[i] = bus_r[i] = 0;

    while (q_tail != q_head) {
        uint32_t t = q_tail & (QN - 1), k;
        switch (q[t].type) {
        case Q_ON: voice_start(V_PAD, V_INS, q[t].id, &q[t].p); break;
        case Q_OFF:
            for (k = V_PAD; k < NVOICE; k++)
                if (vc[k].on && vc[k].id == q[t].id && vc[k].p.gated) vc[k].stage = E_RELEASE;
            break;
        case Q_PAD: pad_start(q[t].id); break;
        case Q_BEAT:
            eng_beat_on = q[t].id; beat_pos = 0; beat_step = 31;
            if (!eng_beat_on) bs_gate = 0;
            break;
        default:
            for (k = 0; k < NVOICE; k++) vc[k].on = 0;
            bs_gate = 0; bs_amp = 0;
            break;
        }
        q_tail++;
    }

    if (eng_beat_on) {
        if (beat_pos < AUDIO_BLOCK) {
            uint32_t m, s = beat_step = (beat_step + 1) & 31;
            for (m = beat_mask[s], i = 0; m; m >>= 1, i++) if (m & 1) pad_start((int)i);
            if (bass_seq[s] != BASS_REST) { bs_inc = bass_inc[bass_seq[s]]; bs_gate = 1; bs_env = 40000; }
            else if (!(s & 1)) bs_gate = 0;
            eng_step = s;
        }
    }
    if (eng_keys_live && down)
        for (i = 0; i < 8; i++)
            if (down & (1u << key_bit[i])) {
                pad_start((int)i);
                /* distance to the nearest 8th note, as heard: the player reacts
                 * to sound rendered AUDIO_LEAD blocks ago, plus half a block for
                 * when in the block the press really came */
                int32_t e = (int32_t)(beat_pos + ((beat_step & 1) ? STEP_LEN : 0)) -
                            (int32_t)(AUDIO_BLOCK * AUDIO_LEAD + AUDIO_BLOCK / 2);
                if (e > (int32_t)STEP_LEN) e -= 2 * (int32_t)STEP_LEN;
                eng_hit_err = e;
                eng_hit_count++;
            }
    if (eng_beat_on) {
        beat_pos += AUDIO_BLOCK;
        if (beat_pos >= STEP_LEN) beat_pos -= STEP_LEN;
    }

    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &vc[i];
        int32_t tl, tr;
        if (!v->on) continue;
        live++;
        env_step(v);
        tl = v->dying ? 0 : (int32_t)(((int64_t)v->p.vol_l * v->env) >> 16);
        tr = v->dying ? 0 : (int32_t)(((int64_t)v->p.vol_r * v->env) >> 16);
        mix_voice(v, (tl - v->gl) >> 7, (tr - v->gr) >> 7);
        if (v->dying) v->on = 0;
        v->gl = tl; v->gr = tr;
    }
    eng_voices = live;
    bass_render();
    if (fx_drive_on) fx_drive();
    if (fx_delay_on) fx_delay();
    limit(ol, or);
}

/* ---- main-loop side ------------------------------------------------------- */
static int push(uint8_t type, uint8_t id, const play_t *p)
{
    uint32_t h = q_head;
    if (h - q_tail >= QN) return 0;
    q[h & (QN - 1)].type = type;
    q[h & (QN - 1)].id = id;
    if (p) q[h & (QN - 1)].p = *p;
    __asm__ volatile("" ::: "memory");
    q_head = h + 1;
    return 1;
}
int  eng_note_on(uint8_t id, const play_t *p) { return push(Q_ON, id, p); }
void eng_note_off(uint8_t id) { push(Q_OFF, id, 0); }
void eng_pad_on(int pad) { push(Q_PAD, (uint8_t)pad, 0); }
void eng_beat(int on) { push(Q_BEAT, on != 0, 0); }
void eng_kill_all(void)
{
    push(Q_BEAT, 0, 0);
    push(Q_KILL, 0, 0);
#ifdef __NDS__
    while (q_tail != q_head) swiWaitForVBlank();
#else
    { static int16_t a[AUDIO_BLOCK], b[AUDIO_BLOCK]; eng_render(a, b, 0); }
#endif
}
void eng_beat_pads(const uint32_t m[32]) { memcpy(beat_mask, m, sizeof beat_mask); }
void eng_bass(const uint8_t n[32]) { memcpy(bass_seq, n, sizeof bass_seq); }
void eng_fx(int drive, int delay)
{
    fx_drive_on = drive;
    if (delay && !fx_delay_on) { memset(dly_l, 0, sizeof dly_l); memset(dly_r, 0, sizeof dly_r); }
    fx_delay_on = delay;
}
void eng_prepare(play_t *p) { p->safe = p->step ? (1u << 24) / (p->step + 1) : 1; }

/* 2^(cents/1200), 16.16, by table and linear interpolation */
static const uint32_t semi[13] = { 65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032,
                                   110218, 116772, 123715, 131072 };
uint32_t step_for(uint32_t rate, int32_t cents)
{
    int32_t oct = 0, s, c;
    uint64_t r;
    while (cents < 0) { cents += 1200; oct--; }
    while (cents >= 1200) { cents -= 1200; oct++; }
    s = cents / 100; c = cents % 100;
    r = semi[s] + (semi[s + 1] - semi[s]) * (uint32_t)c / 100;
    r = r * rate / FS_HZ;
    if (oct < 0) r >>= -oct; else r <<= oct;
    if (r > 0x7F0000) r = 0x7F0000;
    return r ? (uint32_t)r : 1;
}

void eng_stress(int n_pad, int n_filt, int n_ins, const int16_t *data, uint32_t len)
{
    /* a wide, quiet chord spread over the whole sample memory, so the cache
     * works as hard as it would in a real beat */
    static const int16_t chord[8] = { -1200, -500, -200, 0, 300, 700, 1000, 1200 };
    int i;
    play_t p;
    memset(&p, 0, sizeof p);
    p.data = data; p.dec = p.rel = 65536; p.sustain = 65536; p.atk = 2000;
    p.vol_l = p.vol_r = VOL_ONE / 14;
    eng_kill_all();
    for (i = 0; i < n_pad + n_ins; i++) {
        uint32_t seg = len / (uint32_t)(n_pad + n_ins + 1);
        p.start = seg * (uint32_t)i;
        p.end = p.start + seg - 2;
        p.loop_len = seg - 4;
        p.loop_start = p.end - p.loop_len;
        p.step = step_for(FS_HZ / 2, chord[i & 7]);
        p.f = i < n_filt || i >= n_pad ? 5000 : 0;
        p.q = 12000;
        eng_prepare(&p);
#ifdef __NDS__
        {
            int old = enterCriticalSection();
            voice_start(i < n_pad ? 0 : V_PAD, i < n_pad ? V_PAD : V_INS, (uint8_t)i, &p);
            leaveCriticalSection(old);
        }
#else
        voice_start(i < n_pad ? 0 : V_PAD, i < n_pad ? V_PAD : V_INS, (uint8_t)i, &p);
#endif
    }
}

void eng_init(void)
{
    /* phase increments: f * 2^32 / fs, from A440 down by semitones */
    int n;
    for (n = 0; n < 128; n++) {
        uint32_t s = step_for(FS_HZ, (n - 69) * 100);              /* f / 440, 16.16 */
        bass_inc[n] = (uint32_t)(((uint64_t)s * 57741757u) >> 16); /* 440 * 2^32 / 32728.5 */
        if (n < 32) bass_seq[n] = BASS_REST;
    }
}
