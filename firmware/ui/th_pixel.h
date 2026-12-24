/* The pixel look Diorama builds on (docs/h2/room, docs/h2/pixel; it was the Room theme's,
 * gone 2026-10-25): the room's materials on a 2x2-pixel grid, the walnut desk for the now
 * bar, the mosaic panels, the sheet, the palette. Part of app.c, like th_poster.h.
 * Pixel text is Pixelify Sans on the grid; anything it can't spell (non-Latin names) falls
 * back to the card's fonts. */

/* each section's material, so a section looks the same on every screen */
static int px_mat(int sec)
{
    switch (sec) {
    case SEC_WHEEL: case SEC_SONGS: case SEC_WHEELSET: return MAT_WOOD;
    case SEC_NOW: case SEC_CLOCK: return MAT_LEATHER;
    case SEC_QUEUE: case SEC_GENRES: case SEC_SCREEN: return MAT_SHADE;
    case SEC_EXPLORE: case SEC_ARTISTS: case SEC_PLAYBACK: return MAT_LEAF;
    case SEC_SEARCH: case SEC_OSTS: case SEC_SLEEP: return MAT_SAGE;
    case SEC_LIBRARY: case SEC_BT: case SEC_SOUND: return MAT_SILVER;
    case SEC_LIKED: case SEC_THEME: case SEC_GAMES: return MAT_KEY;
    case SEC_ORBIT: return MAT_LEATHER;
    case SEC_FISH: return MAT_SAGE;
    default: return MAT_FELT;
    }
}

static int px_sym(int sec)
{
    static const int S[SEC_COUNT] = {
        [SEC_WHEEL] = SYM_WHEEL, [SEC_NOW] = SYM_NOW, [SEC_QUEUE] = SYM_QUEUE, [SEC_EXPLORE] = SYM_EXPLORE,
        [SEC_SEARCH] = SYM_SEARCH, [SEC_LIBRARY] = SYM_LIBRARY, [SEC_LIKED] = SYM_LIKED, [SEC_SETTINGS] = SYM_SETTINGS,
        [SEC_SONGS] = SYM_SONGS, [SEC_ARTISTS] = SYM_ARTISTS, [SEC_GENRES] = SYM_GENRES, [SEC_OSTS] = SYM_OSTS,
        [SEC_HISTORY] = SYM_HISTORY, [SEC_BT] = SYM_BT, [SEC_CLOCK] = SYM_CLOCK, [SEC_SLEEP] = SYM_SLEEP,
        [SEC_SOUND] = SYM_SOUND, [SEC_SCREEN] = SYM_SCREEN, [SEC_THEME] = SYM_THEME, [SEC_WHEELSET] = SYM_WHEEL,
        [SEC_PLAYBACK] = SYM_PLAYBACK, [SEC_GAMES] = SYM_GAMES, [SEC_ORBIT] = SYM_ORBIT, [SEC_FISH] = SYM_FISH,
    };
    return sec >= 0 && sec < SEC_COUNT ? S[sec] : SYM_SETTINGS;
}

/* the room as a palette, for the screens every theme shares (the Wheel, Now playing, the
 * clock): wall for paper, walnut ink, leaf green for the accent, the orange keycap for live */
static const palette *px_pal(app *a)
{
    static palette pp;
    static int made = -1;
    if (made != rp_k) {                                 /* day, night, and the dusk between */
        pp = a->th.day;
        pp.paper = RP.wall; pp.ink = RP.wink; pp.blue = RP.wacc; pp.red = RP.key; pp.sub = RP.wsub;
        pp.rule = RP.wall_sh; pp.wash = RP.parch_d; pp.strip_bg = RP.walnut; pp.strip_fg = RP.cream;
        pp.strip_sub = RP.felt_l;
        made = rp_k;
    }
    return &pp;
}

static int px_ascii(const char *s)
{
    for (; *s; s++) if ((unsigned char)*s >= 0x80) return 0;
    return 1;
}

