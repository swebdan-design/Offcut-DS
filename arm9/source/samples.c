/*
 * OFFCUT DS -- by Synth Centric
 * Sample memory, WAV import and SoundFont 2 instruments (see samples.h).
 *
 * SoundFonts load "slim": one preset, the layer that velocity 100 plays, keys
 * C2 to C6, one side of a stereo pair, nothing after the loop, and nothing
 * faster than the engine's own 32 728 Hz.  Loops keep an exact whole length:
 * the resampling ratio is bent by a hair rather than the loop point.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "samples.h"

int16_t *pool;
uint32_t pool_len;
loop_t the_loop;
instr_t the_instr;
sfbank_t sf_bank;

void pool_init(int16_t *mem, uint32_t samples)
{
    pool = mem; pool_len = samples;
    memset(&the_loop, 0, sizeof the_loop);
    memset(&the_instr, 0, sizeof the_instr);
}
static uint32_t loop_room(void) { return the_loop.len ? the_loop.len + 16 : 0; }
uint32_t pool_seconds_free10(void)
{
    uint32_t used = loop_room() + the_instr.samples;
    return used >= pool_len ? 0 : (uint32_t)((uint64_t)(pool_len - used) * 10 / FS_HZ);
}

/* ---- resampler: 16 taps, 128 phases, windowed sinc ------------------------- */
#define TAPS 16
#define PH   128
static int16_t fir[PH + 1][TAPS];
static uint32_t fir_for;                        /* ratio the table was built for */

static void fir_build(uint32_t step)            /* step 16.16 input per output  */
{
    float cut = step > 65536 ? 65536.0f / (float)step * 0.88f : 0.97f;
    int p, t;
    if (fir_for == step) return;
    fir_for = step;
    for (p = 0; p <= PH; p++) {
        float h[TAPS], sum = 0;
        for (t = 0; t < TAPS; t++) {
            float x = (float)(t - TAPS / 2 + 1) - (float)p / PH;
            float a = 3.14159265f * x, w;
            h[t] = fabsf(x) < 1e-5f ? cut : sinf(a * cut) / a;
            w = x / (TAPS / 2);
            w = fabsf(w) >= 1 ? 0 : 0.42f + 0.5f * cosf(3.14159265f * w) + 0.08f * cosf(6.2831853f * w);
            h[t] *= w; sum += h[t];
        }
        for (t = 0; t < TAPS; t++) fir[p][t] = (int16_t)lrintf(h[t] / sum * 16384.0f);
    }
}

/* in[] is n_in samples; writes n_out.  pos0 and step are 32.32 / 16.16-ish: the
 * position is kept in 64 bits so a long file cannot drift.  out may overlap in
 * from below (out <= in): each output is written behind the inputs it needs. */
static void resample(int16_t *out, uint32_t n_out, const int16_t *in, uint32_t n_in,
                     int64_t pos0, uint64_t step32)
{
    uint32_t i;
    int64_t pos = pos0;
    int16_t hist[TAPS];                         /* inputs already overwritten    */
    int64_t hist_end = 0;                       /* in[0..hist_end) seen          */
    fir_build((uint32_t)(step32 >> 16));
    memset(hist, 0, sizeof hist);
    for (i = 0; i < n_out; i++) {
        int64_t ip = pos >> 32;
        int64_t want = ip + TAPS / 2 + 1;       /* newest input needed, exclusive */
        const int16_t *c = fir[(uint32_t)pos >> 25];
        int32_t acc = 8192, t;
        while (hist_end < want) {
            hist[hist_end & (TAPS - 1)] = hist_end < (int64_t)n_in ? in[hist_end] : 0;
            hist_end++;
        }
        for (t = 0; t < TAPS; t++) {
            int64_t k = ip - TAPS / 2 + 1 + t;
            acc += hist[k & (TAPS - 1)] * c[t];
        }
        acc >>= 14;
        out[i] = (int16_t)(acc > 32767 ? 32767 : acc < -32768 ? -32768 : acc);
        pos += (int64_t)step32;
    }
}

