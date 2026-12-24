/* Diorama, up close (part of app.c, after th_dio.h). Picking a thing on the desk moves the
 * camera in on it, and its page is that thing close up, under the desk's light. The case
 * opens on its parts and the Library's six sections live in them -- the listener's own
 * (a Fractal Terra, drawn from their photo looking down into it with the lid off): the Samsung
 * 990 EVO holds the Songs, the Noctua on the 9800X3D the Artists, the Corsair SF850 the Genres,
 * the RTX 5080 the Soundtracks, the riser's folded ribbon the History, the WD_BLACK SN750 (the
 * gaming drive) the Games -- and picking one moves in again. Search
 * types on the keyboard's own keycaps, Explore's shelves are posters pinned to the wall,
 * the lists sit on what they're inside (the case's aluminium, the felt mat, the wall), and
 * the picked row wears the parchment tag the things on the desk wear. Back moves the camera
 * out to where you came from. */

/* ------------------------------------------------------------------ the camera
 * Into a thing: the screen as it was, scaled up about the thing's box, then the page shows
 * through. Out of one: the page fades into the thing close up, which pulls back to the
 * whole scene. Every frame of the move is a full one (app.c keeps drawing for 750 ms
 * after a page changes). */
#define DZ_MS 460
static struct { int kind, snap; uint32_t t0; float r[4]; } dz;      /* kind: 1 in, -1 out */
static px16 dz_old[LCD_W * LCD_H], dz_new[LCD_W * LCD_H];

static void pc_bb(int p, int16_t *b);              /* a part's box in the case, cells (below) */

/* the thing on the desk a page belongs to (the home's items) */
static int dio_item_of(const app *a, int v)
{
    switch (v) {
    case V_WHEEL: return 0;
    case V_NOW: return 1;
    case V_QUEUE: case V_SAVED: return 2;
    case V_EXPLORE: return 3;
    case V_SEARCH: return 4;
    case V_TRACKS:
        return a->tracks_kind == TK_LIKED ? 6 : a->tracks_kind == TK_RESULTS ? 4 : a->tracks_kind == TK_SHELF ? 3 :
               a->tracks_kind == TK_SAVED ? 2 : 5;
    case V_SETTINGS: case V_CLOCK: case V_BT: case V_KEYS: return 7;
    default: return 5;                         /* the Library and what's in it */
    }
}

/* the part in the case a page belongs to, or -1 */
static int dio_part_of(const app *a, int v)
{
    switch (v) {
    case V_ARTISTS: return 1;
    case V_GENRES: return 2;
    case V_OST: return 3;
    case V_TRACKS: return a->tracks_kind == TK_SONGS ? 0 : a->tracks_kind == TK_HISTORY ? 4 : -1;
    case V_GAMES: return 5;
    default: return -1;
    }
}

/* a box (px) -> the screen-shaped one around it with some room, inside the screen, no
 * more than 4x */
static void dz_fit(float *r)
{
    const float A = (float)LCD_W / LCD_H;
    float cx = (r[0] + r[2]) / 2, cy = (r[1] + r[3]) / 2, w = (r[2] - r[0]) * 1.35f, h = (r[3] - r[1]) * 1.35f;
    if (w < h * A) w = h * A; else h = w / A;
    if (w < LCD_W / 4.0f) { w = LCD_W / 4.0f; h = w / A; }
    if (w > LCD_W) { w = LCD_W; h = LCD_H; }
    float x0 = cx - w / 2, y0 = cy - h / 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x0 + w > LCD_W) x0 = LCD_W - w;
    if (y0 + h > LCD_H) y0 = LCD_H - h;
    r[0] = x0; r[1] = y0; r[2] = x0 + w; r[3] = y0 + h;
}

/* a page change (app_event): which way the camera goes, and about what */
static void dio_nav(app *a, int from, int to)
{
    const int16_t *b = NULL;
    int16_t pb[4];
    int kind = 0;
    if (from == V_MENU && to != V_MENU) { kind = 1; b = dio_bb[dio_item_of(a, to) + 1]; }
    else if (to == V_MENU && from != V_MENU) { kind = -1; b = dio_bb[dio_item_of(a, from) + 1]; }
    else if (from == V_LIBRARY && dio_part_of(a, to) >= 0) { kind = 1; pc_bb(dio_part_of(a, to), pb); b = pb; }
    else if (to == V_LIBRARY && dio_part_of(a, from) >= 0) { kind = -1; pc_bb(dio_part_of(a, from), pb); b = pb; }
    if (!kind || b[2] <= b[0]) { dz.kind = 0; return; }        /* the desk not drawn yet: no move */
    for (int i = 0; i < 4; i++) dz.r[i] = 2.0f * b[i];
    dz_fit(dz.r);
    dz.kind = kind;
    dz.t0 = a->now_ms;
    dz.snap = 1;
}

/* before a frame is drawn: on a page change, keep what's on the screen (the page left) */
static void dio_pre(gfx *g)
{
    if (!dz.snap) return;
    dz.snap = 0;
    for (int y = 0; y < LCD_H; y++) memcpy(dz_old + y * LCD_W, g->px + y * g->stride, LCD_W * 2);
}

/* src seen through the box b (px) and scaled to the screen, over what's drawn by k/256 */
static void dz_blit(gfx *g, const px16 *src, const float *b, int k)
{
    int32_t sx = (int32_t)((b[2] - b[0]) / LCD_W * 65536), sy = (int32_t)((b[3] - b[1]) / LCD_H * 65536);
    int32_t x0 = (int32_t)(b[0] * 65536), yy = (int32_t)(b[1] * 65536);
    for (int y = 0; y < LCD_H; y++, yy += sy) {
        int fy = yy >> 16;
        const px16 *s = src + (fy < LCD_H ? fy : LCD_H - 1) * LCD_W;
        px16 *d = g->px + y * g->stride;
        int32_t xx = x0;
        for (int x = 0; x < LCD_W; x++, xx += sx) {
            int fx = xx >> 16;
            px16 c = s[fx < LCD_W ? fx : LCD_W - 1];
            d[x] = k >= 256 ? c : blend565(d[x], c, k);
        }
    }
}

/* after the page is drawn: the move over it */
static void dio_post(app *a, gfx *g)
{
    if (!dz.kind) return;
    float t = (float)(a->now_ms - dz.t0), b[4];
    const float full[4] = { 0, 0, LCD_W, LCD_H };
    if (t >= DZ_MS) { dz.kind = 0; return; }
    if (dz.kind > 0) {                                   /* in: the old screen scales up, the page shows through */
        float u = dr_io(t / (DZ_MS * .8f));
        for (int i = 0; i < 4; i++) b[i] = full[i] + (dz.r[i] - full[i]) * u;
        dz_blit(g, dz_old, b, 256 - (int)(256 * ez_seg(t, DZ_MS * .45f, DZ_MS)));
        return;
    }
    for (int y = 0; y < LCD_H; y++) memcpy(dz_new + y * LCD_W, g->px + y * g->stride, LCD_W * 2);
    float u = dr_io(t / DZ_MS);                          /* out: the scene, from the thing to all of it */
    for (int i = 0; i < 4; i++) b[i] = dz.r[i] + (full[i] - dz.r[i]) * u;
    dz_blit(g, dz_new, b, 256);
    int k = 256 - (int)(256 * ez_seg(t, 0, DZ_MS * .3f));  /* the page you left, fading off it */
    if (k > 0)
        for (int y = 0; y < LCD_H; y++) {
            px16 *d = g->px + y * g->stride;
            const px16 *s = dz_old + y * LCD_W;
            for (int x = 0; x < LCD_W; x++) d[x] = blend565(d[x], s[x], k);
        }
}

