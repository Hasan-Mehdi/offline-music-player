/* Theme "Sakurai" (the default): the record-shop poster -- paper, ink, Klein blue, red for
 * what's live -- set as menu A (docs/h2/menu, docs/h2/inner; firmware/tools/mock_menu.py and
 * mock_inner.py): tilted panels sized by use, each section keeping its panel's colour and
 * symbol as a tilted tab, a cursor slab with a hard shadow that slides, buttons with
 * symbols, panels for Library and Settings. Part of app.c (included once, after the views'
 * helpers): its functions are static and see the app's internals. */

#define PK 0.2f                                   /* the lean: x shifts 0.2 px per px up */
#define PQ(v) ((int32_t)lrintf((v) * 16.0f))

/* how each section looks: its panel's colours and symbol */
typedef struct { int sym; int bg, fg, acc, outlined; } pstyle;
enum { PC_PAPER, PC_INK, PC_BLUE, PC_RED, PC_NONE };

static px16 pcol(app *a, int c)
{
    const palette *p = P(a);
    return c == PC_INK ? p->ink : c == PC_BLUE ? p->blue : c == PC_RED ? p->red : c == PC_PAPER ? p->paper : 0;
}

static pstyle poster_style(int sec)
{
    static const pstyle S[SEC_COUNT] = {
        [SEC_WHEEL] = { SYM_WHEEL, PC_INK, PC_PAPER, PC_RED, 0 },
        [SEC_NOW] = { SYM_NOW, PC_RED, PC_PAPER, PC_NONE, 0 },
        [SEC_QUEUE] = { SYM_QUEUE, PC_PAPER, PC_INK, PC_RED, 1 },
        [SEC_EXPLORE] = { SYM_EXPLORE, PC_BLUE, PC_PAPER, PC_INK, 0 },
        [SEC_SEARCH] = { SYM_SEARCH, PC_INK, PC_PAPER, PC_NONE, 0 },
        [SEC_LIBRARY] = { SYM_LIBRARY, PC_PAPER, PC_INK, PC_BLUE, 1 },
        [SEC_LIKED] = { SYM_LIKED, PC_BLUE, PC_PAPER, PC_NONE, 0 },
        [SEC_SETTINGS] = { SYM_SETTINGS, PC_PAPER, PC_INK, PC_NONE, 1 },
        [SEC_SONGS] = { SYM_SONGS, PC_INK, PC_PAPER, PC_RED, 0 },
        [SEC_ARTISTS] = { SYM_ARTISTS, PC_BLUE, PC_PAPER, PC_NONE, 0 },
        [SEC_GENRES] = { SYM_GENRES, PC_PAPER, PC_INK, PC_BLUE, 1 },
        [SEC_OSTS] = { SYM_OSTS, PC_INK, PC_PAPER, PC_RED, 0 },
        [SEC_HISTORY] = { SYM_HISTORY, PC_PAPER, PC_INK, PC_BLUE, 1 },
        [SEC_BT] = { SYM_BT, PC_INK, PC_PAPER, PC_NONE, 0 },
        [SEC_CLOCK] = { SYM_CLOCK, PC_PAPER, PC_INK, PC_NONE, 1 },
        [SEC_SLEEP] = { SYM_SLEEP, PC_BLUE, PC_PAPER, PC_NONE, 0 },
        [SEC_SOUND] = { SYM_SOUND, PC_INK, PC_PAPER, PC_NONE, 0 },
        [SEC_SCREEN] = { SYM_SCREEN, PC_PAPER, PC_INK, PC_NONE, 1 },
        [SEC_THEME] = { SYM_THEME, PC_INK, PC_PAPER, PC_NONE, 0 },
        [SEC_WHEELSET] = { SYM_WHEEL, PC_PAPER, PC_INK, PC_RED, 1 },
        [SEC_PLAYBACK] = { SYM_PLAYBACK, PC_BLUE, PC_PAPER, PC_NONE, 0 },
        [SEC_GAMES] = { SYM_GAMES, PC_BLUE, PC_PAPER, PC_RED, 0 },
        [SEC_ORBIT] = { SYM_ORBIT, PC_INK, PC_PAPER, PC_RED, 0 },
        [SEC_FISH] = { SYM_FISH, PC_BLUE, PC_PAPER, PC_RED, 0 },
    };
    return sec >= 0 && sec < SEC_COUNT ? S[sec] : S[SEC_SETTINGS];
}

/* a parallelogram on the lean around y = 116, scaled by s about (cx, cy), in Q4 */
static void p_quad(float x0, float y0, float x1, float y1, float s, float cx, float cy, int32_t *xy)
{
    float p[8] = { x0 + (116 - y0) * PK, y0, x1 + (116 - y0) * PK, y0,
                   x1 + (116 - y1) * PK, y1, x0 + (116 - y1) * PK, y1 };
    for (int i = 0; i < 4; i++) {
        xy[2 * i] = PQ(cx + (p[2 * i] - cx) * s);
        xy[2 * i + 1] = PQ(cy + (p[2 * i + 1] - cy) * s);
    }
}

static void p_offset(int32_t *xy, int n, float dx, float dy)
{
    for (int i = 0; i < n; i++) { xy[2 * i] += PQ(dx); xy[2 * i + 1] += PQ(dy); }
}

/* a slab: a parallelogram leaning h*PK over its height, its own top-left at (x0, y) */
static void p_slab(gfx *g, float x0, float y, float x1, float h, px16 c, px16 shadow, float sh)
{
    float ln = h * PK;
    int32_t xy[8] = { PQ(x0 + ln), PQ(y), PQ(x1), PQ(y), PQ(x1 - ln), PQ(y + h), PQ(x0), PQ(y + h) };
    if (sh > 0) {
        int32_t s2[8];
        memcpy(s2, xy, sizeof s2);
        p_offset(s2, 4, sh, sh * .75f);
        g_convex(g, s2, 4, shadow);
    }
    g_convex(g, xy, 4, c);
}

/* the shadow colour under a popped panel: blue under ink, ink under everything else */
static px16 p_shadow(app *a, px16 bg) { return bg == P(a)->ink ? P(a)->blue : P(a)->ink; }

/* a screen print's tint: dots on the lean in a shade of the panel's own colour, biggest in
 * its lower right corner and gone a third of the way across (cells in layout px, scaled s
 * about cx, cy like the panel) */