/* ---- WAV ------------------------------------------------------------------- */
static uint32_t le32(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static uint32_t le16(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8; }
static uint8_t io[12 * 1024] __attribute__((aligned(32)));

static int32_t one_sample(const uint8_t *b, int bytes, int is_float)
{
    if (is_float) {                             /* 32-bit float, without the FPU */
        uint32_t u = le32(b), m = (u & 0x7FFFFF) | 0x800000;
        int e = (int)((u >> 23) & 0xFF) - 127;
        int32_t v = e >= 0 ? 32767 : e < -16 ? 0 : (int32_t)(m >> (8 - e));
        return u >> 31 ? -v : v;
    }
    switch (bytes) {
    case 1: return ((int32_t)b[0] - 128) << 8;
    case 2: return (int16_t)le16(b);
    case 3: return (int16_t)le16(b + 1);
    default: return (int16_t)le16(b + 2);
    }
}

static void set_name(char *d, const char *s, size_t n)
{
    size_t i = 0;
    for (; *s && i + 1 < n; s++) d[i++] = (char)toupper((unsigned char)*s);
    d[i] = 0;
    if (i > 4 && d[i - 4] == '.') d[i - 4] = 0;
}

const char *wav_load(const char *path, const char *name, progress_fn pr)
{
    uint8_t h[40];
    FILE *f = fopen(path, "rb");
    uint32_t ch = 0, rate = 0, bits = 0, fmt = 0, data = 0, frames, n_out, n_in, got = 0, room, shift, per;
    uint64_t step;
    int16_t *in;
    int cut = 0;
    if (!f) return "CANNOT OPEN THE FILE";
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { fclose(f); return "NOT A WAV FILE"; }
    while (fread(h, 1, 8, f) == 8) {
        uint32_t sz = le32(h + 4);
        if (!memcmp(h, "fmt ", 4)) {
            uint32_t n = sz < 40 ? sz : 40;
            memset(h, 0, sizeof h);
            if (sz < 16 || fread(h, 1, n, f) != n) break;
            fmt = le16(h); ch = le16(h + 2); rate = le32(h + 4); bits = le16(h + 14);
            if (fmt == 0xFFFE && n >= 26) fmt = le16(h + 24);
            if (sz > n) fseek(f, (long)(sz - n), SEEK_CUR);
            if (sz & 1) fseek(f, 1, SEEK_CUR);
        } else if (!memcmp(h, "data", 4)) { data = sz; break; }
        else if (fseek(f, (long)(sz + (sz & 1)), SEEK_CUR)) break;
    }
    if (!data || !ch || ch > 8 || rate < 4000 || rate > 192000) { fclose(f); return "NO AUDIO FOUND IN THIS WAV"; }
    if (!((fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32))) {
        fclose(f); return "WAV TYPE NOT SUPPORTED";
    }
    per = ch * (bits / 8);
    frames = data / per;
    {                                           /* a header can claim too much  */
        long at = ftell(f), end;
        fseek(f, 0, SEEK_END); end = ftell(f); fseek(f, at, SEEK_SET);
        if (end > at && frames > (uint32_t)(end - at) / per) frames = (uint32_t)(end - at) / per;
    }
    if (frames < 64) { fclose(f); return "TOO SHORT"; }

    room = pool_len - the_instr.samples;
    if (room < 4096) { fclose(f); return "NO ROOM IN THE POOL"; }
    room -= 64;
    if (frames > room) { frames = room; cut = 1; }
    step = ((uint64_t)rate << 32) / FS_HZ;
    n_out = (uint32_t)(((uint64_t)frames * FS_HZ) / rate);
    if (n_out > room) { n_out = room; cut = 1; }
    n_in = (uint32_t)(((uint64_t)n_out * rate) / FS_HZ);
    if (n_in > frames) n_in = frames;
    /* read to the end of the space, resample down to the start of it */
    shift = room - n_in;
    in = pool + shift;
    the_loop.len = 0;
    while (got < n_in) {
        uint32_t want = sizeof io / per, n, i, c;
        if (want > n_in - got) want = n_in - got;
        n = (uint32_t)fread(io, per, want, f);
        if (!n) break;
        for (i = 0; i < n; i++) {
            int32_t s = 0;
            const uint8_t *b = io + i * per;
            uint32_t use = ch > 2 ? 2 : ch;
            for (c = 0; c < use; c++) s += one_sample(b + c * (bits / 8), (int)bits / 8, fmt == 3);
            in[got + i] = (int16_t)(use == 2 ? s / 2 : s);
        }
        got += n;
        if (pr) pr((int)((uint64_t)got * 80 / n_in));
    }
    fclose(f);
    if (got < 64) return "THE CARD STOPPED READING";
    if (got < n_in) n_out = (uint32_t)((uint64_t)got * FS_HZ / rate);
    resample(pool, n_out, in, got, 0, step);
    memset(pool + n_out, 0, 16 * sizeof *pool);
    the_loop.len = n_out;
    the_loop.cut = cut;
    set_name(the_loop.name, name, sizeof the_loop.name);
    if (pr) pr(100);
    return 0;
}

const char *loop_set_mem(const int16_t *src, uint32_t n, uint32_t rate, const char *name)
{
    uint32_t n_out = (uint32_t)((uint64_t)n * FS_HZ / rate);
    if (n_out + the_instr.samples + 64 > pool_len) return "NO ROOM IN THE POOL";
    resample(pool, n_out, src, n, 0, ((uint64_t)rate << 32) / FS_HZ);
    memset(pool + n_out, 0, 16 * sizeof *pool);
    the_loop.len = n_out; the_loop.cut = 0;
    set_name(the_loop.name, name, sizeof the_loop.name);
    return 0;
}

/* ---- SoundFont 2 ----------------------------------------------------------- */
enum { G_START = 0, G_END = 1, G_LSTART = 2, G_LEND = 3, G_STARTC = 4, G_FC = 8, G_Q = 9, G_ENDC = 12,
       G_PAN = 17, G_ATK = 34, G_HOLD = 35, G_DEC = 36, G_SUS = 37, G_REL = 38, G_INST = 41,
       G_KEYR = 43, G_VELR = 44, G_LSTARTC = 45, G_ATTEN = 48, G_LENDC = 50, G_COARSE = 51, G_FINE = 52,
       G_SAMPLE = 53, G_MODES = 54, G_SCALE = 56, G_CLASS = 57, G_ROOT = 58, G_COUNT = 61 };
#define SLIM_VEL 100
#define SLIM_LO  36
#define SLIM_HI  84

static FILE *sf;
static uint32_t smpl_at, smpl_len;              /* file offset; samples         */
static uint8_t *hyd;                            /* pbag pgen inst ibag igen shdr */
static struct { const uint8_t *p; uint32_t n; } pbag, pgen, inst, ibag, igen, shdr;

void sf2_close(void)
{
    if (sf) fclose(sf);
    free(hyd);
    sf = 0; hyd = 0; sf_bank.n = 0;
}

static int by_bank(const void *a, const void *b)
{
    const sfpreset_t *x = a, *y = b;
    int d = (int)x->bank - (int)y->bank;
    return d ? d : (int)x->prog - (int)y->prog;
}

const char *sf2_open(const char *path)
{
    uint8_t h[12];
    uint32_t pd_at = 0, pd_len = 0, i, pos, compressed = 0;
    long flen;
    sf2_close();
    sf = fopen(path, "rb");
    if (!sf) return "CANNOT OPEN THE FILE";
    fseek(sf, 0, SEEK_END); flen = ftell(sf); fseek(sf, 0, SEEK_SET);
    if (fread(h, 1, 12, sf) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "sfbk", 4)) { sf2_close(); return "NOT AN SF2 SOUNDFONT"; }
    pos = 12;
    while (!fseek(sf, (long)pos, SEEK_SET) && fread(h, 1, 12, sf) == 12) {
        uint32_t sz = le32(h + 4);
        if (!memcmp(h, "LIST", 4) && !memcmp(h + 8, "sdta", 4)) {
            uint8_t s[8];
            uint32_t q = pos + 12, e = pos + 8 + sz;
            while (q + 8 <= e && !fseek(sf, (long)q, SEEK_SET) && fread(s, 1, 8, sf) == 8) {
                if (!memcmp(s, "smpl", 4)) { smpl_at = q + 8; smpl_len = le32(s + 4) / 2; break; }
                q += 8 + le32(s + 4) + (le32(s + 4) & 1);
            }
        } else if (!memcmp(h, "LIST", 4) && !memcmp(h + 8, "pdta", 4)) { pd_at = pos + 12; pd_len = sz - 4; }
        if (sz > 0x7FFFFFF0u - pos) break;
        pos += 8 + sz + (sz & 1);
        if (pos >= (uint32_t)flen) break;
    }
    if (!pd_at || !smpl_at || pd_len > (uint32_t)flen) { sf2_close(); return "THIS SOUNDFONT IS DAMAGED"; }
    hyd = malloc(pd_len);
    if (!hyd) { sf2_close(); return "TOO MANY INSTRUMENTS IN THIS FILE"; }
    fseek(sf, (long)pd_at, SEEK_SET);
    if (fread(hyd, 1, pd_len, sf) != pd_len) { sf2_close(); return "THE CARD STOPPED READING"; }
    memset(&pbag, 0, sizeof pbag); memset(&pgen, 0, sizeof pgen); memset(&inst, 0, sizeof inst);
    memset(&ibag, 0, sizeof ibag); memset(&igen, 0, sizeof igen); memset(&shdr, 0, sizeof shdr);
    {
        const uint8_t *ph = 0;
        uint32_t nph = 0;
        for (pos = 0; pos + 8 <= pd_len;) {
            uint32_t sz = le32(hyd + pos + 4);
            const uint8_t *b = hyd + pos + 8;
            if (sz > pd_len - pos - 8) break;
#define SUB(id, dst, w) if (!memcmp(hyd + pos, id, 4)) { dst.p = b; dst.n = sz / (w); }
            SUB("pbag", pbag, 4) SUB("pgen", pgen, 4) SUB("inst", inst, 22)
            SUB("ibag", ibag, 4) SUB("igen", igen, 4) SUB("shdr", shdr, 46)
            if (!memcmp(hyd + pos, "phdr", 4)) { ph = b; nph = sz / 38; }
            pos += 8 + sz + (sz & 1);
        }
        if (nph < 2 || !pbag.n || !pgen.n || inst.n < 2 || !ibag.n || !igen.n || shdr.n < 2) { sf2_close(); return "THIS SOUNDFONT IS DAMAGED"; }
        for (i = 0; i + 1 < shdr.n; i++) if (le16(shdr.p + i * 46 + 44) & 0x10) compressed = 1;
        if (compressed) { sf2_close(); return "COMPRESSED (SF3): USE AN SF2 FILE"; }
        sf_bank.n = 0;
        for (i = 0; i + 1 < nph && sf_bank.n < SF2_MAX_PRESETS; i++) {
            const uint8_t *b = ph + i * 38;
            sfpreset_t *p = &sf_bank.p[sf_bank.n];
            int k;
            for (k = 0; k < 20 && b[k]; k++) p->name[k] = (char)(b[k] < 32 || b[k] > 126 ? ' ' : toupper(b[k]));
            p->name[k] = 0;
            p->prog = (uint16_t)le16(b + 20); p->bank = (uint16_t)le16(b + 22);
            p->bag0 = (uint16_t)le16(b + 24); p->bag1 = (uint16_t)le16(b + 38 + 24);
            if (p->bag1 > p->bag0 && p->bag1 < pbag.n) sf_bank.n++;
        }
        qsort(sf_bank.p, (size_t)sf_bank.n, sizeof sf_bank.p[0], by_bank);
    }
    return sf_bank.n ? 0 : "NO INSTRUMENTS IN THIS FILE";
}