/* ------------------------------------------------------------------ what the pages sit on */
enum { BK_WALL, BK_ALU, BK_FELT, BK_CUP, BK_PLATE, BK_LEAF };

static int dio_bk(int sec)
{
    switch (sec) {
    case SEC_LIBRARY: case SEC_HISTORY: case SEC_GAMES:
        return BK_ALU;                                   /* inside the case */
    case SEC_GENRES: case SEC_OSTS: return BK_WALL;     /* the crate of records on the wall (th_dio_crate.h) */
    case SEC_SONGS: case SEC_ARTISTS: return BK_WALL;   /* the address book on the desk (th_dio_lists.h) */
    case SEC_SEARCH: return BK_PLATE;                    /* inside the keyboard */
    case SEC_QUEUE: return BK_CUP;                       /* inside the headphones */
    case SEC_LIKED: return BK_LEAF;                      /* the pothos, up close */
    default: return BK_WALL;
    }
}

static px16 dio_bk_cell(int bk, int x, int y)
{
    uint32_t h = pet_hash((uint32_t)(x * 131 + y * 977));
    switch (bk) {
    case BK_ALU: {                                       /* brushed: a faint grain along it */
        uint32_t s = pet_hash((uint32_t)(y * 7919 + x / 37));
        return s % 9 == 0 ? H(0xc8c9c5) : h % 29 == 0 ? H(0xc6c7c3) : H(0xcccdc9);
    }
    case BK_FELT: return h % 7 == 0 ? H(0x9b9a95) : h % 11 == 0 ? H(0xb2b1ac) : H(0xa7a6a1);
    case BK_CUP: {                                       /* the white Scape's earcup: its cushion, the knit, the driver */
        int ex = x < 5 ? 5 - x : x > 154 ? x - 154 : 0, ey = y < 4 ? 4 - y : y > 101 ? y - 101 : 0, e = ex > ey ? ex : ey;
        if (e) return e > 3 ? H(0xbdbdb9) : e > 1 ? H(0xe9e9e6) : H(0xd6d6d2);
        float dx = x + .5f - 132, dy = y + .5f - 56, d = sqrtf(dx * dx + dy * dy);
        px16 c = ((x + (y >> 1)) & 3) == 0 ? H(0xc4c4c0) : H(0xcfcfcb);
        if (d < 46) {
            if (d > 44) c = H(0xb2b2ae);                                 /* the driver's rim */
            else if (d > 34) c = ((int)d & 1) ? H(0xc8c8c4) : H(0xbcbcb8);   /* the surround */
            else if (d > 13) c = d > 33 ? H(0xb6b6b2) : H(0xc6c6c2);    /* the cone */
            else c = d < 10 && dx < -2 && dy < -2 ? H(0xe2e2df) : H(0xd5d5d1);   /* the dome */
            if (((x ^ y) & 1) == 0 && d < 44) c = blend565(c, H(0x9a9a96), 70);   /* the mesh over it */
        }
        return c;
    }
    case BK_PLATE: {                                     /* the keyboard's plate, a switch in each hole */
        static const int8_t off[6] = { 0, 4, 6, 9, 3, 0 };
        int row = y / 10, ry = y % 10, rx = (x + off[row % 6]) % 10;
        px16 c = pet_hash((uint32_t)(y * 7919 + x / 41)) % 9 == 0 ? H(0xbcbdb9) : H(0xc4c5c1);
        if (rx >= 1 && rx <= 8 && ry >= 1 && ry <= 8) {                  /* faint: lists sit on it */
            c = rx == 1 || ry == 1 ? H(0xb3b4b0) : H(0xbabbb7);
            if ((rx == 4 || rx == 5) && (ry == 4 || ry == 5)) c = H(0xc7aaa5);   /* the stem */
        }
        return c;
    }
    case BK_LEAF: {                                      /* a golden pothos leaf: midrib, veins, gold streaks */
        float u = (x - 10) * .8f + (106 - y) * .6f, v = (10 - x) * .6f + (106 - y) * .8f, av = fabsf(v);
        float t = u / 205, w = t > 0 && t < 1 ? 66 * sqrtf(sinf(3.1416f * t)) : 0;   /* its outline */
        if (av > w) return pet_hash((uint32_t)(x * 131 + y * 977)) % 5 == 0 ? H(0x86ad62) : H(0x7ea65a);
        if (av > w - 1.5f) return H(0x9cbf74);
        px16 c = H(0xb8cf8c);
        if (pet_hash((uint32_t)((int)(u / 6) * 131 + (int)((v + 200) / 3))) % 7 == 0) c = H(0xd6d69a);
        if (dmod(u - av * .9f, 16) < 1.0f && av > 2) c = H(0xcadc9e);
        if (av < 1.5f) c = H(0xdfe8b8);
        else if (av < 2.5f) c = H(0xa9c27c);
        return c;
    }
    default: return h % 19 == 0 ? DC_WALL2 : DC_WALL;
    }
}

/* the light on a close-up: the room's, the lamp from the right after dark */
static void dio_close_light(app *a)
{
    dio_lights(a->cur_valid && a->ps.playing);
    dl.close = 1;
}

static void dio_clock_page(app *a, gfx *g);                  /* th_dio_in.h */

/* what a close-up page sits on, lit, drawn once and kept until the light or the page's
 * surface changes (the H2 has no float unit: the leaf or the earcup cell by cell, every
 * frame, made the lists drag). One screen's worth, shared with the clock (th_dio_in.h) */
static px16 in_bg[LCD_W * LCD_H];
static int in_key = -1;
static const int PO_X[2] = { 5, 83 }, PO_Y = 19;     /* Explore's posters, cells */