static void p_halftone(gfx *g, float x0, float y0, float x1, float y1, float s, float cx, float cy, px16 c)
{
    const float step = 5.5f;
    float span = ((x1 > LCD_W + 10 ? LCD_W + 10 : x1) - x0 + y1 - y0) * .36f;
    float xr = x1 > LCD_W + 10 ? LCD_W + 10 : x1;           /* panels run off the right edge */
    for (int row = 0; y1 - 3 - row * step > y0 + 2; row++) {
        float y = y1 - 3 - row * step;
        for (float x = xr - 3 - (row & 1 ? step / 2 : 0); x > x0 + 2; x -= step) {
            float d = ((xr - x) + (y1 - y)) / span;
            if (d >= 1) break;
            float r = (1 - d) * 1.9f;
            if (r < .5f) continue;
            float lx = x + (116 - y) * PK;
            g_disc(g, PQ(cx + (lx - cx) * s), PQ(cy + (y - cy) * s), PQ(r * s), c);
        }
    }
}

/* ---- a panel of menu A (or of Library's / Settings' mosaics): unskewed cell, its section's
 * colours; pop 0..1 = how far it's come forward (scale k), shadow when picked */
typedef struct { float cx, cy, s; px16 bg, fg, acc; } ppanel;

static ppanel p_panel(app *a, gfx *g, float x0, float y0, float x1, float y1, int sec, float pop, float k)
{
    pstyle st = poster_style(sec);
    ppanel r;
    r.bg = pcol(a, st.bg);
    r.fg = pcol(a, st.fg);
    r.acc = st.acc == PC_NONE ? 0 : pcol(a, st.acc);
    float cx = (x0 + x1) / 2 + (116 - (y0 + y1) / 2) * PK, cy = (y0 + y1) / 2;
    r.cx = cx;
    r.cy = cy;
    r.s = 1 + k * pop;
    int32_t q[8];
    p_quad(x0, y0, x1, y1, r.s, cx, cy, q);
    if (pop > 0.01f) {
        int32_t sq[8];
        memcpy(sq, q, sizeof sq);
        float o = 5 * (pop > 1 ? 1 : pop);
        p_offset(sq, 4, o, o);
        g_convex(g, sq, 4, p_shadow(a, r.bg));
    }
    if (st.outlined) {
        g_convex(g, q, 4, P(a)->ink);
        int32_t in[8];
        p_quad(x0 + 2, y0 + 2, x1 - 2, y1 - 2, r.s, cx, cy, in);
        g_convex(g, in, 4, r.bg);
        p_halftone(g, x0 + 2, y0 + 2, x1 - 2, y1 - 2, r.s, cx, cy, mix565(r.bg, P(a)->ink, 34));
    } else {
        g_convex(g, q, 4, r.bg);
        p_halftone(g, x0, y0, x1, y1, r.s, cx, cy, mix565(r.bg, r.fg, 38));
    }
    return r;
}

/* a point of the panel's unscaled layout, where it lands once the panel has popped */
static float p_tx(const ppanel *r, float x) { return r->cx + (x - r->cx) * r->s; }
static float p_ty(const ppanel *r, float y) { return r->cy + (y - r->cy) * r->s; }
static float p_left(float x0, float y) { return x0 + (116 - y) * PK; }        /* the lean's left edge */
static float p_right(float x1, float y) { float v = x1 + (116 - y) * PK; return v < LCD_W ? v : LCD_W; }

/* ------------------------------------------------------------------ page, header, rows */
static void poster_page(app *a, gfx *g) { g_fill(g, 0, 0, LCD_W, LCD_H, P(a)->paper); }

/* the section's tab: its panel's colour and symbol, leaning, the rule under the page head */
static void poster_header(app *a, gfx *g, int sec, const char *title, const char *right)
{
    const palette *p = P(a);
    pstyle st = poster_style(sec);
    px16 bg = pcol(a, st.bg), fg = pcol(a, st.fg), acc = st.acc == PC_NONE ? 0 : pcol(a, st.acc);
    char t[TEXT_LINE_MAX];
    text_fit(F(a, F_POSTER18), title, 186, T_TRACK(-9), t, sizeof t);
    float x1 = 33 + text_w(F(a, F_POSTER18), t, T_TRACK(-9)) + 11;
    g_fill(g, 0, 29, LCD_W, 2, p->ink);
    int32_t q[8] = { PQ(-2), 0, PQ(x1 + 6), 0, PQ(x1), PQ(30), PQ(-8), PQ(30) };
    g_convex(g, q, 4, st.outlined ? p->ink : bg);
    if (st.outlined) {
        int32_t in[8] = { PQ(-2), PQ(2), PQ(x1 + 3.6f), PQ(2), PQ(x1 - 2), PQ(28), PQ(-8), PQ(28) };
        g_convex(g, in, 4, bg);
    }
    sym_draw(g, st.sym, 17, 15, 18, fg, bg, acc, 1);
    txt(a, g, F_POSTER18, 31, 23, t, fg, T_TRACK(-9));
    int bw = draw_battery(a, g, LCD_W - 8, 20);
    if (right) txt_right(a, g, F_MONO10, LCD_W - 8 - (bw ? bw + 10 : 0), 20, right, p->sub);
}

/* a list row's ground: the cursor is a leaning ink slab with the section's hard shadow,
 * sliding to the focus; the playing song sits on red; the rest have a hairline */
static row_ink poster_row(app *a, gfx *g, int y, int h, int state)
{
    const palette *p = P(a);
    row_ink k = { p->ink, p->sub, p->sub, p->blue, 0 };
    if (state & ROW_FOCUS) {
        float cy = cursor_y(a, y);
        px16 sec_bg = pcol(a, poster_style(view_sec(a)).bg);
        px16 slab = state & ROW_ADJ ? p->blue : p->ink;       /* being turned: Klein blue */
        int sv[2];
        cursor_clip(g, y, y + h + 4, sv);                 /* its shadow too */
        p_slab(g, 3, cy, LCD_W - 3, (float)h, slab, slab == p->blue || sec_bg == p->blue ? p->ink : p->blue, 4);
        cursor_unclip(g, sv);
        if (cy > y - 8 && cy < y + 8) {
            k.fg = p->paper; k.sub = p->strip_sub; k.note = p->paper; k.accent = p->paper; k.on = 1;
        } else g_fill(g, 0, y + h - 1, LCD_W, 1, p->rule);
        return k;
    }
    if (state & ROW_LIVE) {
        p_slab(g, 3, (float)y, LCD_W - 3, (float)h, p->red, 0, 0);
        k.fg = p->paper; k.sub = mix565(p->paper, p->red, 100); k.note = p->paper; k.accent = p->paper; k.on = 1;
        return k;
    }
    g_fill(g, 0, y + h - 1, LCD_W, 1, p->rule);
    if (state & ROW_DIM) k.fg = p->sub;
    return k;
}