/* a label on the grid, cut to fit; non-Latin -> the card's font */
static int px_text(app *a, gfx *g, int x, int yb, const char *s, px16 c, int maxw)
{
    if (!px_ascii(s)) return txt_fit(a, g, F_POSTER15, x, yb - 3, s, maxw, c, T_TRACK(-3));
    char buf[96];
    int n = 0, w = 0;
    for (; s[n] && n < (int)sizeof buf - 3; n++) {
        int cw = PF_PIXEL11.w[(unsigned char)s[n] - 32] * 2;
        if (w + cw > maxw) {
            while (n > 0 && w + 2 * PF_PIXEL11.w['.' - 32] * 2 > maxw) {
                n--;
                w -= PF_PIXEL11.w[(unsigned char)s[n] - 32] * 2;
            }
            memcpy(buf, s, (size_t)n);
            memcpy(buf + n, "..", 3);
            return pf_text(g, &PF_PIXEL11, x, yb, buf, c, 2);
        }
        w += cw;
    }
    return pf_text(g, &PF_PIXEL11, x, yb, s, c, 2);
}

static int px_mono = F_MONO10;          /* the figures' font (Diorama's status plate: F_MONO12) */

/* a battery on the grid, in the given ink; returns the left edge of what it drew */
static int px_battery(app *a, gfx *g, int x_right, int yb, px16 ink)
{
    int pct = plat_battery(), chg = plat_charging();
    if (pct < 0) return x_right;
    if (pct > 100) pct = 100;
    int c0 = x_right / 2 - 9, r0 = yb / 2 - 4;
    ck_rect(g, c0, r0, c0 + 8, r0 + 1, ink);
    ck_rect(g, c0, r0 + 3, c0 + 8, r0 + 4, ink);
    ck_rect(g, c0, r0, c0 + 1, r0 + 4, ink);
    ck_rect(g, c0 + 7, r0, c0 + 8, r0 + 4, ink);
    ck_rect(g, c0 + 8, r0 + 1, c0 + 9, r0 + 3, ink);
    int fill = 1 + 5 * pct / 100;
    ck_rect(g, c0 + 1, r0 + 1, c0 + 1 + fill, r0 + 3, chg ? charge_ink(chg) : pct <= 15 ? RP.red : ink);
    char s[8];
    snprintf(s, sizeof s, "%d%%", pct);
    txt_right(a, g, px_mono, x_right - 22, yb, s, chg ? charge_ink(chg) : ink);
    /* the earbuds, left of it: headphones in pixels and the emptier bud's level */
    int buds = buds_level(a);
    if (buds < 0) return x_right - 22 - text_w(F(a, px_mono), s, 0);
    char b[8];
    snprintf(b, sizeof b, "%d%%", buds);
    int xr = x_right - 22 - text_w(F(a, px_mono), s, 0) - 10;
    px16 c = buds <= 15 ? RP.red : ink;
    txt_right(a, g, px_mono, xr, yb, b, c);
    int hc = (xr - text_w(F(a, px_mono), b, 0) - 4) / 2 - 6, hr = yb / 2 - 5;
    ck_rect(g, hc + 1, hr, hc + 5, hr + 1, c);                  /* the band */
    ck_rect(g, hc, hr + 1, hc + 1, hr + 3, c);
    ck_rect(g, hc + 5, hr + 1, hc + 6, hr + 3, c);
    ck_rect(g, hc, hr + 3, hc + 2, hr + 5, c);                  /* the cups */
    ck_rect(g, hc + 4, hr + 3, hc + 6, hr + 5, c);
    return hc * 2;
}

/* the time in digits, left of the battery (Diorama's shelf clock is too small to read) */
static void px_time(app *a, gfx *g, int x_right, int yb, px16 ink)
{
    char s[16];
    clock_text(s, sizeof s);
    txt_right(a, g, px_mono, x_right, yb, s, ink);
}

/* ------------------------------------------------------------------ page, header, rows */
static void px_page(app *a, gfx *g) { (void)a; g_fill(g, 0, 0, LCD_W, LCD_H, RP.wall); }