static void dio_page(app *a, gfx *g)
{
    if (a->view == V_MENU || a->view == V_LIBRARY) return;    /* the desk, the case: drawn whole */
    if (a->view == V_WHEEL) { dio_clock_page(a, g); return; } /* inside the clock */
    if (a->view == V_WHEEL || a->view == V_NOW || a->view == V_CLOCK || a->view == V_BT) { px_page(a, g); return; }
    int bk = dio_bk(view_sec(a));
    dio_close_light(a);
    int posters = a->view == V_EXPLORE && a->cr[CK_EXPLORE].n == 2;   /* its two shelves: the posters */
    int key = 0x10000 | posters << 15 | bk << 12 | rp_k;
    if (key != in_key) {
        gfx b;
        g_init(&b, in_bg, LCD_W, LCD_H, LCD_W);
        for (int y = 0; y < DH; y++) {
            for (int x = 0; x < DW; x++) ck_point(&b, x, y, dio_lit(dio_bk_cell(bk, x, y), x, y));
            if ((y & 15) == 15) plat_yield();
        }
        for (int s = 0; posters && s < 2; s++) {
            const char *map = s ? &PO_HK[0][0] : &PO_SK[0][0];
            const px16 *pal = s ? PO_HK_PAL : PO_SK_PAL;
            int x0 = PO_X[s], st = (int)sizeof PO_SK[0];
            for (int y = 0; y < 84; y++)                 /* its shadow on the wall, then it */
                for (int x = 0; x < 72; x++) {
                    int sx = x0 + x + 1, sy = PO_Y + y + 1;
                    if (x == 71 || y == 83) ck_point(&b, sx, sy, dio_lit(blend565(dio_bk_cell(bk, sx, sy), 0, 90), sx, sy));
                    char c = map[y * st + x];
                    ck_point(&b, x0 + x, PO_Y + y, dio_lit(pal[c <= '9' ? c - '0' : c - 'a' + 10], x0 + x, PO_Y + y));
                }
        }
        in_key = key;
    }
    for (int y = 0; y < 2 * DH; y++) memcpy(g->px + y * g->stride, in_bg + y * LCD_W, LCD_W * 2);
}

/* ------------------------------------------------------------------ the header: the thing's tag */
/* each section's thing, small (10 x 9 cells) */
static const char *const DS_SSD[9] = { "..........", "..........", "..........", "gkkkkkkkkk", "gkwwwwkKks",
                                       "gkkkkkkkkk", "..........", "..........", ".........." };
static const char *const DS_RAM[9] = { "..........", "..........", "wkkkkkkkkw", "wkkWWkkkkw", "wkkkkkkkkw",
                                       ".gggggggg.", "..........", "..........", ".........." };
static const char *const DS_CASE[9] = { ".SSSSSSS..", ".SwwwwwS..", ".SwWwWwS..", ".SwwwwwS..", ".SwWwWwS..",
                                        ".SwwwwwS..", ".SwwwwwS..", ".uuuuuuu..", ".........." };
static const char *const DS_KEY[9] = { "..........", ".WWWWWWWW.", ".WwwwwwwW.", ".WwwkkwwW.", ".WwkwwkwW.",
                                       ".WwkkkkwW.", ".WWWWWWWW.", ".KKKKKKKK.", ".........." };
static const char *const DS_POSTER[9] = { ".nnnnnnnn.", ".nwnnnnwn.", ".nwwnnwwn.", ".nwwwwwwn.", ".nwkwwkwn.",
                                          ".nwkwwkwn.", ".nnwwwwnn.", ".nnnnnnnn.", ".........." };
static const char *const DS_PHONES[9] = { "...WWWW...", "..W....W..", ".W......W.", ".W......W.", "ww......ww",
                                          "ww......ww", "ww......ww", "..........", ".........." };
static const char *const DS_LEAF[9] = { "....l.....", "...lLl....", "..lLLLl...", "..lLdLl...", "..lLdLl...",
                                        "...ldl....", "....d.....", "....d.....", ".........." };
static const char *const DS_H2[9] = { "..SSSSSS..", "..SnnnnS..", "..SnnnnS..", "..SSSSSS..", "..SSKKSS..",
                                      "..SKSSKS..", "..SSKKSS..", "..SSSSSS..", ".........." };
static const char *const DS_CLOCK[9] = { "...WWWW...", "..WwwwwW..", ".WwwwkwwW.", ".Wwwwkwww.", ".WwwwkkkW.",
                                         ".WwwwwwwW.", "..WwwwwW..", "...WWWW...", ".........." };
static const char *const DS_CRATE[9] = { "....y.....", ".o..y.l...", ".o.nyyl.W.", ".oonyylWW.", "uuuuuuuuuu",
                                         "uuuuuuuuuu", "uuukkkkuuu", "uuuuuuuuuu", ".........." };
static const char *const DS_BOOK[9] = { "..........", ".WWWW.WWW.", "WwwwwWwwwW", "WwkkwWkkwW", "WwwwwWwwwW",
                                        "WwkkwWkkwW", "WwwwwWwwwW", "uuuuuuuuuu", ".........." };
static const char *const DS_MON[9] = { "kkkkkkkkkk", "knnnnnnnnk", "knnnnnnnnk", "knnnnnnnnk", "kkkkkkkkkk",
                                       "....kk....", "...kkkk...", "..........", ".........." };

static void dio_spr(gfx *g, int x0, int y0, int sec)
{
    const char *const *m;
    switch (sec) {
    case SEC_GAMES: m = DS_SSD; break;
    case SEC_SONGS: case SEC_ARTISTS: m = DS_BOOK; break;
    case SEC_GENRES: case SEC_OSTS: m = DS_CRATE; break;
    case SEC_HISTORY: m = DS_RAM; break;
    case SEC_LIBRARY: m = DS_CASE; break;
    case SEC_SEARCH: m = DS_KEY; break;
    case SEC_EXPLORE: m = DS_POSTER; break;
    case SEC_QUEUE: case SEC_BT: m = DS_PHONES; break;
    case SEC_LIKED: m = DS_LEAF; break;
    case SEC_WHEEL: case SEC_CLOCK: m = DS_CLOCK; break;
    case SEC_NOW: m = DS_MON; break;
    default: m = DS_H2; break;
    }
    static const char K[] = "kKsSwWgynlLduo";
    const px16 C[] = { H(0x1f2023), H(0x45484d), H(0xb9bcc0), H(0xdfe1e3), DC_WHITE, H(0xc9c8c2), H(0xc9a64a),
                       H(0xe8b84a), DC_NAVY, RP_DAY.leaf, RP_DAY.leaf_l, RP_DAY.leaf_d, H(0x6b4a32), H(0xe2732a) };
    for (int r = 0; r < 9; r++)
        for (int q = 0; m[r][q]; q++) {
            const char *k = strchr(K, m[r][q]);
            if (k && m[r][q] != '.') ck_point(g, x0 + q, y0 + r, nightc(C[k - K]));
        }
}

/* a parchment tag (the desk's): its walnut edge, px */
static void dio_tag(gfx *g, int x, int y, int w, int h)
{
    g_fill_a(g, x + 2, y + 2, w, h, C565(0, 0, 0), 60);
    g_fill(g, x, y, w, h, RP.walnut_d);
    g_fill(g, x + 1, y + 1, w - 2, h - 2, RP.parch);
}