static void poster_label(app *a, gfx *g, int x, int yb, const char *s, px16 c, int big, int maxw)
{
    txt_fit(a, g, big ? F_POSTER22 : F_POSTER15, x, yb, s, maxw, c, T_TRACK(big ? -6 : -3));
}

/* an action: a leaning button, its symbol, its name; picked = Klein blue on an ink shadow;
 * kind 1 = the quieter one (outlined) */
static void poster_button(app *a, gfx *g, int x, int y, int w, int h, int sym, const char *label, int foc, int kind)
{
    const palette *p = P(a);
    px16 bg = p->ink, fg = p->paper;
    float ln = h * PK;
    if (foc) { bg = p->blue; p_slab(g, (float)x, (float)y, (float)(x + w), (float)h, bg, p->ink, 4); }
    else {
        p_slab(g, (float)x, (float)y, (float)(x + w), (float)h, p->ink, 0, 0);
        if (kind) { bg = p->paper; fg = p->ink; p_slab(g, x + 2.4f, y + 2.0f, x + w - 2.0f, h - 4.0f, bg, 0, 0); }
    }
    float s = h * .56f;
    float u = foc && a->ui_view == a->view ? ez_seg((float)(a->now_ms - a->ui_t0), 40, 540) : 1;
    sym_draw(g, sym, x + ln / 2 + 8 + s / 2, y + h / 2.0f, s, fg, bg, 0, u);
    txt(a, g, F_POSTER15, (int)(x + ln / 2 + 16 + s), y + h / 2 + 6, label, fg, T_TRACK(-5));
}

/* ------------------------------------------------------------------ home: menu A */
typedef struct { float x0, y0, x1, y1, k; int size; } pcell;      /* size: 3 Wheel, 4 Now, 1 mid, 0 small */
static const pcell PA_CELL[8] = {        /* by menu item: Wheel, Now, Queue, Explore, Search, Library, Liked, Settings */
    { -40, 25, 98, 210, .035f, 3 }, { 103, 25, 350, 104, .04f, 4 }, { 103, 161, 154, 210, .09f, 0 },
    { 103, 109, 222, 156, .08f, 1 }, { 159, 161, 210, 210, .09f, 0 }, { 227, 109, 350, 156, .08f, 1 },
    { 215, 161, 266, 210, .09f, 0 }, { 271, 161, 350, 210, .09f, 0 },
};
/* the wheel takes the focus round the panels clockwise, each step to a neighbour: the
 * Wheel, Now playing over the top, down to Library, Settings, back along the bottom,
 * Queue, up to Explore, then the Bluetooth tags on the masthead (right to left) and
 * down to the Wheel again */
static const uint8_t PA_ORDER[8] = { 0, 1, 5, 7, 6, 4, 2, 3 };

/* the Wheel's panel: the Wheel itself -- your Listen again, newest first from the top, as the
 * slices of a disc, a paper label in the middle with the red dot; picked, it turns a slice */
static void pa_wheel(app *a, gfx *g, const ppanel *r, float u)
{
    const palette *p = P(a);
    int n = a->n_pool < 8 ? a->n_pool : 8;
    float cx = p_tx(r, 46), cy = p_ty(r, 100), R = 57 * r->s;
    if (n < 3) { sym_draw(g, SYM_WHEEL, cx, cy, 116 * r->s, r->fg, r->bg, p->red, u); return; }
    float step = 6.2832f / n, rot = -1.5708f - step / 2 - step * (1 - ez_out(u));
    for (int i = 0; i < n; i++) {
        float a0 = rot + i * step, am = a0 + step / 2;
        float ox = cx + cosf(am) * 1.7f * r->s, oy = cy + sinf(am) * 1.7f * r->s;   /* the ink between slices */
        int32_t q[14];
        q[0] = PQ(ox); q[1] = PQ(oy);
        for (int k = 0; k <= 5; k++) {
            float aa = a0 + step * k / 5;
            q[2 + 2 * k] = PQ(ox + cosf(aa) * R);
            q[3 + 2 * k] = PQ(oy + sinf(aa) * R);
        }
        uint32_t song = brain_wheel_song(a->pool[i]);
        const px16 *tx = song != LIB_NONE ? tex_get(a, song, ART_M) : NULL;
        float S = R * 1.1f;
        if (tx) g_blit_scaled_clip(g, tx, art_px[ART_M], art_px[ART_M], (int)(cx + cosf(am) * R * .55f - S / 2),
                                   (int)(cy + sinf(am) * R * .55f - S / 2), (int)S, (int)S, q, 7);
        else g_convex(g, q, 7, mix565(r->bg, r->fg, 60));
    }
    g_disc(g, PQ(cx), PQ(cy), PQ(R * .31f), r->bg);
    g_disc(g, PQ(cx), PQ(cy), PQ(R * .27f), r->fg);
    g_disc(g, PQ(cx), PQ(cy), PQ(R * .075f), p->red);
}

/* covers butted edge to edge in a row, cut to the panel (its quad q) */
static void pa_covers(app *a, gfx *g, const uint32_t *v, int n, float x, float y, float s, const int32_t *q)
{
    for (int i = 0; i < n; i++) {
        const px16 *t = tex_get(a, v[i], ART_S);
        if (t) g_blit_scaled_clip(g, t, art_px[ART_S], art_px[ART_S], (int)(x + i * s), (int)y, (int)s + 1, (int)s, q, 4);
    }
}

/* a few fresh finds for Explore's panel: the shelf's, once Explore has been open; till then
 * the first unheard ones in its crate */