/* the walnut desk: cover, the song, the time, orange progress along its edge */
static void px_nowbar(app *a, gfx *g)
{
    const int y0 = BAR_Y;
    const px16 ink = RP.cream, sub = RP.felt_l;
    ck_material(g, 0, y0 / 2, 160, LCD_H / 2, MAT_WOOD, 5, 0);
    if (a->notice[0]) { txt_fit(a, g, F_BOLD11, 8, y0 + 18, a->notice, LCD_W - 16, ink, 0); return; }
    if (a->peeking) {
        const lib_track *t = lib_get(a->L, a->peek_idx);
        txt(a, g, F_MONO10, 8, y0 + 16, "peeking", RP.key_l, 0);
        if (t) txt_fit(a, g, F_BOLD11, 62, y0 + 16, t->title, LCD_W - 70, ink, 0);
        return;
    }
    if (!a->cur_valid) { txt(a, g, F_BODY10, 8, y0 + 18, "Nothing playing. Spin the wheel.", sub, 0); return; }
    const lib_track *t = lib_get(a->L, a->cur);
    if (a->ps.length_ms) ck_rect(g, 0, y0 / 2, (int)((uint64_t)160 * a->ps.elapsed_ms / a->ps.length_ms), y0 / 2 + 1, RP.key);
    int tx = 34;
    if (a->skin == SK_DIO) tx = 8;                           /* Diorama: the monitor shows the cover */
    else cover(a, g, a->cur, ART_S, 4, y0 + 3, 24);
    if (t) {
        txt_fit(a, g, F_BOLD11, tx, y0 + 14, t->title, LCD_W - 56 - tx, ink, 0);
        txt_fit(a, g, F_BODY10, tx, y0 + 25, t->artist, LCD_W - 56 - tx, sub, 0);
    }
    char e[16];
    mmss(e, sizeof e, a->ps.elapsed_ms / 1000);
    txt_right(a, g, F_MONO10, LCD_W - 6, y0 + 14, e, ink);
}

/* ------------------------------------------------------------------ panels */
/* a material panel on the wall: its shadow; picked = lifted, a cream rim, the pointer */
static void px_panel(app *a, gfx *g, int x0, int y0, int x1, int y1, int mat, int seed, int lift, int foc)
{
    int a0 = x0 / 2, b0 = y0 / 2 - lift, c0 = x1 / 2, d0 = y1 / 2 - lift;
    ck_rrect(g, a0 + 1, b0 + 1 + lift, c0 + 1, d0 + 1 + lift, RP.wall_sh, 2);
    if (foc) {
        ck_rrect(g, a0 - 2, b0 - 2, c0 + 2, d0 + 2, RP.walnut_d, 3);
        ck_rrect(g, a0 - 1, b0 - 1, c0 + 1, d0 + 1, RP.cream, 2);
    }
    ck_material(g, a0, b0, c0, d0, mat, (uint32_t)seed, 2);
    if (mat == MAT_SHADE) {                             /* the lampshade's outline */
        ck_rect(g, a0 + 1, b0, c0 - 1, b0 + 1, RP.walnut);
        ck_rect(g, a0 + 1, d0 - 1, c0 - 1, d0, RP.walnut);
        ck_rect(g, a0, b0 + 1, a0 + 1, d0 - 1, RP.walnut);
        ck_rect(g, c0 - 1, b0 + 1, c0, d0 - 1, RP.walnut);
    }
    (void)a;
}

/* how far a picked panel stands off the wall: up two cells, settling to one */
static int px_lift(app *a, int foc)
{
    if (!foc) return 0;
    float t = (float)(a->now_ms - a->ui_t0);
    return a->ui_view == a->view && t < 120 ? 2 : 1;
}