typedef struct { int16_t g[G_COUNT]; uint64_t set; } gens_t;

/* reads one bag's generators over g; returns the index that ends it, or -1 */
static int read_bag(const uint8_t *bag, uint32_t nbag, const uint8_t *gen, uint32_t ngen, uint32_t i, gens_t *g, int stop)
{
    uint32_t a, b, k;
    int found = -1;
    if (i + 1 >= nbag) return -1;
    a = le16(bag + i * 4); b = le16(bag + i * 4 + 4);
    if (b > ngen) b = ngen;
    for (k = a; k < b; k++) {
        uint32_t op = le16(gen + k * 4);
        if (op < G_COUNT) { g->g[op] = (int16_t)le16(gen + k * 4 + 2); g->set |= 1ull << op; }
        if ((int)op == stop) { found = (uint16_t)le16(gen + k * 4 + 2); break; }
    }
    return found;
}

static void inst_defaults(gens_t *g)
{
    memset(g, 0, sizeof *g);
    g->g[G_FC] = 13500; g->g[G_SCALE] = 100; g->g[G_ROOT] = -1;
    g->g[G_ATK] = g->g[G_HOLD] = g->g[G_DEC] = g->g[G_REL] = -12000;
    g->g[G_KEYR] = 127 << 8; g->g[G_VELR] = 127 << 8;
}
static int lo(int16_t r) { return r & 0xFF; }
static int hi(int16_t r) { return (r >> 8) & 0xFF; }