static int pa_fresh(app *a, uint32_t *out, int n)
{
    if (a->shelf_n[0] >= n) { memcpy(out, a->shelf[0], sizeof(uint32_t) * (size_t)n); return n; }
    const crates *c = &a->cr[CK_EXPLORE];
    if (!c->n) return 0;
    uint32_t pool[64];
    int m = crate_members(c, 0, 0, pool, 64), k = 0;
    for (int i = 0; i < m && k < n; i++)
        if (!brain_play_count(pool[i]) && !brain_disliked(pool[i])) out[k++] = pool[i];
    return k;
}

/* a panel's contents at its pop; u runs its symbol's flourish */
static void pa_contents(app *a, gfx *g, int item, const ppanel *r, float u)
{
    const pcell *c = &PA_CELL[item];
    const palette *p = P(a);
    pstyle st = poster_style(item);
    if (c->size == 3) {                                   /* the Wheel: the Wheel */
        pa_wheel(a, g, r, u);
        txt(a, g, F_MONO10, (int)p_tx(r, 10), (int)p_ty(r, 181), "listen again", p->strip_sub, 0);
        txt(a, g, F_POSTER22, (int)p_tx(r, 9), (int)p_ty(r, 202), "Wheel", r->fg, T_TRACK(-11));
    } else if (c->size == 4) {                            /* Now playing: the cover, the song, how far */
        int32_t q[8];
        p_quad(206, c->y0, c->x1, c->y1, r->s, r->cx, r->cy, q);
        if (a->cur_valid) {
            const px16 *t = tex_get(a, a->cur, ART_M);
            if (t) g_blit_scaled_clip(g, t, art_px[ART_M], art_px[ART_M], (int)p_tx(r, 222), (int)p_ty(r, 18),
                                      (int)(98 * r->s), (int)(98 * r->s), q, 4);
        }
        float lx = p_left(c->x0, 40) + 7;
        const lib_track *t = a->cur_valid ? lib_get(a->L, a->cur) : NULL;
        /* the tag: playing, or paused */
        const char *tag = !t ? "Now playing" : a->ps.playing ? "playing" : "paused";
        int tw = pf_width(&PF_POSTER11, tag, 1);
        p_slab(g, p_tx(r, lx - 2), p_ty(r, 31), p_tx(r, lx + tw + 22), 14 * r->s, r->fg, 0, 0);
        sym_draw(g, a->ps.playing || !t ? SYM_NOW : SYM_PAUSE, p_tx(r, lx + 9), p_ty(r, 38), 9 * r->s, r->bg, r->fg, 0, 1);
        pf_text(g, &PF_POSTER11, (int)p_tx(r, lx + 17), (int)p_ty(r, 42), tag, r->bg, 1);
        if (t) {
            static const int fonts[3] = { F_POSTER15, F_BOLD11, F_BODY10 }, maxl[3] = { 2, 3, 3 };
            char lines[3][TEXT_LINE_MAX];
            int nl, f = fit_wrap(a, fonts, maxl, 3, t->title, 94, lines, &nl);
            int lh = f == F_POSTER15 ? 15 : f == F_BOLD11 ? 12 : 11;
            for (int i = 0; i < nl; i++) {
                float y = 60 + lh * i;
                txt(a, g, f, (int)p_tx(r, p_left(c->x0, y) + 7), (int)p_ty(r, y), lines[i], r->fg,
                    f == F_POSTER15 ? T_TRACK(-5) : 0);
            }
            txt_fit(a, g, F_BODY10, (int)p_tx(r, p_left(c->x0, 96) + 7), (int)p_ty(r, 96), t->artist, 92,
                    mix565(r->bg, p->paper, 196), 0);
        } else txt(a, g, F_BODY10, (int)p_tx(r, lx), (int)p_ty(r, 64), "Spin the wheel.", mix565(r->bg, p->paper, 200), 0);
    } else if (c->size == 1) {                            /* Explore: fresh finds along its top; Library */
        txt(a, g, F_POSTER15, (int)p_tx(r, p_left(c->x0, 150) + 6), (int)p_ty(r, 150), menu_items[item], r->fg, T_TRACK(-6));
        uint32_t v[5];
        int n = item == 3 ? pa_fresh(a, v, 5) : 0;
        if (n >= 4) {
            int32_t q[8];
            p_quad(c->x0, c->y0 + 2, c->x1, c->y0 + 28, r->s, r->cx, r->cy, q);
            float s = 26 * r->s;
            pa_covers(a, g, v, n, p_tx(r, p_left(c->x0, c->y0 + 15) - 4), p_ty(r, c->y0 + 2), s, q);
        } else {
            float rx = p_right(c->x1, 125) - 22;
            sym_draw(g, st.sym, p_tx(r, rx), p_ty(r, 128), 28 * r->s, r->fg, r->bg, r->acc, u);
        }
    } else {                                              /* the small four */
        float ym = c->y0 + 19, mid = (p_left(c->x0, ym) + p_right(c->x1, ym)) / 2;
        sym_draw(g, st.sym, p_tx(r, mid), p_ty(r, ym), 21 * r->s, r->fg, r->bg, r->acc, u);
        float yl = c->y0 + 41, ml = (p_left(c->x0, yl) + p_right(c->x1, yl)) / 2;
        int w = pf_width(&PF_POSTER11, menu_items[item], 1);
        pf_text(g, &PF_POSTER11, (int)(p_tx(r, ml) - w / 2.0f), (int)p_ty(r, yl), menu_items[item], r->fg, 1);
    }
}

/* the masthead's Bluetooth tags, from x: one per paired device (or one to pair some), a
 * leaning tag with what it is; its colour says how it is (ink: connected, red: playing
 * through it, outlined: there, not connected; grey: Bluetooth's off). Picked, it's Klein
 * blue on a hard shadow and opens out to the device's name and what Play does */
