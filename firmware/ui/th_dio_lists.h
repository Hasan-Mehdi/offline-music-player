/* Diorama, Songs, Artists and History (part of app.c, after th_dio_crate.h; drafts in
 * docs/h2/diorama/list_drafts, 2026-10-25).
 *
 *   Songs and Artists: an address book open on the desk (round 3, B: the listener's pick
 *   after two rounds that didn't hit). The left page is a letter's names, the one you're
 *   on run over with a highlighter; the right page is that one's card, its cover taped in;
 *   down the edge the thumb index, # A-Z and the rest, the letter you're in sticking out.
 *   Turning to the next page of names flips a page; crossing letters thumbs through
 *   several, the tab sliding down the index.
 *
 *   History: by day, under brass tabs (Today, Yesterday, the weekday, then the date), each
 *   song with the time you last played it and, played more than once that day, how many
 *   times. */

static void civil(int64_t days, int *y, int *m, int *d);
static int weekday(int64_t days);
static void track_row(app *a, gfx *g, int y, uint32_t idx, int foc, int live, int dim,
                      const char *note, px16 note_c, int num);

/* ------------------------------------------------------------------ the letter rail */
#define LR_N 28
static const char *const LR_KEY[LR_N] = {
    "#", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S",
    "T", "U", "V", "W", "X", "Y", "Z", "\xE3\x81\x82" };

/* where a name falls on the rail, as the PC sorts it (casefolded, accents off): 0 #, 1-26
 * A-Z, 27 the rest (and the blank names, listed last) */
static int lr_class(const char *s)
{
    const unsigned char *u = (const unsigned char *)s;
    if (blank_name(s)) return 27;
    unsigned c = u[0];
    if (c >= 'a' && c <= 'z') return (int)(c - 'a') + 1;
    if (c >= 'A' && c <= 'Z') return (int)(c - 'A') + 1;
    if (c < 0x80) return c < 'a' ? 0 : 27;
    if (c == 0xC3 && u[1]) {                       /* Latin-1 letters with an accent: their letter */
        static const char L1[65] = "AAAAAA.CEEEEIIII.NOOOOO..UUUUY.SAAAAAA.CEEEEIIII.NOOOOO..UUUUY.Y";
        char b = L1[u[1] & 63];
        return b == '.' ? 27 : b - 'A' + 1;
    }
    if (c == 0xEF && u[1] == 0xBC && u[2] >= 0xA1 && u[2] <= 0xBA) return u[2] - 0xA1 + 1;   /* fullwidth */
    if (c == 0xEF && u[1] == 0xBD && u[2] >= 0x81 && u[2] <= 0x9A) return u[2] - 0x81 + 1;
    return 27;
}

/* a list's row -> its name's class; kind 0 Artists, 1 Songs */
static int lr_row(app *a, int kind, int row)
{
    uint32_t idx;
    if (kind == 0) {
        uint32_t c;
        lib_artist(a->L, artist_at(a, row), &idx, &c);
    } else {
        uint32_t n = lib_n(a->L);
        idx = n ? ((uint32_t)row + a->song_skip) % n : 0;
    }
    const lib_track *t = lib_get(a->L, idx);
    return t ? lr_class(t->artist) : 27;
}

/* the first row in a class or after it (the lists are sorted, so a halving search: ~14
 * names read), kept until the list changes */
static int32_t lr_lb[2][LR_N + 1];
static int lr_len[2] = { -1, -1 };

static int lr_start(app *a, int kind, int cls, int n)
{
    if (lr_len[kind] != n) {
        lr_len[kind] = n;
        for (int i = 0; i <= LR_N; i++) lr_lb[kind][i] = -1;
    }
    if (cls <= 0) return 0;
    if (cls >= LR_N) return n;
    if (lr_lb[kind][cls] < 0) {
        int lo = 0, hi = n;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (lr_row(a, kind, mid) < cls) lo = mid + 1; else hi = mid;
        }
        lr_lb[kind][cls] = lo;
    }
    return lr_lb[kind][cls];
}

static int lr_count(app *a, int kind, int cls, int n) { return lr_start(a, kind, cls + 1, n) - lr_start(a, kind, cls, n); }