typedef struct {
    int sample, klo, khi;
    gens_t g;                                   /* instrument + preset, summed  */
} raw_t;

/* walks a preset and calls fn for each zone a slim load keeps */
static int walk(int preset, raw_t *out, int max)
{
    const sfpreset_t *p = &sf_bank.p[preset];
    gens_t pglob;
    uint32_t pb;
    int n = 0, i, j;
    memset(&pglob, 0, sizeof pglob);
    pglob.g[G_KEYR] = pglob.g[G_VELR] = 127 << 8;
    for (pb = p->bag0; pb < p->bag1; pb++) {
        gens_t pz = pglob, iglob;
        uint32_t ib, ib0, ib1;
        int in;
        pz.set = 0;
        in = read_bag(pbag.p, pbag.n, pgen.p, pgen.n, pb, &pz, G_INST);
        if (in < 0) { if (pb == p->bag0) pglob = pz; continue; }
        if ((uint32_t)in + 1 >= inst.n) continue;
        if (SLIM_VEL < lo(pz.g[G_VELR]) || SLIM_VEL > hi(pz.g[G_VELR])) continue;
        inst_defaults(&iglob);
        ib0 = le16(inst.p + in * 22 + 20); ib1 = le16(inst.p + in * 22 + 42);
        for (ib = ib0; ib < ib1; ib++) {
            gens_t z = iglob;
            int s, a, b;
            static const uint8_t add[] = { G_FC, G_Q, G_PAN, G_ATK, G_HOLD, G_DEC, G_SUS, G_REL, G_ATTEN, G_COARSE, G_FINE };
            s = read_bag(ibag.p, ibag.n, igen.p, igen.n, ib, &z, G_SAMPLE);
            if (s < 0) { if (ib == ib0) iglob = z; continue; }
            if ((uint32_t)s + 1 >= shdr.n) continue;
            if (SLIM_VEL < lo(z.g[G_VELR]) || SLIM_VEL > hi(z.g[G_VELR])) continue;
            a = lo(z.g[G_KEYR]); if (lo(pz.g[G_KEYR]) > a) a = lo(pz.g[G_KEYR]);
            b = hi(z.g[G_KEYR]); if (hi(pz.g[G_KEYR]) < b) b = hi(pz.g[G_KEYR]);
            if (a < SLIM_LO) a = SLIM_LO;
            if (b > SLIM_HI) b = SLIM_HI;
            if (a > b) continue;
            for (i = 0; i < (int)sizeof add; i++) {
                int v = z.g[add[i]] + pz.g[add[i]];
                z.g[add[i]] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
            }
            if (le16(shdr.p + s * 46 + 44) & 0x8000) continue;      /* ROM sample   */
            /* the other half of a stereo pair already kept?  skip this one */
            for (j = 0; j < n; j++)
                if (out[j].klo == a && out[j].khi == b) {
                    uint32_t t = le16(shdr.p + s * 46 + 44) & 6, u = le16(shdr.p + out[j].sample * 46 + 44) & 6;
                    int link = (int)le16(shdr.p + s * 46 + 42);
                    if (t && u && (link == out[j].sample || (t != u && z.g[G_PAN] == -out[j].g.g[G_PAN] && z.g[G_PAN]))) break;
                }
            if (j < n) { out[j].g.g[G_PAN] = 0; continue; }
            if (n >= max) return n;
            out[n].sample = s; out[n].klo = a; out[n].khi = b; out[n].g = z;
            n++;
        }
    }
    return n;
}