static void dio_header(app *a, gfx *g, int sec, const char *title, const char *right)
{
    char t[64];
    snprintf(t, sizeof t, "%s", title);
    int tw = text_w(F(a, F_SEMI12), t, 0);
    if (tw > 170) tw = 170;
    dio_tag(g, 3, 3, 36 + tw + 10, 24);
    dio_spr(g, 5, 4, sec);
    txt_fit(a, g, F_SEMI12, 36, 20, t, 170, RP.ink, 0);
    int bl = px_battery(a, g, LCD_W - 8, 17, sec == SEC_LIBRARY ? RP_DAY.cream : RP.wink);
    px_time(a, g, bl - 10, 17, sec == SEC_LIBRARY ? RP_DAY.cream : RP.wink);
    if (right) {                      /* between the tag and the time, shortened to fit, or not at all */
        char s[16], r[64];
        clock_text(s, sizeof s);
        int xr = bl - 10 - text_w(F(a, F_MONO10), s, 0) - 10, room = xr - (3 + 36 + tw + 10 + 8);
        if (room >= 40) {
            text_fit(F(a, F_MONO10), right, room, 0, r, sizeof r);
            txt_right(a, g, F_MONO10, xr, 17, r, RP.wsub);
        }
    }
}

/* ------------------------------------------------------------------ rows, labels, buttons */
static row_ink dio_row(app *a, gfx *g, int y, int h, int state)
{
    row_ink k = { RP.wink, RP.wsub, RP.wsub, RP.wacc, 0 };
    if (state & ROW_FOCUS) {                             /* the parchment tag, sliding to it */
        float cy = cursor_y(a, y);
        int top = (int)lrintf(cy);
        int sv[2];
        cursor_clip(g, y, y + h + 2, sv);                 /* its shadow too */
        dio_tag(g, 6, top + 1, LCD_W - 14, h - 2);
        if (state & ROW_ADJ) g_fill(g, 7, top + 2, 4, h - 4, H(0xe2732a));
        cursor_unclip(g, sv);
        ck_pointer(g, 0, top + h / 2, a->now_ms, RP.walnut_d, RP.cream);
        if (cy > y - 8 && cy < y + 8) { k.fg = RP.ink; k.sub = RP.sub; k.note = RP.ink; k.accent = RP.ink; k.on = 1; }
        return k;
    }
    if (state & ROW_LIVE) g_fill(g, 4, y + 5, 3, h - 10, H(0xe2732a));   /* what's on: the orange key */
    g_fill_a(g, 10, y + h - 1, LCD_W - 20, 1, C565(0, 0, 0), 34);         /* a seam under the row */
    if (state & ROW_DIM) k.fg = RP.wsub;
    return k;
}

static void dio_label(app *a, gfx *g, int x, int yb, const char *s, px16 c, int big, int maxw)
{
    txt_fit(a, g, big ? F_SEMI12 : F_SEMI11, x, big ? yb - 4 : yb, s, maxw, c, 0);
}

/* a keycap like the keyboard's: its top, its side below, an edge; px */
static void dio_cap(gfx *g, int x, int y, int w, int h, px16 top, px16 side)
{
    g_fill_a(g, x + 1, y + 2, w, h, C565(0, 0, 0), 70);
    g_fill(g, x, y, w, h, nightc(H(0x6d6c67)));
    g_fill(g, x + 1, y + 1, w - 2, h - 2, nightc(side));
    g_fill(g, x + 2, y + 1, w - 4, h - 5, nightc(top));
}

static void dio_button(app *a, gfx *g, int x, int y, int w, int h, int sym, const char *label, int foc, int kind)
{
    (void)kind;
    px16 top = foc ? H(0xe2732a) : DC_WHITE, side = foc ? H(0xa8501c) : H(0xc9c8c2);
    px16 ink = foc ? DC_WHITE : H(0x3a3a40);
    dio_cap(g, x + 4, y, w - 4, h, top, side);
    int s = h - 12;
    ck_sym(g, sym, x + 14 + s / 2, y + (h - 3) / 2, s, nightc(ink), nightc(top), 0, 1);
    txt_fit(a, g, F_SEMI11, x + 22 + s, y + h / 2 + 2, label, w - s - 30, nightc(ink), 0);
    if (foc) ck_pointer(g, 0, y + h / 2, a->now_ms, RP.walnut_d, RP.cream);
}

/* Search's letters, on keycaps: letters white, space the yellow bar, delete a grey
 * modifier, "to the results" the orange enter; the one you're on stands up */
static void dio_key(app *a, gfx *g, int x, int y, int w, int h, const char *label, int special, int foc, int dist)
{
    int sym = !(label && label[0]);
    px16 top = DC_WHITE, side = H(0xc9c8c2), ink = H(0x3a3a40);
    if (sym && special == 1) { top = H(0xe8b84a); side = H(0xb98e33); }
    else if (sym && special == 2) { top = H(0xbdbcb6); side = H(0x8d8c86); }
    else if (sym) { top = H(0xe2732a); side = H(0xa8501c); ink = DC_WHITE; }
    int up = foc ? 3 : 0;
    if (foc) {
        g_fill(g, x - 3, y - up - 3, w + 6, h + 6, RP.walnut_d);
        g_fill(g, x - 2, y - up - 2, w + 4, h + 4, RP.cream);
    }
    dio_cap(g, x, y - up, w, h, top, side);
    if (dist > 3) ink = blend565(ink, top, 120);
    if (!sym) {
        int lw = text_w(F(a, F_SEMI12), label, 0);
        txt(a, g, F_SEMI12, x + (w - lw) / 2, y - up + h / 2 + 2, label, nightc(ink), 0);
    } else
        ck_sym(g, special == 1 ? SYM_STOP : special == 2 ? SYM_PREV : SYM_NOW, x + w / 2, y - up + (h - 3) / 2, 12,
               nightc(ink), nightc(top), 0, 1);
}

/* Explore: each shelf is a row of prints pinned to the wall, its name on the left */
static void dio_prints(app *a, gfx *g, int y0, int h, const char *name, const char *sub, const char *count,
                       const uint32_t *items, int n, int foc)
{
    if (foc) {
        int w = text_w(F(a, F_SEMI12), name, 0) + 14;
        dio_tag(g, 6, y0 + 4, w > 124 ? 124 : w, 20);
        ck_pointer(g, 0, y0 + 14, a->now_ms, RP.walnut_d, RP.cream);
    }
    txt_fit(a, g, F_SEMI12, 12, y0 + 18, name, 112, foc ? RP.ink : RP.wink, 0);
    char lines[2][TEXT_LINE_MAX];
    int nl = text_wrap(F(a, F_BODY10), sub, 116, 2, 0, lines);
    for (int i = 0; i < nl; i++) txt(a, g, F_BODY10, 12, y0 + 34 + 11 * i, lines[i], RP.wsub, 0);
    char c[24];
    snprintf(c, sizeof c, "%s songs", count);
    if (nl < 2) txt(a, g, F_MONO10, 12, y0 + 34 + 11 * nl, c, RP.wsub, 0);
    int ps = h - 14;
    if (ps > 42) ps = 42;
    int py = y0 + (h - ps) / 2 + 1 - (foc ? 1 : 0);
    for (int i = 0, x = 136; i < n && x + ps <= LCD_W - 4; i++, x += ps + 5) {
        g_fill_a(g, x + 2, py + 3, ps, ps, C565(0, 0, 0), foc ? 90 : 60);
        g_fill(g, x, py, ps, ps, nightc(H(0xf2efe7)));                  /* the print's white edge */
        cover(a, g, items[i], ART_S, x + 2, py + 2, ps - 4);
        g_fill_a(g, x + ps / 2 - 6, py - 3, 12, 6, nightc(H(0xe6dcc0)), 200);  /* a bit of tape */
    }
}

