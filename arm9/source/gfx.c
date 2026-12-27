/*
 * OFFCUT DS -- by Synth Centric (from ETCH DS)
 * Drawing primitives and proportional text (see gfx.h).
 * VRAM: main engine (bottom, touch) bank A, sub engine (top) bank C; one
 * 256x192 16-bit bitmap each.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"

uint16_t *fb_top, *fb_bot;

extern const uint8_t font_small_w[64], font_small_rows[];
extern const uint8_t font_main_w[64], font_main_rows[];

void gfx_init(void)
{
    int id;
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    lcdMainOnBottom();
    id = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    fb_bot = bgGetGfxPtr(id);
    id = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    fb_top = bgGetGfxPtr(id);
    BG_PALETTE[0] = COL_BG;
    BG_PALETTE_SUB[0] = COL_BG;
    gfx_clear(fb_top, COL_BG);
    gfx_clear(fb_bot, COL_BG);
}

void gfx_clear(uint16_t *fb, uint16_t c)
{
    uint32_t i, v = c | ((uint32_t)c << 16), *p = (uint32_t *)fb;
    for (i = 0; i < 256 * 192 / 2; i++) p[i] = v;
}

static inline void plot(uint16_t *fb, int x, int y, uint16_t c)
{
    if ((unsigned)x < 256 && (unsigned)y < 192) fb[y * 256 + x] = c;
}

void gfx_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 256) w = 256 - x;
    if (y + h > 192) h = 192 - y;
    for (j = 0; j < h; j++) {
        uint16_t *p = fb + (y + j) * 256 + x;
        for (i = 0; i < w; i++) p[i] = c;
    }
}

void gfx_hline(uint16_t *fb, int x, int y, int w, uint16_t c) { gfx_rect(fb, x, y, w, 1, c); }
void gfx_vline(uint16_t *fb, int x, int y, int h, uint16_t c) { gfx_rect(fb, x, y, 1, h, c); }

void gfx_frame(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    gfx_hline(fb, x, y, w, c);
    gfx_hline(fb, x, y + h - 1, w, c);
    gfx_vline(fb, x, y, h, c);
    gfx_vline(fb, x + w - 1, y, h, c);
}

void gfx_rrect(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    if (w < 5 || h < 5) { gfx_rect(fb, x, y, w, h, c); return; }
    gfx_rect(fb, x + 2, y, w - 4, 1, c);
    gfx_rect(fb, x + 1, y + 1, w - 2, 1, c);
    gfx_rect(fb, x, y + 2, w, h - 4, c);
    gfx_rect(fb, x + 1, y + h - 2, w - 2, 1, c);
    gfx_rect(fb, x + 2, y + h - 1, w - 4, 1, c);
}

void gfx_rframe(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    gfx_hline(fb, x + 2, y, w - 4, c);
    gfx_hline(fb, x + 2, y + h - 1, w - 4, c);
    gfx_vline(fb, x, y + 2, h - 4, c);
    gfx_vline(fb, x + w - 1, y + 2, h - 4, c);
    plot(fb, x + 1, y + 1, c); plot(fb, x + w - 2, y + 1, c);
    plot(fb, x + 1, y + h - 2, c); plot(fb, x + w - 2, y + h - 2, c);
}

/* ---- text ------------------------------------------------------------------ */
static inline int glyph(int font, char ch, const uint8_t **rows)
{
    int i;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    if (ch < 32 || ch > 95) ch = '?';
    i = ch - 32;
    if (font == F_SMALL) { *rows = font_small_rows + i * 5; return font_small_w[i]; }
    *rows = font_main_rows + i * 7;
    return font_main_w[i];
}

int gfx_text_w(int font, const char *s)
{
    int w = 0;
    const uint8_t *r;
    for (; *s; s++) w += glyph(font, *s, &r) + 1;
    return w ? w - 1 : 0;
}

int gfx_text(uint16_t *fb, int x, int y, int font, uint16_t c, const char *s)
{
    int h = FONT_H(font);
    for (; *s; s++) {
        const uint8_t *rows;
        int w = glyph(font, *s, &rows), i, j;
        for (j = 0; j < h; j++)
            for (i = 0; i < w; i++)
                if (rows[j] & (0x80 >> i)) plot(fb, x + i, y + j, c);
        x += w + 1;
    }
    return x;
}

void gfx_text_c(uint16_t *fb, int cx, int y, int font, uint16_t c, const char *s)
{
    gfx_text(fb, cx - gfx_text_w(font, s) / 2, y, font, c, s);
}

void gfx_text_r(uint16_t *fb, int rx, int y, int font, uint16_t c, const char *s)
{
    gfx_text(fb, rx - gfx_text_w(font, s), y, font, c, s);
}

int gfx_textf(uint16_t *fb, int x, int y, int font, uint16_t c, const char *fmt, ...)
{
    char b[64];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    return gfx_text(fb, x, y, font, c, b);
}

int gfx_text_scaled(uint16_t *fb, int x, int y, int font, int scale, uint16_t c, const char *s)
{
    int h = FONT_H(font);
    for (; *s; s++) {
        const uint8_t *rows;
        int w = glyph(font, *s, &rows), i, j;
        for (j = 0; j < h; j++)
            for (i = 0; i < w; i++)
                if (rows[j] & (0x80 >> i)) gfx_rect(fb, x + i * scale, y + j * scale, scale, scale, c);
        x += (w + 1) * scale;
    }
    return x;
}