/* where a zone's audio sits in the file and what it becomes in the pool */
typedef struct {
    uint32_t src, n_in, n_out, rate;
    uint32_t ls, le;                            /* loop, in pool samples; le 0 = none */
    int64_t pos0;
    uint64_t step;
} cut_t;

static int plan(const raw_t *r, cut_t *c)
{
    const uint8_t *h = shdr.p + r->sample * 46;
    const int16_t *g = r->g.g;
    int64_t s = (int64_t)le32(h + 20) + g[G_START] + g[G_STARTC] * 32768;
    int64_t e = (int64_t)le32(h + 24) + g[G_END] + g[G_ENDC] * 32768;
    int64_t ls = (int64_t)le32(h + 28) + g[G_LSTART] + g[G_LSTARTC] * 32768;
    int64_t le = (int64_t)le32(h + 32) + g[G_LEND] + g[G_LENDC] * 32768;
    int mode = g[G_MODES] & 3;
    memset(c, 0, sizeof *c);
    c->rate = le32(h + 36);
    if (c->rate < 400 || c->rate > 100000) c->rate = 44100;
    if (e > smpl_len) e = smpl_len;
    if (s < 0 || e - s < 16) return 0;
    if ((mode == 1 || mode == 3) && ls >= s && le <= e && le - ls >= 4) {
        if (mode == 1 && le + 1 < e) e = le + 1;    /* nothing after the loop is heard */
    } else ls = le = 0;
    c->src = (uint32_t)s; c->n_in = (uint32_t)(e - s);
    c->step = 1ull << 32;
    c->n_out = c->n_in;
    if (le) { c->ls = (uint32_t)(ls - s); c->le = (uint32_t)(le - s); }
    if (c->rate > FS_HZ + 200) {
        if (le) {
            uint32_t len = (uint32_t)(le - ls), nl = (uint32_t)(((uint64_t)len * FS_HZ + c->rate - 1) / c->rate);
            uint32_t nls = (uint32_t)((uint64_t)(uint32_t)(ls - s) * nl / len);
            c->step = ((uint64_t)len << 32) / nl;
            c->pos0 = (int64_t)((uint64_t)(uint32_t)(ls - s) << 32) - (int64_t)(c->step * nls);
            if (c->pos0 < 0) c->pos0 = 0;
            c->ls = nls; c->le = nls + nl;
            c->rate = (uint32_t)(((uint64_t)c->rate * nl + len / 2) / len);
        } else {
            c->step = ((uint64_t)c->rate << 32) / FS_HZ;
            c->rate = FS_HZ;
        }
        c->n_out = (uint32_t)(((uint64_t)c->n_in << 32) / c->step);
        if (c->le && c->n_out < c->le) c->n_out = c->le;
    }
    return 1;
}