/* ------------------------------------------------------------------ the Library: inside the case
 * The Terra with its lid off, seen from above, as the listener's photo of it shows (2026-10-25;
 * the old one, opened out like a book, "the layout and actual look of the stuff just don't make
 * sense"): the RTX 5080 down the left, the riser's red end on it and its ribbon folded over to
 * the board, the spine with the 990 EVO at the top and the SN750 under the ribbon, the Noctua
 * top right (its fan side-on, the heatsink's six pipe ends), the SF850 bottom right with its
 * lead looping into it. Drawn in screen pixels, not the desk's cells: it's small. Beside it
 * the sections as parchment cards, each with three covers of what's in it; the one picked
 * lifts, and its part in the case stays lit while the rest dims. */
#define PCW 98
#define PCH 164
#define PC_X 6
#define PC_Y 35
static px16 pc_px[PCH][PCW];
static int pc_built;
static const int16_t PT_PX[N_LIB][4] = {       /* each part's box in the case, px (inclusive) */
    { 37, 10, 63, 21 },                        /* the 990 EVO */
    { 64, 23, 93, 83 },                        /* the Noctua */
    { 44, 77, 90, 150 },                       /* the SF850 */
    { 4, 10, 37, 150 },                        /* the RTX 5080 */
    { 9, 21, 69, 50 },                         /* the riser, its ribbon */
    { 38, 51, 60, 65 },                        /* the SN750 */
};
static const char *const PT_SAYS[N_LIB] = { "Play: every song, A to Z", "Play: the people who made them",
                                            "Play: what kind of music", "Play: games and films, series by series",
                                            "Play: what you've played, newest first",
                                            "Beat Orbit and the Fishing Hole" };

static void pr(int x0, int y0, int x1, int y1, px16 c)
{
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < PCH; y++)
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < PCW; x++) pc_px[y][x] = c;
}

static void pc_case(void)
{
    const int W = PCW, Hh = PCH;
    const px16 SILV = H(0xcfcbc1), SILV_D = H(0xa9a59b), SILV_L = H(0xe6e2d8), BLK = H(0x141517),
               BLK2 = H(0x1e1f22), BLK3 = H(0x2b2c30), TAN = H(0xddcbab), TAN_D = H(0xbfa985),
               BROWN = H(0x6b4636), RED = H(0xb4524c), RED_D = H(0x8a3a36), DOT = H(0x8d8f8d),
               SCREW = H(0x4a4b50), LEAD = H(0x0b0b0c), EDGE = H(0x3a3b40), PALE = H(0xd9d9d4);
    /* the aluminium shell, its slatted sides, the brackets at either end */
    pr(0, 0, W - 1, Hh - 1, SILV);
    pr(0, 0, 1, Hh - 1, SILV_L);
    pr(W - 2, 0, W - 1, Hh - 1, SILV_D);
    pr(3, 3, W - 4, Hh - 4, BLK);
    for (int y = 60; y < Hh - 14; y += 3) { pr(3, y, 4, y, SILV_D); pr(W - 6, y, W - 4, y, SILV_D); }
    pr(3, 3, W - 4, 8, BLK3);
    for (int x = 22; x < 46; x += 4) pr(x, 5, x, 5, DOT);
    for (int k = 0; k < 2; k++) {
        int x = k ? W - 22 : 7;
        pr(x, 5, x + 3, 6, SCREW); pr(x + 1, 4, x + 2, 7, SCREW);
    }
    pr(3, Hh - 15, W - 4, Hh - 4, BLK3);
    for (int x = 40; x < 64; x += 3) pr(x, Hh - 13, x, Hh - 13, DOT);
    pr(46, Hh - 10, 58, Hh - 8, DOT);                                  /* the spine's slider */
    pr(37, Hh - 11, 39, Hh - 7, SCREW); pr(36, Hh - 10, 40, Hh - 8, SCREW);
    pr(10, Hh - 10, 22, Hh - 8, BLK);
    /* the RTX 5080 from above: its black edge, then its silver end, a fan beside it */
    pr(5, 10, 35, 86, BLK2);
    for (int x = 20; x < 35; x += 3) pr(x, 60, x, 86, BLK3);
    pr(7, 87, 31, 148, SILV);
    pr(7, 87, 31, 88, SILV_L);
    pr(30, 89, 31, 148, SILV_D);
    pr(32, 90, 36, 146, BLK3);
    for (int d = 100; d <= 260; d += 2) {
        float r = d * 0.017453f;
        int x = (int)(35.5f + 7 * cosf(r)), y = (int)(118.5f + 26 * sinf(r));
        pr(x, y, x, y, EDGE);
    }
    /* the riser: its red end on the card, the ribbon folded four times across to the board */
    pr(10, 23, 16, 61, RED);
    pr(15, 23, 16, 61, RED_D);
    pr(10, 40, 11, 42, BLK2);
    pr(17, 25, 34, 60, H(0x0c0c0d));
    for (int i = 0; i < 4; i++) {
        int y = 22 + i * 8;
        pr(35, y, 67, y, EDGE); pr(35, y + 8, 67, y + 8, EDGE);
        pr(34, y + 1, 34, y + 7, EDGE); pr(68, y + 1, 68, y + 7, EDGE);
        pr(35, y + 1, 67, y + 7, H(0x1a1b1e));
    }
    /* the spine: the board's edge, the 990 EVO at the top, the SN750 under the ribbon */
    pr(36, 10, 38, 150, BLK3);
    pr(39, 12, 39, 84, H(0x9a8d3a));
    pr(41, 11, 62, 20, H(0xd7d9da));
    pr(41, 11, 62, 12, H(0xf2f3f3));
    pr(39, 13, 41, 18, H(0xc9a440));
    pr(40, 53, 58, 63, H(0x1b1c1f));
    pr(42, 55, 50, 58, PALE);
    pr(54, 53, 58, 59, RED);
    for (int y = 67; y <= 77; y += 5) {                                /* connectors, their pins */
        pr(41, y, 50, y + 3, BLK3);
        pr(44, y + 1, 44, y + 1, PALE); pr(47, y + 1, 47, y + 1, PALE);
    }
    /* the Noctua: its fan side-on (the blades, pc_live), the heatsink, six pipe ends, the fins */
    pr(66, 24, 76, 82, TAN);
    pr(66, 24, 67, 82, TAN_D);
    pr(77, 27, 89, 82, H(0xc3c5c3));
    static const int8_t PIPE[6] = { 31, 39, 45, 54, 61, 70 };
    for (int k = 0; k < 6; k++) {
        int y = PIPE[k];
        pr(81, y, 83, y + 4, H(0x8b8d8b)); pr(80, y + 1, 84, y + 3, H(0x8b8d8b));
        pr(81, y + 1, 83, y + 3, H(0xe8eae8));
    }
    for (int y = 28; y < 82; y += 2) pr(86, y, 91, y, H(0x9da09e));
    pr(66, 10, 76, 22, H(0xc9c1b1));                                   /* the fan clip's top */
    /* a Noctua case fan side-on, between the card and the supply */
    pr(38, 95, 43, 146, H(0x24252a));
    for (int y = 100; y <= 126; y += y == 100 ? 12 : 14) { pr(39, y, 42, y + 7, TAN); pr(40, y + 3, 40, y + 3, BROWN); }
    /* the SF850: its hex mesh, its light, the lead looping in, the switch */
    pr(45, 78, 89, 149, H(0x18191c));
    pr(45, 78, 89, 79, EDGE);
    for (int y = 82; y < 146; y += 3)
        for (int x = 48 + (y / 3 % 2); x < 88; x += 3) pr(x, y, x, y, H(0x34353a));
    pr(74, 82, 83, 91, H(0xd8dde6));
    pr(76, 83, 76, 83, H(0x5577cc)); pr(80, 86, 80, 86, H(0x5577cc));
    pr(53, 79, 57, 131, LEAD);
    for (int y = 131; y <= 141; y++)                                   /* the loop's bottom */
        for (int x = 53; x <= 70; x++) {
            float dx = x + .5f - 61.5f, dy = y + .5f - 131.5f;
            float o = dx * dx / (8.5f * 8.5f) + dy * dy / (9.5f * 9.5f), i = dx * dx / (3.6f * 3.6f) + dy * dy / (4.6f * 4.6f);
            if (o <= 1 && i > 1) pr(x, y, x, y, LEAD);
        }
    pr(66, 124, 70, 131, LEAD);
    pr(53, 81, 53, 129, EDGE);
    pr(63, 110, 73, 125, LEAD);
    pr(63, 110, 73, 111, EDGE);
    pr(78, 124, 85, 137, LEAD);
    pr(81, 126, 82, 126, PALE); pr(81, 129, 82, 129, PALE); pr(80, 127, 80, 128, PALE); pr(83, 127, 83, 128, PALE);
    pr(81, 132, 81, 135, PALE);
    pr(80, 112, 80, 112, H(0xe8e8e4)); pr(81, 111, 81, 111, H(0xe8e8e4)); pr(82, 112, 82, 112, H(0xe8e8e4));
    pr(77, 117, 86, 117, H(0x77787c));                                 /* "// SF850" */
}

