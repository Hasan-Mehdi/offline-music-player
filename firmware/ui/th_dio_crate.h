/* Diorama, Genres and Soundtracks (part of app.c, after th_dio_in.h): a walnut crate of
 * records on the wall (docs/h2/diorama/list_drafts, draft A: the listener's pick,
 * 2026-10-25). Each genre or soundtrack is a sleeve standing in it -- a band in its cover's
 * colour, the cover, its name, how many songs -- with cardboard dividers between the
 * sections, the section's name on the tab. The one you're on is out of the crate in your
 * hand, its slot left empty, with the one before it and the one after fanned out behind
 * it, smaller, left and right; a parchment tag under them (its name; songs and hours; a
 * soundtrack's system and year, a genre's most played song). The wheel walks the crate,
 * the sleeves slide by under its front, and the fan slides across: the next comes to the
 * front, the one you were on goes behind to the left. */

#define CR_X0 6                    /* the crate, px */
#define CR_X1 142
#define CR_Y0 36
#define CR_Y1 208
#define CR_LIP (CR_Y1 - 13)        /* its front: the sleeves go down behind it */
#define CR_TOP (CR_Y0 + 6)         /* the first sleeve, scrolled to the start */
#define CR_AT 70                   /* where the one you're on sits, under that */
#define SL_H 13                    /* a sleeve's band; the crate shows between them */
#define SL_STEP 14
#define DV_STEP 19                 /* a divider */
#define SV_S 120                   /* a sleeve in your hand: 112 px of cover in a 4 px white edge */
#define SV_N 6                     /* sleeves kept made up: the fan's, and the ones sliding in */
#define CF_X 234                   /* the one you're on, its middle; the others fan out from it */
#define CF_Y 95

/* each crate's first song and its sleeve's colour, found once (the card read, the cover
 * looked at); [0] the soundtracks, [1] the genres */
static px16 cr_tone[2][1024];
static uint32_t cr_first[2][1024], cr_sig[2];
static uint8_t cr_known[2][1024];

/* a sleeve's colour, taken into the room: its cover's main colour, a little greyer, a
 * quarter of the way to walnut and a touch toward the parchment (a red Game Boy Advance
 * shouldn't shout); a cover with no colour to speak of, its average */
static px16 cr_tone_of(const px16 *t)
{
    int rgb[2][3], r = 0x60, gg = 0x42, b = 0x2d;
    if (t && px_tones(t, rgb)) { r = rgb[0][0]; gg = rgb[0][1]; b = rgb[0][2]; }
    else if (t) {
        int sr = 0, sg = 0, sb = 0;
        for (int i = 0; i < 32 * 32; i++) { sr += (t[i] >> 11) << 3; sg += ((t[i] >> 5) & 63) << 2; sb += (t[i] & 31) << 3; }
        r = sr / 1024; gg = sg / 1024; b = sb / 1024;
    }
    int grey = (r + gg + b) / 3;
    r = grey + (r - grey) * 7 / 10;
    gg = grey + (gg - grey) * 7 / 10;
    b = grey + (b - grey) * 7 / 10;
    return blend565(blend565(C565(r, gg, b), RP_DAY.walnut, 72), RP_DAY.parch, 31);
}

static uint32_t cr_first_of(app *a, const crates *c, int k, uint32_t ci)
{
    uint32_t sig = c->n * 2654435761u ^ c->n_members;
    if (sig != cr_sig[k]) { cr_sig[k] = sig; memset(cr_known[k], 0, sizeof cr_known[k]); }
    if (ci >= 1024) return LIB_NONE;
    if (!cr_known[k][ci]) {
        uint32_t v = LIB_NONE;
        crate_members(c, ci, 0, &v, 1);
        cr_first[k][ci] = v;
        cr_tone[k][ci] = cr_tone_of(v == LIB_NONE ? NULL : tex_get(a, v, ART_S));
        cr_known[k][ci] = 1;
    }
    return cr_first[k][ci];
}