static void px_mosaic(app *a, gfx *g, const mtile *tl, int n, int sel)
{
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            if ((pass == 0) == (i == sel)) continue;
            const mtile *m = &tl[i];
            int x0 = m->x0 < 6 ? 6 : (int)m->x0 & ~1, x1 = m->x1 > 314 ? 314 : (int)m->x1 & ~1;
            int y0 = ((int)m->y0 + 2) & ~1, y1 = ((int)m->y1 - 2) & ~1;
            int mat = px_mat(m->sec), foc = i == sel, lift = px_lift(a, foc), dy = -2 * lift;
            px_panel(a, g, x0, y0, x1, y1, mat, 70 + i, lift, foc);
            px16 ink = mat_ink(mat), base = mat_base(mat), subc = ink == RP.cream ? RP.felt_l : RP.sub;
            float u = foc && a->ui_view == a->view ? ez_seg((float)(a->now_ms - a->ui_t0), 60, 560) : 1;
            if (m->size == 2) {
                int s = (y1 - y0) > 70 ? 36 : 28;
                ck_sym(g, px_sym(m->sec), x1 - s / 2 - 10, y0 + s / 2 + 8 + dy, s, ink, base, mat_acc(mat), u);
                if (mat == MAT_SILVER) ck_vents(g, x0 / 2 + 4, y0 / 2 + 5 - lift, x1 / 2 - s / 2 - 8, y0 / 2 + 14 - lift);
                if (ink == RP.cream) pf_text(g, &PF_PIXEL11, x0 + 10, y1 - 10 + dy + 2, m->label, RP.walnut_d, 2);
                px_text(a, g, x0 + 10, y1 - 10 + dy, m->label, ink, x1 - x0 - 20);
                if (m->value) txt_fit(a, g, F_MONO10, x0 + 11, y1 - 34 + dy, m->value, x1 - x0 - s - 24, subc, 0);
            } else {
                ck_sym(g, px_sym(m->sec), x1 - 18, y0 + 16 + dy, 22, ink, base, mat_acc(mat), u);
                txt_fit(a, g, F_SEMI11, x0 + 8, y1 - 8 + dy, m->label, x1 - x0 - 12, ink, 0);
                if (m->value) txt_fit(a, g, F_MONO10, x0 + 8, y1 - 22 + dy, m->value, x1 - x0 - 34, subc, 0);
            }
            if (foc) ck_pointer(g, x0 - 10 < 0 ? 0 : x0 - 10, y0 + 12 + dy, a->now_ms, RP.walnut_d, RP.cream);
        }
    draw_nowbar(a, g);
}

/* ------------------------------------------------------------------ Explore, Search, the sheet */
static void px_sheet(app *a, gfx *g, const char *const *items, const int *syms, int n, int sel)
{
    float t = (float)(a->now_ms - a->sheet_t0);
    int dim = (int)(ez_out(ez_seg(t, 0, 160)) * 130);
    for (int y = 0; y < LCD_H; y++) {
        px16 *row = g->px + y * g->stride;
        for (int x = 0; x < LCD_W; x++) row[x] = blend565(row[x], RP.walnut_d, dim);
    }
    int up = (int)((1 - ez_back(ez_seg(t, 0, 260), 1.6f)) * 40);
    int lift = n > 5 ? (n - 5) * 28 : 0;                  /* six rows (Now playing's): a row higher */
    int b0 = 22 - lift / 2 + up / 2;
    ck_rrect(g, 6, b0, 154, b0 + 22, RP.walnut_d, 2);
    ck_material(g, 7, b0 + 1, 153, b0 + 21, MAT_PARCH, 4, 2);
    const lib_track *tr = lib_get(a->L, a->sheet_idx);
    cover(a, g, a->sheet_idx, ART_S, 22, 2 * b0 + 6, 32);
    if (tr) {
        txt_fit(a, g, F_BOLD11, 62, 2 * b0 + 19, tr->title, 232, RP.ink, 0);
        txt_fit(a, g, F_BODY10, 62, 2 * b0 + 33, tr->artist, 232, RP.sub, 0);
    }
    for (int i = 0; i < n; i++) {
        float ei = ez_back(ez_seg(t, 40.0f * i, 40.0f * i + 260), 1.9f);
        int y = (int)(98 - lift + i * 28 + (1 - ei) * 140) & ~1;
        int foc = i == sel, mat = foc ? MAT_LEAF : MAT_SHADE;
        ck_rrect(g, 9, y / 2, 121, y / 2 + 13, foc ? RP.leaf_d : RP.walnut, 2);
        ck_material(g, 10, y / 2 + 1, 120, y / 2 + 12, mat, 60 + i, 2);
        px16 ink = mat_ink(mat);
        ck_sym(g, syms[i], 36, y + 13, 16, ink, mat_base(mat), syms[i] == SYM_QUEUE ? RP.key : 0, 1);
        px_text(a, g, 50, y + 20, items[i], ink, 180);
        if (foc) ck_pointer(g, 4, y + 13, a->now_ms, RP.walnut_d, RP.cream);
    }
}

