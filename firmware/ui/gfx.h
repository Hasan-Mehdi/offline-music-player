/* RGB565 framebuffer drawing for the 320x240 H2 screen. Everything anti-aliased is
 * integer: geometry in Q4 (1/16 px), alpha 0..256. Shared by the PC host build and
 * the Rockbox plugin (which points px at rb->lcd_framebuffer). */
#ifndef CODA_GFX_H
#define CODA_GFX_H

#include <stdint.h>

#define LCD_W 320
#define LCD_H 240

typedef uint16_t px16;

typedef struct {
    px16 *px;
    int w, h, stride;
    int cx0, cy0, cx1, cy1;      /* clip rect, half-open */
} gfx;

#define C565(r, g, b) ((px16)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

static inline px16 blend565(px16 d, px16 s, int a)    /* a: 0..256 */
{
    if (a <= 0) return d;
    if (a >= 256) return s;
    int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31;
    int sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
    dr += ((sr - dr) * a + 128) >> 8;
    dg += ((sg - dg) * a + 128) >> 8;
    db += ((sb - db) * a + 128) >> 8;
    return (px16)((dr << 11) | (dg << 5) | db);
}

/* mix two colours (t 0..256 towards b) -- for faded text etc. */
static inline px16 mix565(px16 a, px16 b, int t) { return blend565(a, b, t); }

/* Text over text, found on the PC (firmware/host/coda_shots.c SHOTS_AUDIT): which string
 * inked each pixel of the screen; fills and pictures wipe it. NULL on the device, where it
 * costs one test per string and per fill. */
#define TA_MAX 4096
typedef struct {
    const px16 *fb;                          /* the screen; drawing elsewhere isn't watched */
    uint16_t own[LCD_W * LCD_H];             /* which string, 0 = none */
    char str[TA_MAX][48];
    uint16_t inked[TA_MAX];                  /* pixels each string inked (to see what's left of it) */
    px16 snap[LCD_W * LCD_H];                /* the screen before a symbol, to see what it drew */
    int n, cur;
    void (*hit)(const char *under, const char *over, int x, int y);
} text_audit;
extern text_audit *g_ta;
void ta_text(const gfx *g, const char *s);    /* a string starts */
void ta_ink(const gfx *g, int x, int y);      /* one of its pixels, inked */
void ta_wipe(const gfx *g, int x, int y, int w, int h);
void ta_snap(const gfx *g, int x, int y, int w, int h);                       /* before a shape */
void ta_shape(const gfx *g, int x, int y, int w, int h, const char *name);   /* after: what it changed */

void g_init(gfx *g, px16 *px, int w, int h, int stride);
void g_clip(gfx *g, int x0, int y0, int x1, int y1);
void g_noclip(gfx *g);

void g_fill(gfx *g, int x, int y, int w, int h, px16 c);
void g_fill_a(gfx *g, int x, int y, int w, int h, px16 c, int a);
/* 1:1 copy of an RGB565 image */
void g_blit(gfx *g, const px16 *src, int sw, int sh, int x, int y);
/* bilinear scale of a square-or-not RGB565 image into a dw x dh rect */
void g_blit_scaled(gfx *g, const px16 *src, int sw, int sh, int x, int y, int dw, int dh);
/* AA shapes. Centres/radii/vertices in Q4. */
void g_disc(gfx *g, int cx, int cy, int r, px16 c);
void g_ring(gfx *g, int cx, int cy, int r, int width, px16 c);   /* stroke centred on r */
void g_disc_tex(gfx *g, int cx, int cy, int r, const px16 *tex, int tw);
void g_convex(gfx *g, const int32_t *xy, int n, px16 c);         /* xy: n (x, y) pairs */
/* g_blit_scaled cut to a convex polygon (Q4), edges anti-aliased */
void g_blit_scaled_clip(gfx *g, const px16 *src, int sw, int sh, int x, int y, int dw, int dh,
                        const int32_t *xy, int n);

/* bilinear sample of an RGB565 texture; u, v in Q8 texel units, clamped */
px16 g_sample(const px16 *tex, int tw, int th, int32_t u, int32_t v);

#endif