/* the header's note for the row you're on: "L · 302" */
static void lr_note(app *a, int kind, int sel, int n, char *out, size_t sz)
{
    int cls = n > 0 ? lr_row(a, kind, sel) : 0;
    char c[16];
    commas(c, sizeof c, (uint32_t)(n > 0 ? lr_count(a, kind, cls, n) : 0));
    snprintf(out, sz, "%s \xC2\xB7 %s", LR_KEY[cls], c);
}

/* ------------------------------------------------------------------ the address book */
#define AB_L 10                    /* the left page's edge, px */
#define AB_S 153                   /* the spine */
#define AB_R 296                   /* the right page's edge; the thumb index past it */
#define AB_T 37
#define AB_B 205
#define AB_ROWS 8                  /* names on a page */
#define AB_ROW0 97                 /* the first name's baseline; the rules run under them */
#define AB_ROWH 15
#define AB_TABH 6

/* the thumb index's letters, 3 x 5: # A-Z and あ (bit 14 = top left) */
static const uint16_t AB_GLYPH[LR_N] = {
    0x5F7D, 0x2BED, 0x6BAE, 0x3923, 0x6B6E, 0x79A7, 0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927,
    0x5FED, 0x6B6D, 0x2B6A, 0x6BA4, 0x2B73, 0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92,
    0x72A7, 0x2EEA };

static void ab_glyph(gfx *g, int x, int y, int k, px16 c)
{
    for (int r = 0; r < 5; r++)
        for (int q = 0; q < 3; q++)
            if (AB_GLYPH[k] >> (14 - r * 3 - q) & 1) g_fill(g, x + q, y + r, 1, 1, c);
}

static px16 ab_paper(void) { return nightc(H(0xf7f1e3)); }

/* what the page shows for the row you're on, found once per row: its cover, and for an
 * artist the three most played (the card's plays and YouTube Music's, the first 48 songs) */
static struct { int kind, sel; uint32_t first, count, cover, top[3]; int ntop, plays; } ab_c = { .kind = -1, .sel = -1 };

static void ab_info(app *a, int kind, int sel)
{
    if (ab_c.kind == kind && ab_c.sel == sel) return;
    ab_c.kind = kind; ab_c.sel = sel; ab_c.ntop = 0;
    if (kind == 0) {
        lib_artist(a->L, artist_at(a, sel), &ab_c.first, &ab_c.count);
        int best[3] = { -1, -1, -1 };
        for (uint32_t i = 0; i < ab_c.count && i < 48; i++) {
            uint32_t idx = ab_c.first + i;
            int sc = brain_ytm_plays(idx) + 3 * brain_play_count(idx);
            for (int k = 0; k < 3; k++)
                if (sc > best[k]) {
                    for (int m = 2; m > k; m--) { best[m] = best[m - 1]; ab_c.top[m] = ab_c.top[m - 1]; }
                    best[k] = sc; ab_c.top[k] = idx;
                    break;
                }
        }
        for (int k = 0; k < 3; k++) if (best[k] >= 0) ab_c.ntop = k + 1;
        ab_c.cover = ab_c.ntop ? ab_c.top[0] : ab_c.first;
    } else {
        uint32_t n = lib_n(a->L);
        ab_c.first = ab_c.cover = n ? ((uint32_t)sel + a->song_skip) % n : 0;
        ab_c.count = 1;
        ab_c.plays = brain_play_count(ab_c.first);
    }
}

/* the cover taped in: a white edge round it, made up once per cover (cr_card tilts it) */
static px16 ab_photo[SV_S * SV_S];
static uint32_t ab_photo_of = LIB_NONE;
static int ab_photo_rp = -1;

static const px16 *ab_photo_for(app *a, uint32_t idx)
{
    if (idx != ab_photo_of || rp_k != ab_photo_rp) {
        px16 edge = nightc(H(0xfbf9f4));
        for (int i = 0; i < SV_S * SV_S; i++) ab_photo[i] = edge;
        const px16 *t = idx == LIB_NONE ? NULL : tex_get(a, idx, ART_M);
        const int M = art_px[ART_M];
        for (int y = 0; y < M; y++)
            for (int x = 0; x < M; x++) ab_photo[(y + 4) * SV_S + x + 4] = t ? t[y * M + x] : RP.walnut_l;
        ab_photo_of = idx;
        ab_photo_rp = rp_k;
    }
    return ab_photo;
}