/* a name inside its own section, the section left off: "Black & White" under Pokemon,
 * "Piano" under Game music ("Game: piano"); kept whole when what's left is too short to
 * stand alone ("Final Fantasy VII", not "VII") */
static void cr_short(const char *name, const char *sec, char *out, size_t n)
{
    const char *rest = NULL, *colon = strstr(name, ": ");
    size_t sl = strlen(sec);
    if (colon && colon > name && !strncmp(sec, name, (size_t)(colon - name))) rest = colon + 2;
    else if (sl && !strncmp(name, sec, sl) && name[sl] == ' ') rest = name + sl + 1;
    else if (sl && !strncmp(name, sec, sl) && name[sl] == ':' && name[sl + 1] == ' ') rest = name + sl + 2;
    if (!rest || strlen(rest) < 4) rest = name;
    snprintf(out, n, "%s", rest);
    if (rest != name && out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
}

/* a sleeve: a soundtrack's cover; a genre's four most played covers, 2 x 2 (four that
 * differ: one album's songs share theirs) */
static void cr_compose(app *a, const crates *c, int kind, uint32_t ci, px16 *sv)
{
    px16 edge = nightc(H(0xf2efe7)), *face = sv + 4 * SV_S + 4;
    for (int i = 0; i < SV_S * SV_S; i++) sv[i] = edge;
    uint32_t m[16], pick[4], seen[4];
    int n = crate_members(c, ci, 0, m, 16), want = kind == CK_GENRE ? 4 : 1, np = 0;
    for (int i = 0; i < n && np < want; i++) {
        const px16 *t = tex_get(a, m[i], ART_S);
        if (!t) continue;
        uint32_t h = 2166136261u;
        for (int p = 0; p < 32 * 32; p += 37) h = (h ^ t[p]) * 16777619u;
        int dup = 0;
        for (int q = 0; q < np; q++) dup |= seen[q] == h;
        if (!dup) { seen[np] = h; pick[np++] = m[i]; }
    }
    const int M = art_px[ART_M];
    if (np == 4) {
        for (int q = 0; q < 4; q++) {
            const px16 *t = tex_get(a, pick[q], ART_M);
            px16 *o = face + (q / 2) * (M / 2) * SV_S + (q % 2) * (M / 2);
            for (int y = 0; y < M / 2; y++)
                for (int x = 0; x < M / 2; x++) o[y * SV_S + x] = t ? t[2 * y * M + 2 * x] : RP.walnut_l;
        }
        return;
    }
    const px16 *t = np ? tex_get(a, pick[0], ART_M) : NULL;
    for (int y = 0; y < M; y++)
        for (int x = 0; x < M; x++) face[y * SV_S + x] = t ? t[y * M + x] : RP.walnut_l;
}

/* the sleeves made up lately (the card read once, not every frame of a slide) */
static struct { int kind, rp; uint32_t ci, used; px16 px[SV_S * SV_S]; } sv_c[SV_N];
static uint32_t sv_clock;

static const px16 *cr_sleeve(app *a, const crates *c, int kind, uint32_t ci)
{
    int v = 0;
    for (int i = 0; i < SV_N; i++) {
        if (sv_c[i].used && sv_c[i].kind == kind && sv_c[i].ci == ci && sv_c[i].rp == rp_k) {
            sv_c[i].used = ++sv_clock;
            return sv_c[i].px;
        }
        if (sv_c[i].used < sv_c[v].used) v = i;
    }
    cr_compose(a, c, kind, ci, sv_c[v].px);
    sv_c[v].kind = kind; sv_c[v].ci = ci; sv_c[v].rp = rp_k; sv_c[v].used = ++sv_clock;
    return sv_c[v].px;
}

/* a sleeve drawn about cx, cy at k/256 of its size, turned deg clockwise; nearest pixel,
 * like the rest of the room. Its shadow first; dark (/256) puts it in the shade behind */
static void cr_card(gfx *g, const px16 *sv, int cx, int cy, int k, float deg, int dark)
{
    float r = deg * 0.0174533f, cs = cosf(r), sn = sinf(r);
    int32_t A = (int32_t)(cs * 65536.0f * 256 / k), B = (int32_t)(sn * 65536.0f * 256 / k);
    int half = (int)((fabsf(cs) + fabsf(sn)) * SV_S * k / 512) + 1;
    px16 sh = C565(30, 18, 10), dk = RP.walnut_d;
    if (g_ta) ta_wipe(g, cx - half, cy - half, 2 * half + 5, 2 * half + 6);
    for (int pass = 0; pass < 2; pass++) {
        int ox = pass ? 0 : 3, oy = pass ? 0 : 4;
        for (int y = -half; y <= half; y++) {
            int Y = cy + y + oy;
            if (Y < g->cy0 || Y >= g->cy1) continue;
            px16 *row = g->px + Y * g->stride;
            int32_t u = -half * A + y * B + SV_S * 32768, v = half * B + y * A + SV_S * 32768;
            for (int x = -half; x <= half; x++, u += A, v -= B) {
                int X = cx + x + ox;
                if (u < 0 || v < 0 || (u >> 16) >= SV_S || (v >> 16) >= SV_S || X < g->cx0 || X >= g->cx1) continue;
                if (!pass) row[X] = blend565(row[X], sh, 70);
                else {
                    px16 col = sv[(v >> 16) * SV_S + (u >> 16)];
                    row[X] = dark ? blend565(col, dk, dark) : col;
                }
            }
        }
    }
}

/* where the sleeve d places from the one you're on sits in your hand: the one you're on
 * big in the middle, a little turned; the ones beside it smaller, lower, turned out to
 * their side; further ones tucked away behind those */
static void cf_place(float d, int *x, int *y, int *k, float *deg)
{
    float m = fabsf(d), n = m < 1 ? m : 1, e = m > 1 ? m - 1 : 0, s = d < 0 ? -1.0f : 1.0f;
    *x = CF_X + (int)lrintf(s * (53 * n - 10 * e));
    *y = CF_Y + (int)lrintf(9 * n + 4 * e);
    *k = (int)lrintf(256 * (0.9f - 0.28f * n - 0.1f * e));
    *deg = 3 + 7 * d;
}

static float cf_p;                     /* the fan, in crates: the one at the front */
static int cf_kind = -1;
static uint32_t cf_ms;

static void dio_crates(app *a, gfx *g, int kind, int view, const char *title, const char *loose, const char *empty)
{
    const crates *c = &a->cr[kind];
    list_state *l = &a->ls[view];
    int k = kind == CK_OST ? 0 : 1;
    l->n = a->n_crate_rows;
    char cnt[24];
    commas(cnt, sizeof cnt, c->n);
    dio_header(a, g, view_sec(a), title, cnt);
    if (!c->n || l->n <= 0) { txt(a, g, F_BODY10, 8, LIST_Y + 22, empty, RP.wsub, 0); return; }
    l->sel = fx_clamp(l->sel, 0, l->n - 1);
    /* where each row is down the crate; the crate walks so the one you're on stays at CR_AT */
    int depth = 0, sel_at = 0;
    for (int r = 0; r < l->n; r++) {
        if (r == l->sel) sel_at = depth;
        depth += a->crate_rows[r] < 0 ? DV_STEP : SL_STEP;
    }
    int most = depth - (CR_LIP - 2 - CR_TOP), want = sel_at - CR_AT;
    if (want > most) want = most;
    if (want < 0) want = 0;
    float s = cursor_y(a, want);
    /* the crate: its walnut, the dark inside, light on its rims */
    const int x0 = CR_X0, x1 = CR_X1, sw = CR_X1 - CR_X0 - 11;
    g_fill_a(g, x0 + 3, CR_Y0 + 3, x1 - x0 + 1, CR_Y1 - CR_Y0 + 1, C565(0, 0, 0), 50);
    g_fill(g, x0, CR_Y0, x1 - x0 + 1, CR_Y1 - CR_Y0 + 1, RP.walnut);
    g_fill(g, x0 + 5, CR_Y0 + 4, x1 - x0 - 9, CR_LIP - CR_Y0 - 4, blend565(RP.walnut_d, 0, 64));
    g_fill(g, x0 + 2, CR_Y0 + 2, 1, CR_Y1 - CR_Y0 - 3, RP.walnut_l);
    g_fill(g, x1 - 3, CR_Y0 + 2, 1, CR_Y1 - CR_Y0 - 3, RP.walnut_l);
    g_fill(g, x0, CR_Y0, x1 - x0 + 1, 1, RP.walnut_hi);
    /* the sleeves and dividers in view */
    g_clip(g, x0 + 5, CR_Y0 + 4, x1 - 4, CR_LIP);
    int y = CR_TOP - (int)lrintf(s), foc_y = -1;
    for (int r = 0; r < l->n && y < CR_LIP; r++) {
        int ci = a->crate_rows[r], step = ci < 0 ? DV_STEP : SL_STEP;
        if (y + step <= CR_Y0 + 4) { y += step; continue; }
        if (ci < 0) {                                     /* a divider, its tab standing up */
            const char *sec = crate_str(c, c->tab[-1 - ci].section);
            if (!sec[0]) sec = loose;
            int wt = text_w(F(a, F_BOLD11), sec, 0) + 10;
            if (wt > x1 - x0 - 20) wt = x1 - x0 - 20;
            g_fill(g, x0 + 8, y + 1, wt + 1, 12, RP.parch_d);
            g_fill(g, x0 + 8, y + 1, wt + 1, 1, RP.parch_l);
            g_fill(g, x0 + 6, y + 8, sw, 9, RP.parch_d);
            g_fill(g, x0 + 6, y + 16, sw, 1, RP.walnut_d);
            txt_fit(a, g, F_BOLD11, x0 + 13, y + 12, sec, wt - 8, RP.ink, 0);
        } else if (r == l->sel) {                         /* its slot, empty: the sleeve is in your hand */
            g_fill(g, x0 + 6, y, sw, SL_H - 1, blend565(RP.walnut_d, 0, 115));
            foc_y = y;
        } else {
            uint32_t c0 = cr_first_of(a, c, k, (uint32_t)ci);
            px16 t = nightc(cr_tone[k][ci < 1024 ? ci : 0]);
            g_fill(g, x0 + 6, y, sw, SL_H, blend565(t, RP.cream, 38));
            g_fill(g, x0 + 6, y, sw, 1, blend565(t, RP.cream, 128));
            g_fill(g, x0 + 6, y + SL_H - 1, sw, 1, blend565(t, 0, 128));
            cover(a, g, c0, ART_S, x0 + 9, y + 2, 9);
            int lum = ((t >> 11) * 8 * 77 + ((t >> 5) & 63) * 4 * 151 + (t & 31) * 8 * 28) >> 8;
            px16 ink = lum > 130 ? RP.ink : RP.cream;
            const crate *cr = &c->tab[ci];
            char num[12], nm[TEXT_LINE_MAX];
            snprintf(num, sizeof num, "%u", (unsigned)cr->count);
            cr_short(crate_str(c, cr->name), crate_str(c, cr->section), nm, sizeof nm);
            int nw = text_w(F(a, F_MONO10), num, 0);
            txt_fit(a, g, F_BODY10, x0 + 22, y + 9, nm, x1 - 8 - nw - 5 - (x0 + 22), ink, 0);
            txt_right(a, g, F_MONO10, x1 - 8, y + 9, num, ink);
        }
        y += step;
    }
    g_noclip(g);
    /* the crate's front, and its handle */
    g_fill(g, x0, CR_LIP, x1 - x0 + 1, CR_Y1 - CR_LIP + 1, RP.walnut_l);
    g_fill(g, x0, CR_LIP, x1 - x0 + 1, 1, RP.walnut_hi);
    g_fill(g, x0 + 50, CR_Y1 - 9, x1 - x0 - 99, 6, RP.walnut_d);
    if (foc_y >= 0) ck_pointer(g, 2, foc_y + SL_H / 2, a->now_ms, RP.walnut_d, RP.cream);
    /* the sleeves in your hand: the fan slides toward the one you're on (from no further
     * than two and a half away: a fast turn doesn't deal the whole crate past), settled
     * before the frames stop */
    uint32_t ci = (uint32_t)(a->crate_rows[l->sel] < 0 ? 0 : a->crate_rows[l->sel]);
    float tgt = (float)ci;
    uint32_t dt = a->now_ms - cf_ms;
    cf_ms = a->now_ms;
    if (cf_kind != kind) { cf_kind = kind; cf_p = tgt; }
    if (cf_p < tgt - 2.5f) cf_p = tgt - 2.5f;
    if (cf_p > tgt + 2.5f) cf_p = tgt + 2.5f;
    cf_p += (tgt - cf_p) * (1 - expf(-(float)(dt > 100 ? 16 : dt) / 90.0f));
    if (fabsf(tgt - cf_p) < 0.01f || a->now_ms - a->ui_t0 > 700) cf_p = tgt;
    /* back to front: the furthest first; of two as far, the one coming to the front last */
    int js[5], nj = 0;
    float key[5];
    for (int j = (int)floorf(cf_p) - 2; j <= (int)ceilf(cf_p) + 2; j++) {
        float d = j - cf_p;
        if (j < 0 || j >= (int)c->n || fabsf(d) >= 1.95f || nj == 5) continue;
        float kk = fabsf(d) - (d * (tgt - cf_p) > 0 ? 0.001f : 0);
        int at = nj++;
        while (at > 0 && key[at - 1] < kk) { key[at] = key[at - 1]; js[at] = js[at - 1]; at--; }
        key[at] = kk;
        js[at] = j;
    }
    for (int i = 0; i < nj; i++) {
        float d = js[i] - cf_p, deg, m = fabsf(d);
        int x, y, kk;
        cf_place(d, &x, &y, &kk, &deg);
        cr_card(g, cr_sleeve(a, c, kind, (uint32_t)js[i]), x, y, kk, deg, (int)(80 * (m < 1 ? m : 1)));
    }
    /* its tag */
    const crate *cr = &c->tab[ci];
    char lines[2][TEXT_LINE_MAX], info[48], d[16], blurb[TEXT_LINE_MAX + 16];
    int nl = text_wrap(F(a, F_SEMI12), crate_str(c, cr->name), 154, 2, 0, lines);
    hm(d, sizeof d, cr->seconds);
    snprintf(info, sizeof info, "%u songs \xC2\xB7 %s", (unsigned)cr->count, d);
    blurb[0] = 0;
    if (kind == CK_OST) snprintf(blurb, sizeof blurb, "%s", crate_str(c, cr->sub));
    else {
        uint32_t f = cr_first_of(a, c, k, ci);
        const lib_track *t = f == LIB_NONE ? NULL : lib_get(a->L, f);
        if (t) snprintf(blurb, sizeof blurb, "most played: %s", t->title);
    }
    int th = 14 + 13 * nl + (blurb[0] ? 11 : 0) + 9, ty = CR_Y1 - th, tx = 150;
    dio_tag(g, tx, ty, LCD_W - 4 - tx, th);
    for (int i = 0; i < nl; i++) txt(a, g, F_SEMI12, tx + 6, ty + 14 + 13 * i, lines[i], RP.ink, 0);
    txt(a, g, F_MONO10, tx + 6, ty + 14 + 13 * nl, info, RP.sub, 0);
    if (blurb[0]) txt_fit(a, g, F_BODY10, tx + 6, ty + 25 + 13 * nl, blurb, LCD_W - 4 - tx - 12, RP.sub, 0);
}
