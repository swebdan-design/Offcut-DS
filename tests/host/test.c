/* OFFCUT DS -- host tests: WAV import, SoundFont loading, the render path. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "samples.h"
static int bad, all;
#define OK(c, ...) do { all++; if (!(c)) { bad++; printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static int16_t *mem;
static const uint32_t POOL = 7500000;
static int16_t L[AUDIO_BLOCK], R[AUDIO_BLOCK];

static void w32(FILE *f, uint32_t v) { fputc(v, f); fputc(v >> 8, f); fputc(v >> 16, f); fputc(v >> 24, f); }
static void w16(FILE *f, uint32_t v) { fputc(v, f); fputc(v >> 8, f); }
static void make_wav(const char *p, uint32_t rate, int ch, int bits, int fl, uint32_t n, float hz)
{
    FILE *f = fopen(p, "wb");
    uint32_t i, by = ch * bits / 8;
    int c;
    fwrite("RIFF", 1, 4, f); w32(f, 36 + n * by + 10); fwrite("WAVE", 1, 4, f);
    fwrite("LIST", 1, 4, f); w32(f, 1); fputc('x', f); fputc(0, f);          /* odd chunk + pad */
    fwrite("fmt ", 1, 4, f); w32(f, 16); w16(f, fl ? 3 : 1); w16(f, ch); w32(f, rate); w32(f, rate * by); w16(f, by); w16(f, bits);
    fwrite("data", 1, 4, f); w32(f, n * by);
    for (i = 0; i < n; i++) for (c = 0; c < ch; c++) {
        double v = 0.5 * sin(2 * M_PI * hz * i / rate);
        if (fl) { float x = (float)v; fwrite(&x, 4, 1, f); }
        else if (bits == 8) fputc((int)(v * 127 + 128), f);
        else { int32_t x = (int32_t)(v * 2147483000.0); int b; for (b = 4 - bits / 8; b < 4; b++) fputc(x >> (8 * b), f); }
    }
    fclose(f);
}
/* least-squares fit of a sine: returns noise-to-signal in dB, amplitude in *a */
static double fit(const int16_t *x, uint32_t n, double hz, double *amp)
{
    double sc = 0, ss = 0, e = 0, s = 0, a, b, fs = 16756991.0 / 512; uint32_t i;
    fs = FS_HZ;
    for (i = 0; i < n; i++) { sc += x[i] * cos(2 * M_PI * hz * i / fs); ss += x[i] * sin(2 * M_PI * hz * i / fs); }
    a = 2 * sc / n; b = 2 * ss / n;
    for (i = 0; i < n; i++) { double y = a * cos(2 * M_PI * hz * i / fs) + b * sin(2 * M_PI * hz * i / fs); e += (x[i] - y) * (x[i] - y); s += y * y; }
    *amp = sqrt(a * a + b * b);
    return 10 * log10(e / (s + 1e-9) + 1e-12);
}
static void wavs(void)
{
    static const struct { uint32_t r; int c, b, f; } t[] = { {44100,2,16,0},{44100,1,24,0},{48000,2,24,0},{48000,2,32,1},{96000,2,32,0},{22050,1,8,0},{16000,1,16,0},{32728,1,16,0} };
    unsigned i;
    for (i = 0; i < sizeof t / sizeof *t; i++) {
        double a, db; const char *e; uint32_t n = t[i].r * 2;
        make_wav("/tmp/offcut_t.wav", t[i].r, t[i].c, t[i].b, t[i].f, n, 1000);
        pool_init(mem, POOL);
        e = wav_load("/tmp/offcut_t.wav", "my loop.wav", 0);
        OK(!e, "%u: %s", t[i].r, e ? e : "");
        OK(abs((int)the_loop.len - (int)FS_HZ * 2) < 4, "len %u", the_loop.len);
        db = fit(pool + 2000, 30000, 1000, &a);
        OK(fabs(a - 16384) < 330, "%u/%d amp %.0f", t[i].r, t[i].b, a);
        OK(db < (t[i].b == 8 ? -35 : -55), "%u/%d noise %.1f dB", t[i].r, t[i].b, db);
        OK(!strcmp(the_loop.name, "MY LOOP"), "%s", the_loop.name);
    }
    /* above the new top frequency: must vanish, not fold back */
    make_wav("/tmp/offcut_t.wav", 44100, 1, 16, 0, 88200, 20500); pool_init(mem, POOL); wav_load("/tmp/offcut_t.wav", "a.wav", 0);
    { double p = 0; uint32_t i; for (i = 1000; i < 50000; i++) p += (double)pool[i] * pool[i]; p = 10 * log10(p / 49000 / (16384. * 16384 / 2)); OK(p < -40, "alias %.1f dB", p); }
    /* bigger than the pool */
    make_wav("/tmp/offcut_t.wav", 44100, 2, 16, 0, 44100 * 5, 500); pool_init(mem, FS_HZ * 2); mem[FS_HZ * 2] = 12345;
    OK(!wav_load("/tmp/offcut_t.wav", "a.wav", 0) && the_loop.cut && the_loop.len < FS_HZ * 2, "cut");
    OK(mem[FS_HZ * 2] == 12345, "wrote past the pool");
    /* damage: truncations and flipped bytes must never crash */
    { FILE *f = fopen("/tmp/offcut_t.wav", "rb"); static uint8_t b[4000]; int k; size_t n = fread(b, 1, sizeof b, f); fclose(f); srand(1); pool_init(mem, POOL);
      for (k = 0; k < 400; k++) { static uint8_t c[4000]; memcpy(c, b, n); int j; for (j = 0; j < 4; j++) c[rand() % 60] = rand(); f = fopen("/tmp/offcut_x.wav", "wb"); fwrite(c, 1, rand() % n, f); fclose(f); wav_load("/tmp/offcut_x.wav", "x.wav", 0); } all++; }
}
static void render(int blocks, int16_t *out)
{
    int i; for (i = 0; i < blocks; i++) { eng_render(L, R, 0); if (out) { memcpy(out, L, sizeof L); out += AUDIO_BLOCK; } }
}
static void bank(const char *path, int fuzz)
{
    const char *e; int i, ok = 0, loud = 0, tuned = 0, checked = 0; uint32_t mx = 0;
    static int16_t out[AUDIO_BLOCK * 256];
    pool_init(mem, POOL);
    e = sf2_open(path); OK(!e, "%s: %s", path, e ? e : ""); if (e) return;
    for (i = 0; i < sf_bank.n; i++) {
        int32_t c = sf2_cost(i); play_t p[8]; int n, k, pk = 0; uint32_t j;
        if (c < 0) continue;
        eng_kill_all(); render(2, 0);
        mem[POOL] = 777;
        e = sf2_load(i, 0); if (e) { OK(!strncmp(e, "TOO BIG", 7), "%s: %s", sf_bank.p[i].name, e); continue; }
        OK(mem[POOL] == 777, "%s wrote past the pool", sf_bank.p[i].name);
        OK(the_instr.samples >= (uint32_t)c, "cost");
        ok++; if (the_instr.samples > mx) mx = the_instr.samples;
        for (j = 0; j < (uint32_t)the_instr.nz; j++) {
            play_t *q = &the_instr.z[j].play;
            OK(q->data >= mem && q->data + q->end < mem + POOL, "range");
            OK(!q->loop_len || (q->loop_start + q->loop_len == q->end && q->loop_len <= q->end), "loop");
        }
        n = instr_note(69, 100, p, 8);
        for (k = 0; k < n; k++) eng_note_on(1, &p[k]);
        render(256, out);
        for (j = 0; j < AUDIO_BLOCK * 256; j++) if (abs(out[j]) > pk) pk = abs(out[j]);
        if (pk > 200) loud++;
        if (sf_bank.p[i].bank == 0 && sf_bank.p[i].prog < 6 && n) {
            /* autocorrelation pitch near A4 */
            double best = -1; int bl = 0; for (int lag = 60; lag < 90; lag++) { double s = 0; for (int q = 9000; q < 15000; q++) s += (double)out[q] * out[q + lag]; if (s > best) { best = s; bl = lag; } }
            checked++; if (abs(bl - 74) <= 1) tuned++; else printf("  pitch? %s lag %d\n", sf_bank.p[i].name, bl);
        }
        eng_note_off(1); render(4, 0);
    }
    printf("%-28s %d presets, %d loaded, %d audible, %d/%d in tune, biggest %.2f MB\n", strrchr(path, '/') + 1, sf_bank.n, ok, loud, tuned, checked, mx * 2 / 1048576.);
    OK(ok && loud >= ok * 85 / 100, "audible %d of %d", loud, ok); OK(tuned == checked, "tuned");
    if (fuzz) {
        FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); long n = ftell(f), k; rewind(f); uint8_t *b = malloc(n), *c = malloc(n); if (fread(b, 1, n, f) != (size_t)n) abort(); fclose(f); srand(2);
        for (k = 0; k < 150; k++) { memcpy(c, b, n); int j; for (j = 0; j < 40; j++) c[n - 1 - rand() % 3000] = rand(); f = fopen("/tmp/offcut_x.sf2", "wb"); fwrite(c, 1, k % 3 ? n : rand() % n, f); fclose(f);
            if (!sf2_open("/tmp/offcut_x.sf2")) for (j = 0; j < sf_bank.n && j < 6; j++) if (!sf2_load(j, 0)) { play_t p[8]; int m = instr_note(60, 90, p, 8); while (m--) eng_note_on(2, &p[m]); render(40, 0); eng_kill_all(); render(1, 0); } } all++;
        free(b); free(c);
    }
    sf2_close();
}
static void engine(void)
{
    static int16_t s[4000], out[AUDIO_BLOCK * 40]; int i, m = 0; play_t p; uint32_t mask[32] = { 0 };
    for (i = 0; i < 4000; i++) s[i] = 12000;
    eng_kill_all(); render(2, 0);
    memset(&p, 0, sizeof p); p.data = s; p.end = 3990; p.step = 65536; p.vol_l = p.vol_r = 32768; p.dec = p.rel = p.sustain = 65536; p.choke = 1; eng_prepare(&p);
    eng_pad[0] = p; eng_pad[1] = p; eng_pad[1].vol_l = eng_pad[1].vol_r = 0;
    eng_pad_on(0); eng_render(L, R, 0); OK(L[0] > 11900, "a hit starts at full level at once: %d", L[0]);
    eng_pad_on(1); eng_render(L, R, 0); for (i = 1; i < (int)AUDIO_BLOCK; i++) if (abs(L[i] - L[i - 1]) > m) m = abs(L[i] - L[i - 1]);
    OK(m < 200 && abs(L[127]) < 200, "choke is a fade: step %d end %d", m, L[127]);
    eng_render(L, R, 0); OK(L[5] == 0, "choked");
    /* buttons: a press is heard in the very next block, once */
    eng_kill_all(); render(1, 0); eng_keys_live = 1; eng_render(L, R, 1u << 6); OK(L[3] > 11000, "UP plays pad 1"); 
    eng_pad_hit[0] = 0; eng_render(L, R, 1u << 6); OK(!eng_pad_hit[0], "held is not a new hit"); eng_keys_live = 0;
    /* limiter: 24 loud voices never wrap */
    eng_stress(16, 8, 8, s, 3990); for (i = 0; i < NVOICE; i++) {} render(40, out); OK(eng_voices == 24, "24 voices, %u", eng_voices);
    { play_t h = p; h.choke = 0; h.loop_len = 3000; h.loop_start = 990; h.gated = 0; eng_kill_all(); for (i = 0; i < 16; i++) { eng_pad[i] = h; eng_pad_on(i); } render(40, out); m = 0; for (i = 2000; i < (int)AUDIO_BLOCK * 40; i++) if (out[i] < 20000) m++; OK(!m, "limiter holds: %d", m); }
    /* tuning */
    OK(step_for(FS_HZ, 1200) == 131072 && step_for(FS_HZ, -1200) == 32768, "octaves"); OK(abs((int)step_for(FS_HZ, 700) - 98193) < 2, "fifth");
    /* beat: 32 steps take 32 * 5708 samples */
    { int hits = 0; memset(eng_pad, 0, sizeof eng_pad); eng_pad[2] = p; for (i = 0; i < 32; i++) mask[i] = 4; eng_kill_all(); render(1, 0); eng_beat_pads(mask); eng_beat(1); for (i = 0; i < 32 * 5708 / 128; i++) { eng_render(L, R, 0); if (eng_pad_hit[2]) { hits++; eng_pad_hit[2] = 0; } } OK(hits == 32, "beat hits %d", hits);
      /* a press exactly when a beat is heard must read as on time */
      eng_keys_live = 1; eng_beat(0); render(1, 0); eng_beat(1); for (i = 0; i < 2 * (int)AUDIO_LEAD - 1; i++) { eng_render(L, R, i == (int)AUDIO_LEAD ? 1u : 0); if (i == (int)AUDIO_LEAD) OK(abs(eng_hit_err) <= 64, "on the beat: %d", eng_hit_err); }
      eng_keys_live = 0; eng_beat(0); render(1, 0); }
}
int main(int argc, char **argv)
{
    int i; mem = malloc((POOL + 16) * 2); eng_init(); engine(); wavs();
    for (i = 1; i < argc; i++) bank(argv[i], i == 1);
    printf("%d checks, %d failed\n", all, bad); return bad != 0;
}