/* the big letter on the left page: the poster face, twice its size */
static void ab_letter(app *a, gfx *g, const char *L, int x, int y)
{
    static px16 buf[44 * 22];
    gfx b;
    g_init(&b, buf, 44, 22, 44);
    g_fill(&b, 0, 0, 44, 22, ab_paper());
    txt(a, &b, F_POSTER22, 3, 19, L, nightc(RP_DAY.ink), 0);
    g_blit_scaled(g, buf, 44, 22, x, y, 88, 44);
}

/* the desk under it, the book: hard covers, the page stack's edge, shade into the spine,
 * the spiral */
static void ab_book(gfx *g)
{
    px16 paper = ab_paper(), cover = nightc(H(0x6e3526)), ring = nightc(H(0xc9cac6));
    g_fill(g, 0, 33, LCD_W, BAR_Y - 33, RP.walnut);
    g_fill(g, 0, 33, LCD_W, 1, RP.walnut_hi);
    for (int k = 0; k < 16; k++) {                           /* the desk's grain */
        uint32_t h = pet_hash((uint32_t)(k * 7919 + 13));
        g_fill(g, (int)((h >> 8) % LCD_W) - 20, 36 + (int)(h % (BAR_Y - 40)), 30 + (int)((h >> 16) % 70), 1, RP.walnut_l);
    }
    g_fill_a(g, AB_L - 1, AB_T + 2, AB_R - AB_L + 10, AB_B - AB_T + 6, C565(0, 0, 0), 90);
    g_fill(g, AB_L - 4, AB_T - 3, AB_R - AB_L + 8, AB_B - AB_T + 7, cover);
    g_fill(g, AB_L - 4, AB_T - 3, AB_R - AB_L + 8, 1, blend565(cover, C565(255, 255, 255), 50));
    for (int k = 1; k <= 2; k++) {                           /* the pages under these, their edges */
        g_fill(g, AB_L - 1 + k, AB_B + k - 1, AB_S - AB_L - 2, 1, blend565(paper, 0, 30 + 25 * k));
        g_fill(g, AB_S + 3, AB_B + k - 1, AB_R - AB_S - 2 - k, 1, blend565(paper, 0, 30 + 25 * k));
    }
    g_fill(g, AB_L, AB_T, AB_S - 3 - AB_L, AB_B - AB_T, paper);
    g_fill(g, AB_S + 3, AB_T, AB_R - AB_S - 3, AB_B - AB_T, paper);
    for (int i = 0; i < 9; i++) {                            /* the paper curving into the spine */
        int k = (9 - i) * (9 - i);
        g_fill_a(g, AB_S - 4 - i, AB_T, 1, AB_B - AB_T, C565(70, 45, 25), k);
        g_fill_a(g, AB_S + 3 + i, AB_T, 1, AB_B - AB_T, C565(70, 45, 25), k);
    }
    g_fill(g, AB_S - 3, AB_T, 6, AB_B - AB_T, blend565(cover, 0, 70));
    for (int y = AB_T + 5; y < AB_B - 5; y += 9) {          /* the spiral: holes, then the wire */
        g_fill(g, AB_S - 8, y + 2, 2, 2, blend565(paper, 0, 120));
        g_fill(g, AB_S + 6, y + 2, 2, 2, blend565(paper, 0, 120));
        g_fill(g, AB_S - 6, y, 12, 1, blend565(ring, C565(255, 255, 255), 120));
        g_fill(g, AB_S - 7, y + 1, 1, 3, ring);
        g_fill(g, AB_S + 6, y + 1, 1, 3, ring);
        g_fill(g, AB_S - 6, y + 4, 12, 1, blend565(ring, 0, 90));
    }
    for (int r = 0; r < AB_ROWS; r++) {                      /* the rules, both pages */
        int y = AB_ROW0 + 3 + r * AB_ROWH;
        g_fill(g, AB_L + 4, y, AB_S - 14 - AB_L, 1, nightc(H(0xcfd8e4)));
        g_fill(g, AB_S + 12, y, AB_R - AB_S - 16, 1, nightc(H(0xdde3ea)));
    }
}