/* a case pixel on the screen: under the room's light, dimmed unless it's the picked part's */
static px16 pc_ink(px16 c, int x, int y, int sel)
{
    const int16_t *b = PT_PX[sel];
    c = dio_lit(c, (PC_X + x) >> 1, (PC_Y + y) >> 1);
    return x >= b[0] && x <= b[2] && y >= b[1] && y <= b[3] ? c : blend565(c, 0, 84);
}

static void pc_put(gfx *g, int x, int y, px16 c, int sel)
{
    g->px[(PC_Y + y) * g->stride + PC_X + x] = pc_ink(c, x, y, sel);
}

/* the camera's box for part p (cells) */
static void pc_bb(int p, int16_t *b)
{
    const int16_t *r = PT_PX[p];
    b[0] = (int16_t)((PC_X + r[0]) / 2); b[1] = (int16_t)((PC_Y + r[1]) / 2);
    b[2] = (int16_t)((PC_X + r[2] + 2) / 2); b[3] = (int16_t)((PC_Y + r[3] + 2) / 2);
}

/* three covers for each card, worked out once (the library doesn't change while it runs):
 * your most played songs, your most played artists (each one's most played song), the first
 * genres' and soundtracks' first songs; History's are read each time */
static uint32_t pc_cov[N_LIB][3];
static int pc_ncov[N_LIB], pc_picked;

static void pc_top(uint32_t *idx, int *sc, int *n, uint32_t v, int s)
{
    if (s <= 0) return;
    int at = *n < 3 ? (*n)++ : (sc[2] < s ? 2 : -1);
    if (at < 0) return;
    idx[at] = v; sc[at] = s;
    for (; at > 0 && sc[at] > sc[at - 1]; at--) {
        uint32_t t = idx[at]; idx[at] = idx[at - 1]; idx[at - 1] = t;
        int u = sc[at]; sc[at] = sc[at - 1]; sc[at - 1] = u;
    }
}

static void pc_covers(app *a)
{
    if (!pc_picked) {
        pc_picked = 1;
        int ss[3], sa[3], ns = 0, na = 0;
        uint32_t n = lib_n(a->L), nar = lib_n_artists(a->L);
        for (uint32_t ar = 0; ar < nar; ar++) {
            uint32_t fi, c, best = LIB_NONE;
            int tot = 0, bs = 0;
            lib_artist(a->L, ar, &fi, &c);
            for (uint32_t i = 0; i < c && fi + i < n; i++) {
                int s = brain_ytm_plays(fi + i) + brain_play_count(fi + i);
                tot += s;
                if (s > bs) { bs = s; best = fi + i; }
                pc_top(pc_cov[0], ss, &ns, fi + i, s);
            }
            if (best != LIB_NONE) pc_top(pc_cov[1], sa, &na, best, tot);
        }
        pc_ncov[0] = ns; pc_ncov[1] = na;
        static const int CK[2] = { CK_GENRE, CK_OST };
        for (int k = 0; k < 2; k++) {
            int m = 0;
            for (uint32_t i = 0; i < a->cr[CK[k]].n && m < 3; i++)
                m += crate_members(&a->cr[CK[k]], i, 0, &pc_cov[2 + k][m], 1);
            pc_ncov[2 + k] = m;
        }
    }
    pc_ncov[4] = brain_history(pc_cov[4], 3);
}

/* what moves in the case: the Noctua's blades going by (faster with music), every frame */
static void pc_live(app *a, gfx *g, uint32_t now)
{
    int sel = fx_clamp(a->ls[V_LIBRARY].sel, 0, N_LIB - 1);
    int playing = a->cur_valid && a->ps.playing;
    int o = (int)(now / (playing ? 90 : 400) % 7);
    for (int y = 24; y <= 82; y++) {
        int m = ((y - 28 - o) % 7 + 7) % 7;
        int bx = m == 0 ? 70 : m == 1 || m == 2 ? 71 : m == 3 ? 72 : -1;
        for (int x = 68; x <= 76; x++) pc_put(g, x, y, x == bx ? H(0x6b4636) : H(0xddcbab), sel);
    }
}