static int same(const raw_t *a, const raw_t *b)
{
    static const uint8_t k[] = { G_START, G_END, G_LSTART, G_LEND, G_STARTC, G_ENDC, G_LSTARTC, G_LENDC, G_MODES };
    unsigned i;
    if (a->sample != b->sample) return 0;
    for (i = 0; i < sizeof k; i++) if (a->g.g[k[i]] != b->g.g[k[i]]) return 0;
    return 1;
}

static raw_t raw[SF2_MAX_ZONES];
#define GUARD 4

int32_t sf2_cost(int preset)
{
    int n, i, j;
    uint32_t tot = 0;
    cut_t c;
    if (!sf || preset < 0 || preset >= sf_bank.n) return -1;
    n = walk(preset, raw, SF2_MAX_ZONES);
    for (i = 0; i < n; i++) {
        for (j = 0; j < i; j++) if (same(&raw[i], &raw[j])) break;
        if (j == i && plan(&raw[i], &c)) tot += c.n_out + GUARD;
    }
    return n && tot ? (int32_t)tot : -1;
}

static uint32_t tc_blocks_decay(int tc)         /* timecents for 100 dB -> factor per block */
{
    float secs = powf(2.0f, (float)tc / 1200.0f), k;
    if (secs < 0.004f) secs = 0.004f;
    k = expf(-11.5129f * ((float)AUDIO_BLOCK / (float)FS_HZ) / secs);
    return (uint32_t)(k * 65536.0f);
}