/* the thumb index: every letter's tab down the edge; yours (at pos, sliding) sticks out */
static void ab_tabs(app *a, gfx *g, float pos, int kind, int n)
{
    static const uint32_t TABC[5] = { 0xd98e7a, 0xe2b86a, 0x9fb88a, 0x8faec4, 0xc49abb };
    for (int k = 0; k < LR_N; k++) {
        int y = AB_T + 1 + k * AB_TABH;
        px16 c = nightc(H(TABC[k % 5]));
        int none = lr_count(a, kind, k, n) == 0;
        g_fill(g, AB_R, y, 11, AB_TABH - 1, blend565(c, ab_paper(), none ? 150 : 70));
        g_fill(g, AB_R, y + AB_TABH - 2, 11, 1, blend565(c, 0, 60));
        ab_glyph(g, AB_R + 5, y, k, blend565(nightc(RP_DAY.ink), c, none ? 170 : 60));
    }
    int k = (int)lrintf(pos);
    k = k < 0 ? 0 : k >= LR_N ? LR_N - 1 : k;
    int y = AB_T + 1 + (int)lrintf(pos * AB_TABH) - 4;
    px16 c = nightc(H(TABC[k % 5]));
    g_fill_a(g, AB_R + 2, y + 2, 20, 13, C565(0, 0, 0), 70);
    g_fill(g, AB_R - 2, y, 20, 13, blend565(c, 0, 50));
    g_fill(g, AB_R - 2, y, 19, 12, c);
    g_fill(g, AB_R - 2, y, 19, 1, blend565(c, C565(255, 255, 255), 90));
    txt(a, g, F_BOLD11, AB_R + 3, y + 10, LR_KEY[k], nightc(RP_DAY.ink), 0);
}

/* a page turning over the spine: u 0 -> 1 is right to left (dir < 0, back the other way).
 * It starts already lifting off the page under it, its free edge rising toward you as it
 * stands up; paper, its rules on it, lit as it turns (its back a shade darker) */
static void ab_flip(gfx *g, float u, int dir)
{
    if (u <= 0 || u >= 1) return;
    float e = u < .5f ? 2 * u * u : 1 - 2 * (1 - u) * (1 - u), f = .1f + .8f * e;
    float th = (dir > 0 ? f : 1 - f) * 3.14159f, c = cosf(th), s = sinf(th);
    int xe = AB_S + (int)lrintf(c * (AB_R - AB_S)), lift = (int)lrintf(s * 6), back = xe < AB_S;
    px16 paper = ab_paper(), face = blend565(paper, C565(120, 90, 60), (int)(18 + 60 * s + (back ? 30 : 0)));
    int lo = back ? xe : AB_S, hi = back ? AB_S : xe;
    if (hi - lo < 2) { g_fill(g, AB_S - 1, AB_T - lift, 2, AB_B - AB_T + 2 * lift, blend565(face, 0, 60)); return; }
    g_fill_a(g, back ? lo - 7 : lo + 7, AB_T + 2, hi - lo, AB_B - AB_T - 2, C565(40, 25, 10), (int)(50 * s));  /* its shadow */
    int32_t q[8] = { AB_S * 16, AB_T * 16, xe * 16, (AB_T - lift) * 16, xe * 16, (AB_B + lift) * 16, AB_S * 16, AB_B * 16 };
    g_convex(g, q, 4, face);
    px16 rule = blend565(face, nightc(H(0xa9bccd)), 110);
    for (int r = 0; r < AB_ROWS; r++) {                 /* its rules, rising with its edge */
        int y = AB_ROW0 + 3 + r * AB_ROWH;
        int dy = (y - (AB_T + AB_B) / 2) * lift / ((AB_B - AB_T) / 2);
        for (int x = lo + 2; x < hi - 2; x += 2) {
            int t = back ? AB_S - x : x - AB_S;
            g_fill(g, x, y + dy * t / (hi - lo), 2, 1, rule);
        }
    }
    g_fill(g, back ? xe : xe - 1, AB_T - lift, 1, AB_B - AB_T + 2 * lift, blend565(face, C565(255, 255, 255), 120));
}

static int ab_view = -1, ab_cls = -1, ab_page = -1, ab_sel = -1, ab_dir, ab_n;
static uint32_t ab_t0, ab_ms;
static float ab_tab, ab_hl;