static void pa_tags(app *a, gfx *g, float x, int cur, float t)
{
    const palette *p = P(a);
    int nr = rack_n(a);
    for (int k = 0; k < nr; k++) {
        int st = rack_state(a, k), foc = cur == N_MENU + k;
        char nm[48];
        rack_name(a, k, nm, sizeof nm);
        int kind = st == RK_PAIR ? RI_PAIR : rack_kind(nm);
        int sym = kind == RI_BUDS ? SYM_BUDS : kind == RI_CAR ? SYM_CAR : kind == RI_PAIR ? SYM_BT : SYM_PHONES;
        float w = 28, h = 15, y = 4;
        const char *verb = rack_verb(a, k);
        if (foc) {                                       /* clear of the battery and the tags after it */
            float e = ez_out(ez_seg(t, 0, 200)), room = LCD_W - 66 - x - 33 * (nr - 1 - k) - w;
            float wn = 6 + text_w(F(a, F_BOLD11), nm, 0), wv = 7 + text_w(F(a, F_MONO10), verb, 0);
            if (wn + wv > room) verb = "";               /* no room for what Play does: the name alone */
            float add = wn + (verb[0] ? wv : 0) + 4;
            w += e * (add < room ? add : room);
        }
        px16 bg = p->paper, fg = p->ink, edge = p->ink;
        if (foc) { bg = p->blue; fg = p->paper; }
        else if (st == RK_PLAYING) { bg = p->red; fg = p->paper; }
        else if (st == RK_ON) { bg = p->ink; fg = p->paper; }
        else if (st == RK_OFF) { edge = p->rule; fg = p->sub; }
        else if (st == RK_CONNECTING && (a->now_ms / 400) % 2) { bg = p->ink; fg = p->paper; }
        if (foc) p_slab(g, x, y, x + w, h, bg, p->ink, 3);
        else {
            p_slab(g, x, y, x + w, h, edge, 0, 0);
            if (bg != edge) p_slab(g, x + 1.6f, y + 1.4f, x + w - 1.6f, h - 2.8f, bg, 0, 0);
        }
        sym_draw(g, sym, x + h * PK / 2 + 13, y + h / 2, 11, fg, bg, 0, 1);
        if (foc && w > 60) {
            g_clip(g, (int)x, 0, (int)(x + w - 4), 24);
            int nw = txt(a, g, F_BOLD11, (int)x + 25, (int)y + 11, nm, fg, 0);
            if (verb[0]) txt(a, g, F_MONO10, (int)x + 25 + nw + 7, (int)y + 11, verb, mix565(fg, bg, 90), 0);
            g_noclip(g);
        }
        x += w + 5;
    }
}

static void poster_home(app *a, gfx *g)
{
    const palette *p = P(a);
    int w = txt(a, g, F_POSTER15, 8, 17, "Coda", p->ink, T_TRACK(-7));
    g_fill(g, 8 + w + 2, 12, 5, 5, p->red);
    draw_battery(a, g, LCD_W - 8, 16);
    int npos = N_MENU + rack_n(a);
    int sel = fx_clamp(a->ls[V_MENU].sel, 0, npos - 1), cur = menu_item_at(a, sel);
    float t = a->ui_view == V_MENU ? (float)(a->now_ms - a->ui_t0) : 1e6f;
    int prev = a->ui_view == V_MENU && a->ui_prev >= 0 && a->ui_prev < npos && t < 150 ? menu_item_at(a, a->ui_prev) : -1;
    if (prev == cur) prev = -1;
    pa_tags(a, g, 8 + w + 18, cur, t);
    for (int pass = 0; pass < 3; pass++)
        for (int i = 0; i < 8; i++) {
            if ((pass == 0 && (i == cur || i == prev)) || (pass == 1 && i != prev) || (pass == 2 && i != cur)) continue;
            const pcell *c = &PA_CELL[i];
            float pop = i == cur ? ez_back(ez_seg(t, 0, 220), 2.2f) : i == prev ? 1 - ez_out(ez_seg(t, 0, 150)) : 0;
            ppanel r = p_panel(a, g, c->x0, c->y0, c->x1, c->y1, i, pop, c->k);
            pa_contents(a, g, i, &r, i == cur ? ez_seg(t, 60, 560) : 1);
        }
    draw_nowbar(a, g);
}

/* ------------------------------------------------------------------ mosaics: Library, Settings */
/* the newest of your history: songs, and the first song of each of the last few artists */
static int pm_recent(app *a, uint32_t *songs, int ns, uint32_t *arts, int na, int *got_a)
{
    static uint32_t h[64];
    int n = brain_history(h, 64), k = 0, ka = 0;
    for (int i = 0; i < n && k < ns; i++) songs[k++] = h[i];
    for (int i = 0; i < n && ka < na; i++) {
        const lib_track *t = lib_get(a->L, h[i]);
        if (!t) continue;
        int seen = 0;
        for (int j = 0; j < ka && !seen; j++) {
            const lib_track *u = lib_get(a->L, arts[j]);
            seen = u && !strcmp(u->artist, t->artist);
        }
        if (!seen) arts[ka++] = h[i];
    }
    *got_a = ka;
    return k;
}