static void dio_pc(app *a, gfx *g, const mtile *tl, int sel)
{
    dio_close_light(a);
    dio_screen_on = 1;
    drect(0, 0, DW, DH, H(0x2a1d14), DO_NONE);                        /* the desk under it */
    dio_paint(g, 0);
    if (!pc_built) { pc_case(); pc_built = 1; }
    g_fill_a(g, PC_X + 2, PC_Y + 2, PCW, PCH, C565(0, 0, 0), 70);
    for (int y = 0; y < PCH; y++) {
        for (int x = 0; x < PCW; x++) pc_put(g, x, y, pc_px[y][x], sel);
        if ((y & 31) == 31) plat_yield();
    }
    const int16_t *b = PT_PX[sel];
    int bx = PC_X + b[0] - 2, by = PC_Y + b[1] - 2, bw = b[2] - b[0] + 5, bh = b[3] - b[1] + 5;
    px16 org = H(0xe2732a);
    g_fill(g, bx, by, bw, 2, org); g_fill(g, bx, by + bh - 2, bw, 2, org);
    g_fill(g, bx, by, 2, bh, org); g_fill(g, bx + bw - 2, by, 2, bh, org);
    /* the cards */
    pc_covers(a);
    for (int i = 0; i < N_LIB; i++) {
        int x = 110 + (i % 2) * 104, y = 37 + (i / 2) * 53, w = 101, h = 49, pick = i == sel;
        if (pick) y -= 2;
        g_fill_a(g, x + 2, y + 2, w, h, C565(0, 0, 0), 60);
        g_fill(g, x, y, w, h, pick ? org : RP.walnut_d);
        g_fill(g, x + 1, y + 1, w - 2, h - 2, pick ? blend565(RP.parch, DC_WHITE, 90) : RP.parch);
        if (pick) g_fill(g, x + 1, y + 1, w - 2, 2, org);
        const char *v = tl[i].value;
        int cw = 0;
        if (v && v[0] >= '0' && v[0] <= '9') {                         /* the count, not "newest first" */
            char c[16];
            int k = 0;
            while (v[k] && v[k] != ' ' && k < 15) { c[k] = v[k]; k++; }
            c[k] = 0;
            cw = text_w(F(a, F_MONO10), c, 0) + 4;
            txt_right(a, g, F_MONO10, x + w - 5, y + 15, c, RP.sub);
        }
        txt_fit(a, g, F_SEMI11, x + 5, y + 15, tl[i].label, w - 10 - cw, RP.ink, 0);
        if (i == 5) {                                                   /* Games: the two of them */
            ck_sym(g, SYM_ORBIT, x + 18, y + 33, 18, RP.ink, RP.parch, 0, 1);
            ck_sym(g, SYM_FISH, x + 44, y + 33, 18, RP.ink, RP.parch, 0, 1);
            continue;
        }
        for (int k = 0; k < pc_ncov[i]; k++) {
            g_fill(g, x + 5 + k * 25, y + 20, 25, 25, RP.walnut_d);
            cover(a, g, pc_cov[i][k], ART_S, x + 6 + k * 25, y + 21, 23);
        }
    }
    txt_fit(a, g, F_BODY10, 110, 204, PT_SAYS[sel], LCD_W - 116, H(0xbfb4a4), 0);
    dio_header(a, g, SEC_LIBRARY, "Library", NULL);
    for (int y = 0; y < BAR_Y; y++) memcpy(dio_bg + y * LCD_W, g->px + y * g->stride, LCD_W * 2);
    dio_ok = 1;
    petl.live = 1;
    petl.view = V_LIBRARY;
    pc_live(a, g, a->now_ms);
    draw_nowbar(a, g);
}

/* ------------------------------------------------------------------ Now playing, on the monitor
 * Picking the monitor moves the camera into it, so the page is its screen (2026-10-18; the
 * listener: song names cut off on the monitor and on Room's Now playing, which Diorama used,
 * "we have lots of room on screen, show the full song name and other details"): the cover, the
 * title whole -- the biggest type it fits in, down to small over six lines -- the artist, the
 * genre; how far in; why it's on; what you know about it (liked, how often you've played it,
 * its tempo, the colour the wall is in for it); what's next. The bezel round it, the power
 * light under it, as on the desk. */
/* a tag on the screen, the parchment ones the things on the desk wear */
static void dio_chip(app *a, gfx *g, int *x, int y, int x1, const char *s, px16 swatch, px16 swatch2)
{
    int w = text_w(F(a, F_BODY10), s, 0) + (swatch ? 26 : 14) + (swatch2 ? 9 : 0);
    if (*x + w > x1) return;                                 /* no room left on the row */
    g_fill(g, *x, y, w, 16, RP_DAY.walnut_d);
    g_fill(g, *x + 1, y + 1, w - 2, 14, RP_DAY.parch);
    int tx = *x + 7;
    if (swatch) { g_fill(g, tx, y + 4, 8, 8, swatch); tx += 12; }
    if (swatch2) { g_fill(g, tx - 3, y + 4, 8, 8, swatch2); tx += 9; }
    txt(a, g, F_BODY10, tx, y + 12, s, RP_DAY.ink, 0);
    *x += w + 5;
}

/* Now playing: the monitor up close. The cover is its wallpaper (dimmed, so the words read)
 * and, framed on it, the cover itself, sharp -- it's a screen; the words warm beside it, what
 * you know about the song as the desk's tags, how far in along the screen's foot; under the
 * monitor the desk, with what's next on it. The user, 2026-10-22: the old one (a terminal's
 * "> now playing" in green on navy) didn't match the rest of the desk */