/* the book: kind 0 Artists, 1 Songs */
static void dio_book(app *a, gfx *g, int kind)
{
    list_state *l = &a->ls[kind ? V_TRACKS : V_ARTISTS];
    int n = kind ? a->n_tracks : (int)lib_n_artists(a->L);
    l->n = n;
    l->sel = fx_clamp(l->sel, 0, n > 0 ? n - 1 : 0);
    char note[32];
    lr_note(a, kind, l->sel, n, note, sizeof note);
    ab_book(g);
    dio_header(a, g, view_sec(a), kind ? "Songs" : "Artists", n > 0 ? note : NULL);
    if (n <= 0) return;
    int sel = l->sel, cls = lr_row(a, kind, sel), lo = lr_start(a, kind, cls, n), cnt = lr_count(a, kind, cls, n);
    int page = (sel - lo) / AB_ROWS, pages = (cnt + AB_ROWS - 1) / AB_ROWS;
    /* turning: a page for the next page of names, a thumb through several across letters */
    uint32_t dt = a->now_ms - ab_ms;
    ab_ms = a->now_ms;
    float k = 1 - expf(-(float)(dt > 100 ? 16 : dt) / 70.0f);
    if (ab_view != a->view) {
        ab_view = a->view; ab_cls = cls; ab_page = page; ab_n = 0;
        ab_tab = (float)cls; ab_hl = (float)((sel - lo) % AB_ROWS);
    } else if (cls != ab_cls || page != ab_page) {
        ab_dir = sel > ab_sel ? 1 : -1;
        int dp = abs(page - ab_page);                      /* letters on: thumbing through, more for further */
        ab_n = cls != ab_cls ? 3 + (abs(cls - ab_cls) > 4 ? 4 : abs(cls - ab_cls)) : dp > 5 ? 5 : dp < 1 ? 1 : dp;
        ab_t0 = a->now_ms ? a->now_ms : 1;
        ab_cls = cls; ab_page = page;
        ab_hl = (float)((sel - lo) % AB_ROWS);              /* a new page: the highlighter's already there */
    }
    ab_sel = sel;
    ab_tab += (cls - ab_tab) * k;
    ab_hl += ((sel - lo) % AB_ROWS - ab_hl) * (1 - expf(-(float)(dt > 100 ? 16 : dt) / 45.0f));
    if (a->now_ms - a->ui_t0 > 700) { ab_tab = (float)cls; ab_hl = (float)((sel - lo) % AB_ROWS); }
    px16 ink = nightc(RP_DAY.ink), sub = nightc(RP_DAY.sub), red = nightc(H(0xd88a80));
    /* left page: the letter, how many, the page's names */
    ab_letter(a, g, LR_KEY[cls], AB_L + 4, AB_T + 1);
    g_fill(g, AB_L + 56, AB_T + 44, AB_S - 14 - (AB_L + 56), 1, red);
    char c1[24], c2[24];
    commas(c1, sizeof c1, (uint32_t)cnt);
    snprintf(c2, sizeof c2, "p. %d of %d", page + 1, pages);
    txt_right(a, g, F_MONO10, AB_S - 12, AB_T + 28, c1, sub);
    txt_right(a, g, F_MONO10, AB_S - 12, AB_T + 41, c2, sub);
    int hy = AB_ROW0 - 10 + (int)lrintf(ab_hl * AB_ROWH);   /* the highlighter, its ragged ends */
    px16 hl = nightc(H(0xf3cd3a));
    g_fill_a(g, AB_L + 4, hy, AB_S - 14 - AB_L, 12, hl, 150);
    g_fill_a(g, AB_L + 2, hy + 2, 2, 9, hl, 110);
    g_fill_a(g, AB_S - 10, hy + 1, 2, 10, hl, 110);
    for (int r = 0; r < AB_ROWS; r++) {
        int i = lo + page * AB_ROWS + r, y = AB_ROW0 + r * AB_ROWH;
        if (i >= lo + cnt) break;
        if (kind == 0) {
            uint32_t fi, c;
            lib_artist(a->L, artist_at(a, i), &fi, &c);
            const lib_track *t = lib_get(a->L, fi);
            char cs[12];
            snprintf(cs, sizeof cs, "%u", (unsigned)c);
            int cw = text_w(F(a, F_MONO10), cs, 0);
            if (t) txt_fit(a, g, F_BODY10, AB_L + 8, y, artist_name(t->artist), AB_S - 22 - AB_L - cw - 6, ink, 0);
            txt_right(a, g, F_MONO10, AB_S - 12, y, cs, sub);
        } else {
            const lib_track *t = lib_get(a->L, ((uint32_t)i + a->song_skip) % lib_n(a->L));
            if (t) txt_fit(a, g, F_BODY10, AB_L + 8, y, t->title, AB_S - 22 - AB_L, ink, 0);
        }
    }
    if (ab_n == 0 || a->now_ms - ab_t0 > 60) {             /* the pointer, once the pages settle */
        ck_pointer(g, 0, AB_ROW0 - 4 + (int)lrintf(ab_hl * AB_ROWH), a->now_ms, RP.walnut_d, RP.cream);
    }
    /* right page: the card */
    ab_info(a, kind, sel);
    const int rx = AB_S + 12, rw = AB_R - AB_S - 18;
    cr_card(g, ab_photo_for(a, ab_c.cover), rx + 39, AB_T + 43, 158, -3, 0);
    g_fill_a(g, rx + 26, AB_T + 3, 26, 8, nightc(H(0xece2c4)), 210);                 /* tape */
    txt(a, g, F_MONO10, rx + 86, AB_T + 30, kind ? "plays" : "songs", sub, 0);
    char big[16];
    commas(big, sizeof big, kind ? (uint32_t)ab_c.plays : ab_c.count);
    txt(a, g, F_POSTER18, rx + 86, AB_T + 52, big, ink, 0);
    const lib_track *t = lib_get(a->L, ab_c.first);
    char lines[3][TEXT_LINE_MAX];
    int row = 3;                                           /* the right page writes on the rules too */
    if (t) {
        int nl = text_wrap(F(a, F_SEMI12), kind ? t->title : artist_name(t->artist), rw, kind ? 3 : 2, 0, lines);
        for (int i = 0; i < nl; i++, row++) txt(a, g, F_SEMI12, rx, AB_ROW0 + row * AB_ROWH - 1, lines[i], ink, 0);
    }
    if (kind == 0) {
        txt(a, g, F_MONO10, rx, AB_ROW0 + row++ * AB_ROWH, "most played", sub, 0);
        for (int i = 0; i < ab_c.ntop && row < AB_ROWS; i++, row++) {
            const lib_track *s = lib_get(a->L, ab_c.top[i]);
            char b[TEXT_LINE_MAX + 4];
            snprintf(b, sizeof b, "- %s", s ? s->title : "");
            txt_fit(a, g, F_BODY10, rx, AB_ROW0 + row * AB_ROWH, b, rw, ink, 0);
        }
    } else if (t) {
        char d[16], b[TEXT_LINE_MAX + 24];
        mmss(d, sizeof d, t->dur);
        txt_fit(a, g, F_BODY10, rx, AB_ROW0 + row++ * AB_ROWH, artist_name(t->artist), rw, sub, 0);
        snprintf(b, sizeof b, "%s long", d);
        if (row < AB_ROWS) txt(a, g, F_MONO10, rx, AB_ROW0 + row * AB_ROWH, b, sub, 0);
    }
    /* the thumb index; then the pages turning over it all */
    ab_tabs(a, g, ab_tab, kind, n);
    for (int i = ab_n - 1; i >= 0; i--)
        ab_flip(g, (float)(a->now_ms - ab_t0 - (uint32_t)i * 40) / (ab_n > 1 ? 210.0f : 260.0f), ab_dir);
}