static void poster_mosaic(app *a, gfx *g, const mtile *tl, int n, int sel)
{
    const palette *p = P(a);
    float t = a->ui_view == a->view ? (float)(a->now_ms - a->ui_t0) : 1e6f;
    int prev = a->ui_view == a->view && t < 150 ? a->ui_prev : -1;
    if (prev == sel) prev = -1;
    uint32_t songs[9], arts[3], ost = LIB_NONE;
    int nsongs = 0, narts = 0;
    if (a->view == V_LIBRARY) {                           /* Library's panels carry your music */
        nsongs = pm_recent(a, songs, 9, arts, 3, &narts);
        if (a->cr[CK_OST].n) crate_members(&a->cr[CK_OST], 0, 0, &ost, 1);
    }
    for (int pass = 0; pass < 3; pass++)
        for (int i = 0; i < n; i++) {
            if ((pass == 0 && (i == sel || i == prev)) || (pass == 1 && i != prev) || (pass == 2 && i != sel)) continue;
            const mtile *m = &tl[i];
            float k = m->size == 2 ? .035f : .06f;
            float pop = i == sel ? ez_back(ez_seg(t, 0, 220), 2.2f) : i == prev ? 1 - ez_out(ez_seg(t, 0, 150)) : 0;
            ppanel r = p_panel(a, g, m->x0, m->y0, m->x1, m->y1, m->sec, pop, k);
            pstyle st = poster_style(m->sec);
            float u = i == sel ? ez_seg(t, 60, 560) : 1;
            px16 subc = mix565(r.fg, r.bg, 100);
            int32_t q[8];
            p_quad(m->x0 + (st.outlined ? 2 : 0), m->y0 + (st.outlined ? 2 : 0), m->x1 - (st.outlined ? 2 : 0),
                   m->y1 - (st.outlined ? 2 : 0), r.s, r.cx, r.cy, q);
            if (m->size == 2) {
                float l = p_left(m->x0, m->y1 - 12) + 6;
                if (l < 10) l = 10;
                if (m->sec == SEC_SONGS && nsongs >= 9) {         /* your latest songs, butted three by three */
                    for (int j = 0; j < 9; j++) {
                        const px16 *tx = tex_get(a, songs[j], ART_S);
                        float cs = 41, x = 0 + (j % 3) * cs, y = m->y0 + 4 + (j / 3) * cs;
                        x += (116 - (y + cs / 2)) * PK - 4;
                        if (tx) g_blit_scaled_clip(g, tx, art_px[ART_S], art_px[ART_S], (int)p_tx(&r, x), (int)p_ty(&r, y),
                                                   (int)(cs * r.s) + 1, (int)(cs * r.s) + 1, q, 4);
                    }
                } else if (m->sec == SEC_ARTISTS && narts >= 3) { /* the last three artists, round */
                    for (int j = narts - 1; j >= 0; j--) {
                        const px16 *tx = tex_get(a, arts[j], ART_M);
                        float x = LCD_W - 34 - j * 38, y = m->y0 + 33;      /* the newest on top, right */
                        g_disc(g, PQ(p_tx(&r, x)), PQ(p_ty(&r, y)), PQ(27 * r.s), r.bg);
                        if (tx) g_disc_tex(g, PQ(p_tx(&r, x)), PQ(p_ty(&r, y)), PQ(24 * r.s), tx, art_px[ART_M]);
                    }
                } else
                {                                                /* the symbol, clear of the value on its left */
                    float ss = (m->y1 - m->y0) * .5f, sx = (l + p_right(m->x1, m->y0 + 40)) / 2 + 4;
                    if (m->x1 > LCD_W) sx = LCD_W - ss / 2 - 16;
                    sym_draw(g, st.sym, p_tx(&r, sx), p_ty(&r, m->y0 + (m->y1 - m->y0) * .42f), ss * r.s, r.fg, r.bg,
                             r.acc ? r.acc : p->red, u);
                }
                if (m->value) txt(a, g, F_MONO10, (int)p_tx(&r, l + 1), (int)p_ty(&r, m->y1 - 34), m->value, subc, 0);
                txt(a, g, F_POSTER22, (int)p_tx(&r, l), (int)p_ty(&r, m->y1 - 11), m->label, r.fg, T_TRACK(-11));
            } else {
                float yb = m->y1 - 8, l = p_left(m->x0, yb) + 6 + (st.outlined ? 2 : 0), rx = p_right(m->x1, m->y0 + 14);
                if (l < 9) l = 9;
                int f = text_w(F(a, F_POSTER15), m->label, T_TRACK(-6)) < rx - l - 6 ? F_POSTER15 : -1;
                if (f >= 0) txt(a, g, f, (int)p_tx(&r, l), (int)p_ty(&r, yb), m->label, r.fg, T_TRACK(-6));
                else pf_text(g, &PF_POSTER11, (int)p_tx(&r, l), (int)p_ty(&r, yb), m->label, r.fg, 1);
                float s = (m->y1 - m->y0) > 50 ? 30 : 20;
                uint32_t pic = m->sec == SEC_HISTORY && nsongs ? songs[0] : m->sec == SEC_OSTS ? ost : LIB_NONE;
                const px16 *tx = pic != LIB_NONE ? tex_get(a, pic, ART_S) : NULL;
                if (m->value) txt_fit(a, g, F_MONO10, (int)p_tx(&r, l), (int)p_ty(&r, yb - 16), m->value,
                                      (int)(rx - l - (tx ? 44 : 26)), subc, 0);
                if (tx) {                                     /* the last song you played; a soundtrack */
                    float cs = (m->y1 - m->y0) > 50 ? 30 : 23, x = p_right(m->x1, m->y0 + 4) - cs - 8;
                    if (x + cs > LCD_W - 6) x = LCD_W - 6 - cs;
                    g_blit_scaled_clip(g, tx, art_px[ART_S], art_px[ART_S], (int)p_tx(&r, x), (int)p_ty(&r, m->y0 + 4),
                                       (int)(cs * r.s), (int)(cs * r.s), q, 4);
                } else
                    sym_draw(g, st.sym, p_tx(&r, rx - s / 2 - 6), p_ty(&r, m->y0 + s / 2 + 6), s * r.s, r.fg, r.bg, r.acc, u);
            }
        }
    draw_nowbar(a, g);
}

/* ------------------------------------------------------------------ Explore: shelves */
static void poster_shelf(app *a, gfx *g, int y0, int h, const char *name, const char *sub, const char *count,
                         const uint32_t *items, int n, int foc)
{
    const palette *p = P(a);
    int nw = text_w(F(a, F_POSTER18), name, T_TRACK(-8));
    if (foc) p_slab(g, 3, (float)(y0 + 2), (float)(22 + nw + 8), 24, p->blue, p->ink, 3);
    txt(a, g, F_POSTER18, 12, y0 + 20, name, foc ? p->paper : p->ink, T_TRACK(-8));
    txt_right(a, g, F_MONO10, LCD_W - 12, y0 + 18, count, p->sub);
    txt_fit(a, g, F_BODY10, 12, y0 + 38, sub, LCD_W - 24, p->sub, 0);
    /* the covers, butted edge to edge, the row cut on the lean */
    float ry = y0 + 44, rh = h - 48, ln = rh * PK;
    int32_t q[8] = { PQ(ln), PQ(ry), PQ(LCD_W), PQ(ry), PQ(LCD_W - ln), PQ(ry + rh), 0, PQ(ry + rh) };
    if (foc) {
        int32_t s2[8];
        memcpy(s2, q, sizeof s2);
        p_offset(s2, 4, 4, 3);
        g_convex(g, s2, 4, p->ink);
    }
    int px = (int)rh;
    for (int i = 0; i * px - 6 < LCD_W && i < n; i++) {
        const px16 *t = tex_get(a, items[i], ART_S);
        if (t) g_blit_scaled_clip(g, t, art_px[ART_S], art_px[ART_S], i * px - 6, (int)ry, px, px, q, 4);
    }
}