const char *sf2_load(int preset, progress_fn pr)
{
    int n, i, j;
    uint32_t base, at, tot, done = 0, slack = 0;
    int32_t cost = sf2_cost(preset);
    cut_t c;
    if (cost < 0) return "NOTHING TO PLAY FROM C2 TO C6";
    n = walk(preset, raw, SF2_MAX_ZONES);
    for (i = 0; i < n; i++)                     /* room to read before shrinking */
        if (plan(&raw[i], &c) && c.n_in > c.n_out && c.n_in - c.n_out > slack) slack = c.n_in - c.n_out;
    slack += 64;
    tot = (uint32_t)cost + slack;
    if (tot + loop_room() > pool_len) return "TOO BIG FOR THE FREE POOL";
    base = pool_len - tot;
    the_instr.nz = 0; the_instr.samples = 0;
    at = base;
    for (i = 0; i < n; i++) {
        zone_t *z = &the_instr.z[the_instr.nz];
        const int16_t *g = raw[i].g.g;
        const uint8_t *h = shdr.p + raw[i].sample * 46;
        float amp, pan;
        int root;
        if (!plan(&raw[i], &c)) continue;
        for (j = 0; j < the_instr.nz; j++) if (same(&raw[i], &raw[the_instr.z[j].scale >> 8])) break;
        memset(z, 0, sizeof *z);
        if (j < the_instr.nz) z->play.data = the_instr.z[j].play.data;
        else {
            /* read above the destination, then resample down onto it */
            int16_t *dst = pool + at, *in = c.n_in > c.n_out ? dst + 32 : dst;
            uint32_t got = 0;
            if (fseek(sf, (long)(smpl_at + c.src * 2), SEEK_SET)) return "THE CARD STOPPED READING";
            while (got < c.n_in) {
                uint32_t want = c.n_in - got, r;
                if (want > 16384) want = 16384;
                r = (uint32_t)fread(in + got, 2, want, sf);
                if (!r) { the_instr.nz = 0; return "THE CARD STOPPED READING"; }
                got += r;
                if (pr) pr((int)((uint64_t)(done + (uint64_t)got * c.n_out / c.n_in) * 100 / (uint32_t)cost));
            }
            if (in != dst) resample(dst, c.n_out, in, c.n_in, c.pos0, c.step);
            for (j = 0; j < GUARD; j++) dst[c.n_out + (uint32_t)j] = 0;
            if (c.le) dst[c.le] = dst[c.ls];
            z->play.data = dst;
            at += c.n_out + GUARD; done += c.n_out;
        }
        z->klo = (uint8_t)raw[i].klo; z->khi = (uint8_t)raw[i].khi;
        root = g[G_ROOT] >= 0 && g[G_ROOT] < 128 ? g[G_ROOT] : h[40] < 128 ? h[40] : 60;
        z->scale = (uint16_t)((i << 8) | (g[G_SCALE] < 0 ? 0 : g[G_SCALE] > 200 ? 200 : g[G_SCALE]));
        z->root_cents = (int16_t)(root * 100 - g[G_COARSE] * 100 - g[G_FINE] - (int8_t)h[41]);
        z->root = (uint8_t)root;
        z->rate = c.rate;
        z->play.end = c.le ? c.le : c.n_out;
        if (c.le) { z->play.loop_start = c.ls; z->play.loop_len = c.le - c.ls; }
        z->play.loop_rel = (g[G_MODES] & 3) == 1;
        z->play.gated = 1;
        z->play.choke = 0;
        /* attenuation: real synths apply 0.4 of the file's figure (EMU's own quirk) */
        amp = powf(10.0f, -(float)(g[G_ATTEN] < 0 ? 0 : g[G_ATTEN]) * 0.4f / 200.0f) * 0.5f;
        pan = (float)g[G_PAN] / 500.0f;
        if (pan > 1) pan = 1;
        if (pan < -1) pan = -1;
        z->play.vol_l = (int32_t)(amp * sqrtf((1 - pan) / 2) * VOL_ONE * 1.4142f);
        z->play.vol_r = (int32_t)(amp * sqrtf((1 + pan) / 2) * VOL_ONE * 1.4142f);
        if (g[G_FC] < 13000) {
            float hz = 8.176f * powf(2.0f, (float)g[G_FC] / 1200.0f), f, qdb = (float)g[G_Q] / 10.0f;
            f = 2.0f * sinf(3.14159265f * hz / (float)FS_HZ);
            if (hz < 10000.0f) {
                z->play.f = (int32_t)(f * 16384.0f);
                if (z->play.f < 60) z->play.f = 60;
                if (z->play.f > 14000) z->play.f = 14000;
                z->play.q = (int32_t)(16384.0f * 1.414f / powf(10.0f, (qdb < 0 ? 0 : qdb > 18 ? 18 : qdb) / 20.0f));
                if (z->play.f > 9000 && z->play.q > 12000) z->play.q = 12000;       /* stays stable */
            }
        }
        {
            float atk = powf(2.0f, (float)g[G_ATK] / 1200.0f), hold = powf(2.0f, (float)g[G_HOLD] / 1200.0f);
            float bl = (float)AUDIO_BLOCK / (float)FS_HZ;
            z->play.atk = atk < 0.006f ? 0 : (int32_t)(65536.0f * bl / atk) + 1;
            z->play.hold = (uint16_t)(hold > 60.0f ? 15000 : hold / bl);
            z->play.dec = tc_blocks_decay(g[G_DEC]);
            z->play.rel = tc_blocks_decay(g[G_REL]);
            z->play.sustain = g[G_SUS] <= 0 ? 65536 : g[G_SUS] >= 1000 ? 0 : (int32_t)(65536.0f * powf(10.0f, -(float)g[G_SUS] / 200.0f));
        }
        the_instr.nz++;
    }
    for (i = 0; i < the_instr.nz; i++) the_instr.z[i].scale &= 0xFF;
    the_instr.samples = tot;
    strcpy(the_instr.name, sf_bank.p[preset].name);
    if (pr) pr(100);
    return the_instr.nz ? 0 : "NOTHING TO PLAY FROM C2 TO C6";
}

int instr_note(int key, int vel, play_t *out, int max)
{
    int i, n = 0;
    int32_t g = vel * vel * 2;                  /* 127 -> 32258                  */
    for (i = 0; i < the_instr.nz && n < max; i++) {
        const zone_t *z = &the_instr.z[i];
        int root = z->root_cents;
        if (key < z->klo || key > z->khi) continue;
        out[n] = z->play;
        /* scale tuning turns around the root key, not around key 0 */
        out[n].step = step_for(z->rate, z->scale == 100 ? key * 100 - root
                                                        : (key - z->root) * z->scale + z->root * 100 - root);
        out[n].vol_l = (out[n].vol_l * g) >> 15;
        out[n].vol_r = (out[n].vol_r * g) >> 15;
        eng_prepare(&out[n]);
        n++;
    }
    return n;
}