/* ------------------------------------------------------------------ History by day */
#define DAY_H 18

static int64_t hist_day_of(app *a, int i) { return (int64_t)(a->hist_when[i] / 86400); }

/* "Today", "Yesterday", "Thursday", then "Sat, Oct 18" */
static void day_label(int64_t day, int64_t today, char *out, size_t n)
{
    static const char *const WD[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    static const char *const MO[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct",
                                        "Nov", "Dec" };
    if (day == today) snprintf(out, n, "Today");
    else if (day == today - 1) snprintf(out, n, "Yesterday");
    else if (day > today - 7 && day < today) snprintf(out, n, "%s", WD[weekday(day)]);
    else {
        int y, m, d;
        civil(day, &y, &m, &d);
        snprintf(out, n, "%.3s, %s %d", WD[weekday(day)], MO[(m - 1) % 12], d);
    }
}

/* a day's tab: brass, its name on it, a rule to how many songs */
static void dio_day_tab(app *a, gfx *g, int y, const char *label, int songs)
{
    char c[24];
    snprintf(c, sizeof c, songs == 1 ? "%d song" : "%d songs", songs);
    int w = text_w(F(a, F_BOLD11), label, 0) + 14, cw = text_w(F(a, F_MONO10), c, 0);
    g_fill_a(g, 11, y + 4, w, 13, C565(0, 0, 0), 50);
    g_fill(g, 10, y + 3, w, 13, RP.key_d);
    g_fill(g, 11, y + 4, w - 2, 11, RP.key);
    g_fill(g, 11, y + 4, w - 2, 1, RP.key_l);
    txt(a, g, F_BOLD11, 17, y + 14, label, RP.ink, 0);
    g_fill_a(g, 10 + w + 6, y + 10, LCD_W - 12 - cw - 8 - (10 + w + 6), 1, C565(0, 0, 0), 60);
    txt_right(a, g, F_MONO10, LCD_W - 12, y + 14, c, RP.wsub);
}

static float hist_top;                 /* px down the days the page is scrolled */

static void dio_history(app *a, gfx *g)
{
    list_state *l = &a->ls[V_TRACKS];
    int n = a->n_tracks;
    l->n = n;
    if (!n) {
        dio_header(a, g, view_sec(a), a->tracks_title, NULL);
        txt(a, g, F_BODY10, 12, LIST_Y + 22, "Nothing here yet.", RP.wsub, 0);
        return;
    }
    l->sel = fx_clamp(l->sel, 0, n - 1);
    int64_t today = (int64_t)(plat_now() / 86400), sday = hist_day_of(a, l->sel);
    {                                                  /* the header: the day you're in, its songs */
        int lo = l->sel, hi = l->sel;
        while (lo > 0 && hist_day_of(a, lo - 1) == sday) lo--;
        while (hi + 1 < n && hist_day_of(a, hi + 1) == sday) hi++;
        char lb[32], note[48];
        day_label(sday, today, lb, sizeof lb);
        snprintf(note, sizeof note, "%s \xC2\xB7 %d", lb, hi - lo + 1);
        dio_header(a, g, view_sec(a), a->tracks_title, note);
    }
    if (a->cur_view != a->view) hist_top = 0;          /* just opened */
    /* where the one you're on is, and its day's tab if it's the day's first */
    int at = 0, sel_y = 0, sel_tab = 0;
    for (int i = 0; i <= l->sel; i++) {
        int tab = i == 0 || hist_day_of(a, i) != hist_day_of(a, i - 1);
        if (tab) at += DAY_H;
        if (i == l->sel) { sel_y = at; sel_tab = tab; }
        at += ROW_H;
    }
    const int view = BAR_Y - LIST_Y;
    if (sel_y - (sel_tab ? DAY_H : 0) < hist_top) hist_top = (float)(sel_y - (sel_tab ? DAY_H : 0));
    if (sel_y + ROW_H > hist_top + view) hist_top = (float)(sel_y + ROW_H - view);
    if (hist_top < 0) hist_top = 0;
    g_clip(g, 0, LIST_Y, LCD_W, BAR_Y);
    int y = LIST_Y - (int)hist_top;
    for (int i = 0; i < n && y < BAR_Y; i++) {
        int64_t day = hist_day_of(a, i);
        if (i == 0 || day != hist_day_of(a, i - 1)) {
            if (y + DAY_H > LIST_Y) {
                int k = i;
                while (k < n && hist_day_of(a, k) == day) k++;
                char lb[32];
                day_label(day, today, lb, sizeof lb);
                dio_day_tab(a, g, y, lb, k - i);
            }
            y += DAY_H;
        }
        if (y + ROW_H > LIST_Y) {
            uint32_t t = a->hist_when[i] % 86400, h = t / 3600;
            char note[24];
            if (a->hist_day[i] > 1)
                snprintf(note, sizeof note, "%u:%02u %s \xC3\x97%u", (unsigned)(h % 12 ? h % 12 : 12),
                         (unsigned)(t / 60 % 60), h < 12 ? "am" : "pm", (unsigned)a->hist_day[i]);
            else
                snprintf(note, sizeof note, "%u:%02u %s", (unsigned)(h % 12 ? h % 12 : 12), (unsigned)(t / 60 % 60),
                         h < 12 ? "am" : "pm");
            uint32_t idx = a->tracks[i];
            track_row(a, g, y, idx, i == l->sel, a->cur_valid && idx == a->cur, 0, note, RP.wsub, 0);
        }
        y += ROW_H;
    }
    g_noclip(g);
}