/* ------------------------------------------------------------------ Search: the letter keys */
static void poster_key(app *a, gfx *g, int x, int y, int w, int h, const char *label, int special, int foc, int dist)
{
    const palette *p = P(a);
    px16 face = foc ? p->blue : p->paper, ink = foc ? p->paper : mix565(p->ink, p->paper, dist * 40);
    if (foc) p_slab(g, x + 2.0f, y + 2.0f, x + w + 2.0f, (float)h, face, 0, 0);
    else {
        p_slab(g, x + 2.0f, y + 2.0f, x + w + 2.0f, (float)h, mix565(p->ink, p->paper, dist * 40), 0, 0);
        p_slab(g, (float)x, (float)y, (float)(x + w), (float)h, mix565(p->ink, p->paper, dist * 40), 0, 0);
        p_slab(g, x + 1.5f, y + 1.5f, x + w - 1.5f, h - 3.0f, face, 0, 0);
    }
    int o = foc ? 2 : 0;
    if (label && label[0]) txt_center(a, g, F_POSTER18, x + w / 2 + o, y + h / 2 + 7 + o, label, w, ink, 0);
    else if (special == 1) g_fill(g, x + w / 2 - 6 + o, y + h / 2 + 3 + o, 12, 3, ink);           /* space */
    else if (special == 2) sym_draw(g, SYM_PREV, x + w / 2.0f + o, y + h / 2.0f + o, h * .45f, ink, face, 0, 1);
    else sym_draw(g, SYM_NOW, x + w / 2.0f + o, y + h / 2.0f + o, h * .45f, foc ? ink : p->blue, face, 0, 1);
}

/* ------------------------------------------------------------------ Now playing */
/* a tag along the page: a leaning slab, ink-outlined paper (or filled: liked is red) */
static void pn_tag(app *a, gfx *g, float *x, float y, float x1, const char *s, int sym, px16 fill)
{
    const palette *p = P(a);
    float w = text_w(F(a, F_BODY10), s, 0) + (sym >= 0 ? 26 : 14), h = 16;
    if (*x + w > x1) return;                              /* no room left on the row */
    px16 fg = fill ? p->paper : p->ink;
    p_slab(g, *x, y, *x + w, h, p->ink, 0, 0);
    if (!fill) p_slab(g, *x + 1.6f, y + 1.4f, *x + w - 1.6f, h - 2.8f, p->paper, 0, 0);
    else if (fill != p->ink) p_slab(g, *x, y, *x + w, h, fill, 0, 0);
    float tx = *x + 7 + h * PK / 2;
    if (sym >= 0) { sym_draw(g, sym, tx + 4, y + h / 2, 10, fg, fill ? fill : p->paper, 0, 1); tx += 12; }
    txt(a, g, F_BODY10, (int)tx, (int)y + 12, s, fg, 0);
    *x += w + 4;
}

/* the cover cut on the lean, a red "playing" tag, the title in poster caps -- all of it, in
 * the biggest size it fits whole -- the artist, why it's on; what you know about it as
 * tags (liked, how often you've played it, its tempo); under it a chunky slanted progress
 * slab, the time big, what's next on its own card with its artist */