static int dio_now(app *a, gfx *g)
{
    const px16 INK = H(0xf4eee2), SUB = H(0xcdbfa8), DIM = H(0x16120f), BEZ = H(0x232226);
    g_noclip(g);
    const int sx0 = 6, sy0 = 6, sx1 = LCD_W - 6, sy1 = 180;          /* the screen */
    g_fill(g, 0, 0, LCD_W, sy1 + 6, BEZ);                            /* the bezel */
    g_fill(g, 0, 0, LCD_W, 1, H(0x343338));
    const lib_track *t = a->cur_valid ? lib_get(a->L, a->cur) : NULL;
    if (!t) {
        g_fill(g, sx0, sy0, sx1 - sx0, sy1 - sy0, DIM);
        pf_text(g, &PF_PIXEL11, 132, 90, "Coda", INK, 2);
        txt(a, g, F_BODY10, 98, 112, "Spin the wheel and press play.", SUB, 0);
    } else {
        dio_pixcover(a, g, a->cur, ART_M, sx0, sy0, sx1 - sx0, sy1 - sy0, 1, 196, DIM);
        int tn[2][3];
        wall_tones(a, a->cur, tn);
        px16 acc = blend565(C565(tn[0][0], tn[0][1], tn[0][2]), INK, 120);
        /* the cover, framed */
        const int cs = 136, cx = 18, cy = 20;
        g_fill(g, cx - 3, cy - 3, cs + 6, cs + 6, RP_DAY.walnut_d);
        g_fill(g, cx - 2, cy - 2, cs + 4, cs + 4, INK);
        dio_pixcover(a, g, a->cur, ART_L, cx, cy, cs, cs, 1, a->ps.playing ? 0 : 90, DIM);
        /* the words */
        const int x0 = cx + cs + 14, x1 = sx1 - 10, w = x1 - x0;
        uint32_t len = a->ps.length_ms ? a->ps.length_ms : (uint32_t)t->dur * 1000u, at = a->ps.elapsed_ms;
        int seeking = a->seek_ms && a->now_ms - a->seek_ms < 1500;
        if (seeking) at = a->seek_to;
        char e[16], tot[16];
        mmss(e, sizeof e, at / 1000);
        mmss(tot, sizeof tot, len / 1000);
        txt(a, g, F_BODY10, x0, 32, e, seeking ? H(0xeaa22c) : INK, 0);
        if (a->ps.playing) g_fill(g, x0 + text_w(F(a, F_BODY10), e, 0) + 5, 25, 5, 5, RP_DAY.red);
        else txt(a, g, F_BODY10, x0 + text_w(F(a, F_BODY10), e, 0) + 6, 32, "paused", SUB, 0);
        txt_right(a, g, F_BODY10, x1, 32, tot, SUB);
        static const int fonts[3] = { F_POSTER15, F_BOLD11, F_BODY10 }, maxl[3] = { 3, 4, 6 };
        char lines[6][TEXT_LINE_MAX];
        int nl, f = fit_wrap(a, fonts, maxl, 3, t->title, w, lines, &nl);
        int lh = f == F_POSTER15 ? 17 : f == F_BOLD11 ? 13 : 12, y = 56;
        for (int k = 0; k < nl; k++) txt(a, g, f, x0, y + lh * k, lines[k], INK, f == F_POSTER15 ? T_TRACK(-3) : 0);
        y += lh * (nl - 1) + 17;
        char al[2][TEXT_LINE_MAX];
        int na = text_wrap(F(a, F_SEMI12), t->artist, w, 2, 0, al);
        for (int k = 0; k < na; k++) txt(a, g, F_SEMI12, x0, y + 14 * k, al[k], acc, 0);
        y += 14 * (na - 1) + 16;
        if (a->why[0] && y < 132) {                             /* why it's on: its first reason (no room for all) */
            char why[sizeof a->why], wl[2][TEXT_LINE_MAX];
            snprintf(why, sizeof why, "%s", a->why);
            char *cm = strstr(why, ", ");
            if (cm) *cm = 0;
            if (why[0] >= 'a' && why[0] <= 'z') why[0] = (char)(why[0] - 'a' + 'A');
            int nw = text_wrap(F(a, F_BODY10), why, w, y < 120 ? 2 : 1, 0, wl);
            for (int k = 0; k < nw; k++) txt(a, g, F_BODY10, x0, y + 12 * k, wl[k], SUB, 0);
        }
        /* what you know about it, as tags along the cover's foot */
        int x = x0;
        char s2[48];
        const int ty = cy + cs - 16;
        if (a->repeat1) dio_chip(a, g, &x, ty, x1, "on repeat", H(0xeaa22c), 0);
        if (brain_is_liked(a->cur)) dio_chip(a, g, &x, ty, x1, "liked", H(0xd8382c), 0);
        int plays = brain_play_count(a->cur) + brain_ytm_plays(a->cur);
        if (plays > 0) snprintf(s2, sizeof s2, plays == 1 ? "played once" : "played %d times", plays);
        else snprintf(s2, sizeof s2, "new to you");
        dio_chip(a, g, &x, ty, x1, s2, 0, 0);
        int bpm10 = brain_bpm10(a->cur);
        if (bpm10 > 300) { snprintf(s2, sizeof s2, "%d BPM", (bpm10 + 5) / 10); dio_chip(a, g, &x, ty, x1, s2, 0, 0); }
        /* how far in: a line along the screen's foot */
        int fill = len ? (int)((uint64_t)(sx1 - sx0 - 24) * (at > len ? len : at) / len) : 0;
        g_fill(g, sx0 + 12, sy1 - 12, sx1 - sx0 - 24, 2, blend565(DIM, INK, 60));
        g_fill(g, sx0 + 12, sy1 - 12, fill, 2, seeking ? H(0xeaa22c) : INK);
    }
    g_fill(g, LCD_W / 2 - 1, sy1 + 2, 3, 2, RM_RED_);                /* the power light */
    px_battery(a, g, LCD_W - 14, 17, INK);
    /* the desk under it: what's next, or the notice */
    const int dy = sy1 + 6;
    const px16 bink = RP.cream, bsub = RP.felt_l;
    ck_material(g, 0, dy / 2, 160, LCD_H / 2, MAT_WOOD, 12, 0);
    ck_rect(g, 0, dy / 2, 160, dy / 2 + 1, RP.walnut_hi);
    if (a->notice[0]) { txt_fit(a, g, F_BOLD11, 12, dy + 30, a->notice, LCD_W - 24, bink, 0); return 1; }
    uint32_t nx = a->qpos + 1 < a->qn ? a->q[a->qpos + 1] : LIB_NONE;
    const lib_track *n = nx != LIB_NONE ? lib_get(a->L, nx) : NULL;
    if (n) {
        g_fill(g, 11, dy + 10, 36, 36, RP.walnut_d);
        cover(a, g, nx, ART_S, 12, dy + 11, 34);
        const char *lab = a->repeat1 ? "on repeat; Next goes to" :
                          a->qsrc[a->qpos + 1] == QS_AUTO ? "next, autoplay" : "next";
        txt(a, g, F_BODY10, 56, dy + 19, lab, bsub, 0);
        txt_fit(a, g, F_BOLD11, 56, dy + 32, n->title, LCD_W - 68, bink, 0);
        txt_fit(a, g, F_BODY10, 56, dy + 44, n->artist, LCD_W - 68, bsub, 0);
    } else txt(a, g, F_BODY10, 12, dy + 30, "Nothing after it yet: autoplay picks one as it ends.", bsub, 0);
    return 1;
}

static void dio_h2(app *a, gfx *g, const mtile *tl, int sel);    /* th_dio_in.h */

static void dio_mosaic(app *a, gfx *g, const mtile *tl, int n, int sel)
{
    if (a->view == V_LIBRARY && n == N_LIB) dio_pc(a, g, tl, sel);
    else if (a->view == V_SETTINGS && n == 8) dio_h2(a, g, tl, sel);       /* the H2, opened */
    else px_mosaic(a, g, tl, n, sel);
}

/* between full frames: just what moves in the case */
static void dio_pc_frame(app *a, gfx *g, int r[4])
{
    for (int y = 0; y < BAR_Y; y++) memcpy(g->px + y * g->stride, dio_bg + y * LCD_W, LCD_W * 2);
    pc_live(a, g, a->now_ms);
    r[0] = 0; r[1] = 0; r[2] = LCD_W; r[3] = BAR_Y;
}
