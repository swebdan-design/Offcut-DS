/*
 * OFFCUT DS -- by Synth Centric (from ETCH DS)
 * Two 16-bit bitmap screens, two proportional pixel fonts, warm paper.
 * The accent means "happening now" and is never used for text.
 */
#ifndef OFFCUT_GFX_H
#define OFFCUT_GFX_H
#include <nds.h>
#include <stdint.h>

#define C(r, g, b) ((uint16_t)(RGB15(r, g, b) | BIT(15)))
#define COL_BG     C(30, 30, 29)
#define COL_SURF   C(28, 28, 27)
#define COL_SURF2  C(26, 26, 25)
#define COL_SURF3  C(22, 22, 21)
#define COL_BORDER C(23, 23, 22)
#define COL_TEXT   C(2, 2, 2)
#define COL_TEXT2  C(13, 13, 12)
#define COL_TEXT3  C(20, 20, 19)
#define COL_NOTE   C(11, 11, 10)
#define COL_HOT    C(0, 0, 0)
#define COL_ACCENT C(30, 10, 4)
#define COL_TINT   C(31, 26, 22)

enum { F_SMALL, F_MAIN };
extern uint16_t *fb_top, *fb_bot;

void gfx_init(void);
void gfx_clear(uint16_t *fb, uint16_t c);
void gfx_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c);
void gfx_frame(uint16_t *fb, int x, int y, int w, int h, uint16_t c);
void gfx_rrect(uint16_t *fb, int x, int y, int w, int h, uint16_t c);
void gfx_rframe(uint16_t *fb, int x, int y, int w, int h, uint16_t c);
void gfx_hline(uint16_t *fb, int x, int y, int w, uint16_t c);
void gfx_vline(uint16_t *fb, int x, int y, int h, uint16_t c);
int  gfx_text_w(int font, const char *s);
int  gfx_text(uint16_t *fb, int x, int y, int font, uint16_t c, const char *s);
void gfx_text_c(uint16_t *fb, int cx, int y, int font, uint16_t c, const char *s);
void gfx_text_r(uint16_t *fb, int rx, int y, int font, uint16_t c, const char *s);
int  gfx_textf(uint16_t *fb, int x, int y, int font, uint16_t c, const char *fmt, ...);
int  gfx_text_scaled(uint16_t *fb, int x, int y, int font, int scale, uint16_t c, const char *s);
#define FONT_H(f) ((f) == F_SMALL ? 5 : 7)
#endif