static int poster_now(app *a, gfx *g)
{
    const palette *p = P(a);
    if (!a->cur_valid) return 0;                          /* the shared "nothing yet" */
    const lib_track *t = lib_get(a->L, a->cur);
    const int A = 168, x0 = A + 8, x1 = LCD_W - 8;
    const px16 *tex = tex_get(a, a->cur, ART_L);
    int32_t q[8] = { 0, 0, PQ(172), 0, PQ(158), PQ(A), 0, PQ(A) };
    if (tex) g_blit_scaled_clip(g, tex, art_px[ART_L], art_px[ART_L], 0, 0, A, A, q, 4);
    else g_convex(g, q, 4, p->wash);
    /* the tag: red while playing, outlined when paused */
    int pw = pf_width(&PF_POSTER11, a->ps.playing ? "playing" : "paused", 1) + 30;
    if (a->ps.playing) p_slab(g, (float)x0, 9, (float)(x0 + pw), 17, p->red, 0, 0);
    else { p_slab(g, (float)x0, 9, (float)(x0 + pw), 17, p->ink, 0, 0); p_slab(g, x0 + 1.5f, 10.5f, x0 + pw - 1.5f, 14, p->paper, 0, 0); }
    px16 tg = a->ps.playing ? p->paper : p->ink;
    sym_draw(g, a->ps.playing ? SYM_NOW : SYM_PAUSE, x0 + 13.0f, 17.5f, 10, tg, a->ps.playing ? p->red : p->paper, 0, 1);
    pf_text(g, &PF_POSTER11, x0 + 22, 22, a->ps.playing ? "playing" : "paused", tg, 1);
    draw_battery(a, g, x1, 21);
    int y = 46;
    if (t) {
        static const int fonts[3] = { F_POSTER18, F_POSTER15, F_BOLD11 }, maxl[3] = { 3, 4, 5 };
        char up[TEXT_LINE_MAX * 2], lines[5][TEXT_LINE_MAX];
        utf8_upper(t->title, up, sizeof up);
        int nl, f = fit_wrap(a, fonts, maxl, 3, up, x1 - x0 - 8, lines, &nl);
        int lh = f == F_POSTER18 ? 18 : f == F_POSTER15 ? 15 : 13;
        y += f == F_POSTER18 ? 0 : -3;
        for (int i = 0; i < nl; i++)                       /* stacked on the lean, like the cover's edge */
            txt(a, g, f, x0 + 4 - (lh * i) / 9, y + i * lh, lines[i], p->ink, f == F_BOLD11 ? 0 : T_TRACK(-4));
        y += (nl - 1) * lh + 17;
        char al[2][TEXT_LINE_MAX];
        int na = text_wrap(F(a, F_SEMI12), t->artist, x1 - x0 - 4, 2, 0, al);
        for (int i = 0; i < na; i++) txt(a, g, F_SEMI12, x0 + 4, y + 14 * i, al[i], p->blue, 0);
        y += 14 * (na - 1);
    }
    if (a->why[0] && y < 128) {                           /* why it's on: its first reason */
        char why[sizeof a->why], wl[2][TEXT_LINE_MAX];
        snprintf(why, sizeof why, "%s", a->why);
        char *cm = strstr(why, ", ");
        if (cm) *cm = 0;
        if (why[0] >= 'a' && why[0] <= 'z') why[0] = (char)(why[0] - 'a' + 'A');
        int nw = text_wrap(F(a, F_BODY10), why, x1 - x0 - 4, y < 112 ? 2 : 1, 0, wl);
        for (int i = 0; i < nw; i++) txt(a, g, F_BODY10, x0 + 4, y + 17 + i * 12, wl[i], p->sub, 0);
    }
    /* what you know about it, as tags along the foot of the cover */
    {
        float x = x0 - 2, ty = A - 22;
        char s2[40];
        if (a->repeat1) pn_tag(a, g, &x, ty, (float)x1 + 4, "on repeat", SYM_REPEAT, p->ink);
        if (brain_is_liked(a->cur)) pn_tag(a, g, &x, ty, (float)x1 + 4, "liked", SYM_LIKED, p->red);
        int plays = brain_play_count(a->cur) + brain_ytm_plays(a->cur);
        if (plays > 0) snprintf(s2, sizeof s2, plays == 1 ? "played once" : "played %d times", plays);
        else snprintf(s2, sizeof s2, "new to you");
        pn_tag(a, g, &x, ty, (float)x1 + 4, s2, -1, 0);
        int bpm10 = brain_bpm10(a->cur);
        if (bpm10 > 300) { snprintf(s2, sizeof s2, "%d BPM", (bpm10 + 5) / 10); pn_tag(a, g, &x, ty, (float)x1 + 4, s2, -1, 0); }
    }
    /* the strip */
    const int y0 = A;
    g_fill(g, 0, y0, LCD_W, LCD_H - y0, p->strip_bg);
    int seeking = a->seek_ms && a->now_ms - a->seek_ms < 1500;
    uint32_t shown = seeking ? a->seek_to : a->ps.elapsed_ms;
    if (a->ps.length_ms) {
        float px = (float)((uint64_t)LCD_W * shown / a->ps.length_ms);
        int32_t bar[8] = { PQ(-10), PQ(y0), PQ(px + 4), PQ(y0), PQ(px - 4), PQ(y0 + 8), PQ(-10), PQ(y0 + 8) };
        g_convex(g, bar, 4, p->red);
    }
    char e[16], tot[24];
    mmss(e, sizeof e, shown / 1000);
    mmss(tot + 2, sizeof tot - 2, (a->ps.length_ms ? a->ps.length_ms / 1000 : (t ? t->dur : 0)));
    tot[0] = '/'; tot[1] = ' ';
    int ew = txt(a, g, F_POSTER22, 10, y0 + 33, e, seeking ? p->red : p->strip_fg, T_TRACK(-8));
    txt(a, g, F_MONO10, 10 + ew + 8, y0 + 32, tot, p->strip_sub, 0);
    if (a->notice[0]) { txt_fit(a, g, F_BOLD11, 120, y0 + 31, a->notice, LCD_W - 128, p->strip_fg, 0); }
    uint32_t nx = a->qpos + 1 < a->qn ? a->q[a->qpos + 1] : LIB_NONE;
    if (nx != LIB_NONE) {
        const lib_track *n = lib_get(a->L, nx);
        p_slab(g, 6, (float)(y0 + 40), LCD_W - 6, 29, mix565(p->strip_bg, p->strip_fg, 30), 0, 0);
        cover(a, g, nx, ART_S, 14, y0 + 42, 25);
        txt(a, g, F_MONO10, 46, y0 + 51, a->qsrc[a->qpos + 1] == QS_AUTO ? "next, autoplay" : "next", p->strip_sub, 0);
        if (n) {
            int tw = txt_fit(a, g, F_BOLD11, 46, y0 + 64, n->title, 180, p->strip_fg, 0);
            txt_fit(a, g, F_BODY10, 46 + tw + 8, y0 + 64, n->artist, LCD_W - 62 - tw, p->strip_sub, 0);
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ the sheet */
static void poster_sheet(app *a, gfx *g, const char *const *items, const int *syms, int n, int sel)
{
    const palette *p = P(a);
    float t = (float)(a->now_ms - a->sheet_t0), dim = ez_out(ez_seg(t, 0, 160)) * 140;
    for (int y = 0; y < LCD_H; y++) {                    /* the page dims under it */
        px16 *row = g->px + y * g->stride;
        for (int x = 0; x < LCD_W; x++) row[x] = blend565(row[x], p->ink, (int)dim);
    }
    float e = ez_back(ez_seg(t, 0, 260), 1.6f);
    float lift = n > 5 ? (n - 5) * 29.0f : 0;           /* six rows (Now playing's): a row higher */
    float ty = 52 - lift - (1 - e) * 70;
    p_slab(g, 6, ty, 300, 38, p->ink, 0, 0);
    const lib_track *tr = lib_get(a->L, a->sheet_idx);
    cover(a, g, a->sheet_idx, ART_S, 18, (int)ty + 4, 30);
    if (tr) {
        txt_fit(a, g, F_BOLD11, 56, (int)ty + 16, tr->title, 236, p->strip_fg, 0);
        txt_fit(a, g, F_BODY10, 56, (int)ty + 30, tr->artist, 236, p->strip_sub, 0);
    }
    for (int i = 0; i < n; i++) {
        float ei = ez_back(ez_seg(t, 40.0f * i, 40.0f * i + 260), 1.9f);
        float y = 96 - lift + i * 29 + (1 - ei) * 160;
        int foc = i == sel;
        px16 bg = foc ? p->blue : p->paper, fg = foc ? p->paper : p->ink;
        p_slab(g, 10, y, 230, 25, bg, foc ? p->ink : 0, foc ? 4 : 0);
        sym_draw(g, syms[i], 32, y + 12.5f, 15, fg, bg, syms[i] == SYM_QUEUE ? p->red : 0, 1);
        txt(a, g, F_POSTER15, 48, (int)y + 18, items[i], fg, T_TRACK(-6));
    }
}
