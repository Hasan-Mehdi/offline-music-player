/* Bubloo's parts and the door, from the Room theme (gone 2026-10-25; Diorama keeps them):
 * his sprites on the 2x grid and their colours (Diorama draws him, th_dio.h), the pet's
 * hashing and timing, the corner of the screen kept for drawing him between full frames,
 * and the door the power-on walks through and the power-off backs out of. Part of app.c,
 * after th_pixel.h. */

/* ------------------------------------------------------------------ Bubloo */
static px16 cat_col(char ch)
{
    switch (ch) {
    case 'o': return C565(0x2b, 0x1f, 0x19);           /* outline */
    case 'D': return C565(0x3f, 0x30, 0x27);           /* the stripes */
    case 'd': return C565(0x5b, 0x48, 0x38);
    case 'm': return C565(0x7d, 0x6b, 0x59);           /* tabby grey-brown */
    case 'b': return C565(0x9a, 0x7b, 0x5c);           /* the warm flanks */
    case 't': return C565(0xc0, 0x9b, 0x72);
    case 'g': return C565(0xa3, 0x9a, 0x8f);
    case 'c': return C565(0xa8, 0x84, 0x62);           /* the warm round his eyes */
    case 'f': return C565(0xb3, 0xa2, 0x8c);           /* long fur's light ends: ear tufts, cheeks, belly */
    case 'W': return C565(0xf3, 0xef, 0xe6);           /* bib, muzzle, mitts */
    case 'w': return C565(0xd3, 0xcb, 0xbf);
    case 'e': return C565(0xb6, 0xcf, 0x86);           /* pale green eyes */
    case 'k': return C565(0x1d, 0x17, 0x12);
    case 'n': return C565(0xd0, 0x8f, 0x84);           /* pink nose */
    case 'p': return C565(0xb9, 0x88, 0x77);
    case 'r': return C565(0x9e, 0x4a, 0x48);           /* a yawn */
    default: return 0;
    }
}

/* lying down, facing right; the bottom row sits on whatever he's on. Long-haired: tufts along
 * his back, a fringe under his belly, the white ruff at his front (2026-10-22, from his photos) */
static const char *const CAT_BODY[11] = {
    ".........f.o.oofoooofoo.f....",
    "........ooodddmDmmDmmdddoo...",
    "......oodmmDmmmDmmmDmmmmddoo.",
    ".....odmmmDmmmmDmmmmDmmmmmmdo",
    "....odmmmDmmmmmDmmmmmmmmmmmwo",
    "...odmmmmmmmmmmmmmmmmmmmmmwWo",
    "..odbmmmmmmmmmmmmmmmmmmmwWWWf",
    "..odbbbmmmmmmmmmmmmmmmmbwWWWf",
    ".odWWbbbbbmmmmmmbbbbbbbbwWWWf",
    ".fWWWWtbbbbbbbbbbbbbbbbbwWWWf",
    "..offofoofooofoooofooofoooof.",
};
/* turned to you; E = the eyes, worked out per frame. The M on his forehead, warm round the eyes,
 * a light blaze up from the muzzle, light fur in the ears with tufts at their tips, fluffy
 * cheeks, the white ruff under his chin */
static const char *const CAT_HEAD[13] = {
    ".fo..........of.",
    "..odo......odo..",
    "..owdo....odwo..",
    "..owwdoooodwwo..",
    ".odmDmmDDmmDmdo.",
    ".odmmDmmmmDmmdo.",
    "odmEEcmwwmcEEmdo",
    "odcEEcmWWmcEEcdo",
    "fdmmcmWWWWmcmmdf",
    "ftmmWWWnnWWWmmtf",
    ".ftWWWWWWWWWWtf.",
    "..fWWWWWWWWWWf..",
    "..fwWWWWWWWWwf..",
};
static const char *const CAT_PAWS[2] = { "oWWWWooWWWWo", "owWWWoowWWWo" };
#define CAT_W 33                /* body + head, in cells */
#define CAT_HX 17               /* the head over the body's front */

/* ------------------------------------------------------------------ what he's doing */
static uint32_t pet_hash(uint32_t k)
{
    k ^= k >> 16; k *= 0x7feb352du; k ^= k >> 15; k *= 0x846ca68bu; k ^= k >> 16;
    return k;
}

/* once a period, at a random moment, for len ms: how far into it (0..len), or -1 */
static int pet_event(uint32_t now, uint32_t period, uint32_t len, uint32_t salt)
{
    uint32_t k = now / period, off = pet_hash(k * 2654435761u + salt) % (period - len), t = now % period;
    return t >= off && t < off + len ? (int)(t - off) : -1;
}

/* where he's live: Diorama's home, the case, the H2 (each keeps its own still frame) */
#define PET_MS 83               /* his frame rate between full frames: 12 a second */
static struct { int live, view; } petl;

/* Diorama's home, the case or the H2, nothing over it: he moves between full frames */
static int pet_live(const app *a)
{
    return a->skin == SK_DIO && a->sheet == SH_NONE && petl.live && petl.view == a->view &&
           (a->view == V_MENU || a->view == V_LIBRARY || (a->view == V_SETTINGS && a->set_group < 0));
}

/* the monitor's power light (Diorama) */
static const px16 RM_RED_ = C565(0xc8, 0x32, 0x2a);

/* ------------------------------------------------------------------ the door (power on, off)
 * Power on: a dark hall, the door shut, music behind it -- light under the door going with
 * the beat, notes slipping out under it; it swings open, the room's light falls out, and
 * you walk in to Bubloo on the shelf. Power off: back out of the room, the door swings shut
 * on it, the light under it goes out. Everything is in cells; the camera is a scale k about
 * the doorway and an offset of the room behind it. */
static const px16 DR_HALL = C565(0x2a, 0x22, 0x1c), DR_HALL_D = C565(0x1b, 0x16, 0x12),
                  DR_FLOOR = C565(0x35, 0x2b, 0x23), DR_DOOR = C565(0xec, 0xea, 0xe3),
                  DR_DOOR_S = C565(0xd6, 0xd3, 0xca), DR_DOOR_L = C565(0xb8, 0xb4, 0xaa),
                  DR_TRIM = C565(0xe2, 0xdf, 0xd6), DR_TRIM_S = C565(0xa9, 0xa5, 0x9b),
                  DR_BRASS = C565(0xd8, 0xae, 0x52), DR_BRASS_D = C565(0x8e, 0x6a, 0x2a);
#define DR_X0 55                /* the doorway at k = 1, cells; it stands on the floor at DR_Y1 */
#define DR_X1 105
#define DR_Y0 10
#define DR_Y1 112
#define DR_FX 80.0f             /* what the camera walks towards */
#define DR_FY 58.0f

typedef struct { float k, theta, light; int shake; } dr_cam;

static float dr_io(float u)
{
    u = ez_clamp(u);
    return u < .5f ? 4 * u * u * u : 1 - (-2 * u + 2) * (-2 * u + 2) * (-2 * u + 2) / 2;
}

/* a note, outlined so it reads on the door and in the dark */
static void dr_note(gfx *g, int x, int y, int kind, px16 c, px16 o)
{
    static const char *const N[2][6] = { { "..#..", "..##.", "..#.#", "..#..", "###..", "###.." },
                                         { "..#####", "..#...#", "..#...#", "###.###", "###.###", "......." } };
    for (int pass = 0; pass < 2; pass++)
        for (int r = 0; r < 6; r++)
            for (int q = 0; N[kind][r][q]; q++)
                if (N[kind][r][q] == '#') ck_point(g, x + q + (pass ? 0 : 1), y + r + (pass ? 0 : 1), pass ? c : o);
}

/* notes out of the room: from under the door while it's shut, then out of the doorway */
static void dr_notes(gfx *g, uint32_t t, uint32_t t_end, float ox0, float ox1, float oy1, float open)
{
    for (int j = 0; j < 18; j++) {
        uint32_t born = 60 + (uint32_t)j * 80, life = 1100;
        if (t < born || t > born + life || born > t_end) continue;
        float u = (float)(t - born) / life, h = (float)(pet_hash((uint32_t)j * 7919u) % 1000) / 1000.0f;
        float sx = ox0 + 3 + h * (ox1 - ox0 - 8), sy = open > .3f ? oy1 - 30 * h - 8 : oy1 - 3;
        float x = sx + (h - .5f) * 40 * u + sinf(u * 9 + j) * 2, y = sy - 38 * u;
        dr_note(g, (int)x, (int)y, j % 3 == 1, u > .75f ? RP.key_d : RP.key, DR_HALL_D);
    }
}

/* everything but the room: the hall around the doorway, its casing, the door, the light */
static void dr_hall(gfx *g, const dr_cam *c)
{
    float k = c->k;
    float ox0 = DR_FX + (DR_X0 - DR_FX) * k, ox1 = DR_FX + (DR_X1 - DR_FX) * k;
    float oy0 = DR_FY + (DR_Y0 - DR_FY) * k, oy1 = DR_FY + (DR_Y1 - DR_FY) * k;
    int a0 = (int)lrintf(ox0), a1 = (int)lrintf(ox1), b0 = (int)lrintf(oy0), b1 = (int)lrintf(oy1);
    /* the hall: wall, a skirting, the floor */
    int base = (int)lrintf(oy1 - 3 * k);
    for (int y = 0; y < 120; y++) {
        px16 col = y >= b1 ? DR_FLOOR : y >= base ? blend565(DR_TRIM_S, DR_HALL, 120) : DR_HALL;
        if (y < b0 || y >= b1) ck_rect(g, 0, y, 160, y + 1, col);
        else { ck_rect(g, 0, y, a0 < 0 ? 0 : a0, y + 1, col); ck_rect(g, a1 > 160 ? 160 : a1, y, 160, y + 1, col); }
    }
    /* the light out of the room on the hall floor; under the door when it's shut */
    if (c->light > 0) {
        float open = sinf(c->theta);
        for (int y = b1 < 0 ? 0 : b1; y < 120; y++) {
            float d = (y - oy1) / k, spread = d * (.4f + 1.2f * open);
            int x0 = (int)(ox0 + (ox1 - ox0) * (1 - open) * .9f - spread * .3f), x1 = (int)(ox1 + spread);
            int al = (int)(c->light * (open > .05f ? 150 : 110) * (1 - d / 18.0f));
            if (al <= 0) continue;
            for (int x = x0 < 0 ? 0 : x0; x < x1 && x < 160; x++)
                ck_point(g, x, y, blend565(g->px[2 * y * g->stride + 2 * x], RP.led, al));
        }
    }
    /* the casing */
    int cw = (int)lrintf(3 * k) < 2 ? 2 : (int)lrintf(3 * k);
    ck_rect(g, a0 - cw, b0 - cw, a0, b1, DR_TRIM);
    ck_rect(g, a1, b0 - cw, a1 + cw, b1, DR_TRIM);
    ck_rect(g, a0 - cw, b0 - cw, a1 + cw, b0, DR_TRIM);
    ck_rect(g, a0 - cw, b0 - cw, a0 - cw + 1, b1, DR_TRIM_S);
    ck_rect(g, a1 + cw - 1, b0 - cw, a1 + cw, b1, DR_TRIM_S);
    ck_rect(g, a0, b0, a1, b0 + 1, DR_TRIM_S);
    /* the door, hinged on the left, turning away into the room */
    float th = c->theta, cs = cosf(th), sn = sinf(th), H = oy1 - oy0, eye = oy0 + H * .45f;
    float fx = ox0 + (ox1 - ox0) * cs, s = 1 / (1 + .5f * sn);
    float ft = eye + (oy0 - eye) * s, fb = eye + (oy1 - 1 - eye) * s;
    int sh = c->shake, fxi = (int)lrintf(fx);
    px16 face = blend565(DR_DOOR, DR_HALL, (int)(sn * 120)), sface = blend565(DR_DOOR_S, DR_HALL, (int)(sn * 120)),
         line = blend565(DR_DOOR_L, DR_HALL, (int)(sn * 120));
    for (int x = a0; x < fxi; x++) {
        float u = (x + .5f - ox0) / (fx - ox0);
        int top = (int)lrintf(oy0 + (ft - oy0) * u), bot = (int)lrintf(oy1 - 1 + (fb - (oy1 - 1)) * u);
        for (int y = top; y < bot; y++) {
            float v = (y + .5f - top) / (float)(bot - top);
            int stile = u < .12f || u > .88f, rail = v < .06f || (v > .46f && v < .53f) || v > .93f;
            px16 col = stile || rail ? face : sface;
            if (!stile && !rail && ((v > .06f && v < .085f) || (v > .53f && v < .555f) || u < .15f)) col = line;
            ck_point(g, x + sh, y, x == fxi - 1 && th > .05f ? line : col);
        }
    }
    if (th < 1.2f) {                                  /* the knob */
        float u = .86f, top = oy0 + (ft - oy0) * u, bot = oy1 - 1 + (fb - (oy1 - 1)) * u;
        int kx = (int)lrintf(ox0 + (fx - ox0) * u) + sh, ky = (int)lrintf(top + (bot - top) * .52f);
        int kr = k > 1.5f ? 2 : 1;
        ck_rect(g, kx - kr, ky - kr, kx + kr, ky + kr, DR_BRASS);
        ck_point(g, kx + kr - 1, ky + kr - 1, DR_BRASS_D);
    }
    if (th < .05f && k < 1.05f) {                     /* the name on the door */
        int w = pf_width(&PF_PIXEL11, "Coda", 2), px0 = 2 * a0 + (2 * (a1 - a0) - w) / 2 + 2 * sh;
        ck_rrect(g, px0 / 2 - 3, b0 + 13, (px0 + w) / 2 + 3, b0 + 23, RP.walnut_d, 1);
        ck_material(g, px0 / 2 - 2, b0 + 14, (px0 + w) / 2 + 2, b0 + 22, MAT_WOOD, 5, 1);
        pf_text(g, &PF_PIXEL11, px0, 2 * (b0 + 14) + 13, "Coda", RP.cream, 2);
    }
    if (th < .02f && c->light > 0) {                  /* the gaps round the door: under it, and a thread up its sides */
        px16 lc = blend565(RP.walnut_hi, RP.led, (int)(c->light * 256));
        ck_rect(g, a0 + 1, b1 - 1, a1 - 1, b1, lc);
        px16 side = blend565(DR_HALL, RP.led, (int)(c->light * 90));
        ck_rect(g, a1 - 1 + sh, b0 + 2, a1 + sh, b1 - 1, side);
        ck_rect(g, a0 + 1, b0, a1 - 1, b0 + 1, blend565(DR_TRIM_S, RP.led, (int)(c->light * 60)));
    }
}

/* what was drawn, moved by (dx, dy) cells (>= 0): the walk in / the backing out */
static void dr_shift(gfx *g, int dx, int dy, px16 fill)
{
    if (!dx && !dy) return;
    int sx = 2 * dx, sy = 2 * dy;
    for (int y = LCD_H - 1; y >= 0; y--) {             /* from up-left, so bottom-right first */
        px16 *row = g->px + y * g->stride;
        int fy = y - sy;
        if (fy < 0) { for (int x = 0; x < LCD_W; x++) row[x] = fill; continue; }
        px16 *src = g->px + fy * g->stride;
        for (int x = LCD_W - 1; x >= 0; x--) row[x] = x - sx >= 0 ? src[x - sx] : fill;
    }
}

/* Power on through the door, into whatever `inside` draws (Diorama's desk),
 * framed in the doorway at (dx0, dy0) cells and sliding home as we walk in */
typedef void (*dr_inside_fn)(gfx *g, uint32_t t, int dx, int dy, int blink);

static void door_boot(gfx *g, uint32_t t, dr_inside_fn inside, int dx0, int dy0)
{
    float tf = (float)t;
    dr_cam c = { 1, 0, 1, 0 };
    c.theta = 1.45f * dr_io(ez_seg(tf, 520, 980));
    float push = dr_io(ez_seg(tf, 820, 1450));
    c.k = 1 + 2.7f * push * push;
    int beat = (t > 110 && t < 170) || (t > 350 && t < 410);
    c.shake = beat && c.theta == 0 ? 1 : 0;
    c.light = c.theta > 0 ? 1 : .55f + (beat ? .45f : .15f * sinf(tf / 60.0f));
    if (t < 40) c.light = .7f;
    inside(g, t, (int)lrintf(dx0 * (1 - push)), (int)lrintf(dy0 * (1 - push)), t > 1480 && t < 1560);
    if (push < 1) {
        dr_hall(g, &c);
        float k = c.k;
        dr_notes(g, t, 1300, DR_FX + (DR_X0 - DR_FX) * k, DR_FX + (DR_X1 - DR_FX) * k, DR_FY + (DR_Y1 - DR_FY) * k,
                 sinf(c.theta));
    }
}

/* Power off: back out of the screen as it was (slid by up to (dx0, dy0) cells), the door
 * swings shut on the music, the light under it goes out */
static void door_off(gfx *g, uint32_t t, const px16 *from, int dx0, int dy0, px16 fill)
{
    float tf = (float)t, back = dr_io(ez_seg(tf, 0, 380));
    /* the door swings shut faster and faster and lands at 700 with the slam (eased into the
     * frame it looked shut ~70 ms early; the user, 10-25: the sound came too late) */
    float sw = ez_seg(tf, 340, 700);
    dr_cam c = { 1 + 2.7f * (1 - back) * (1 - back), 1.45f * (1 - sw * sw), 1, 0 };
    if (t >= 700 && t < 750) c.shake = 1;                 /* it shuts */
    c.light = t < 760 ? 1 : 0;
    /* the room as it was, slid off as we back out */
    int sx = 2 * (int)lrintf(dx0 * back), sy = 2 * (int)lrintf(dy0 * back);
    for (int y = 0; y < LCD_H; y++) {
        px16 *row = g->px + y * g->stride;
        int fy = y - sy;
        for (int x = 0; x < LCD_W; x++) {
            int fx = x - sx;
            row[x] = from && fy >= 0 && fy < LCD_H && fx >= 0 && fx < LCD_W ? from[fy * LCD_W + fx] : fill;
        }
    }
    dr_hall(g, &c);
    if (t < 700) {                                        /* the music, until the door's shut on it */
        float k = c.k;
        dr_notes(g, t + 500, 500 + 260, DR_FX + (DR_X0 - DR_FX) * k, DR_FX + (DR_X1 - DR_FX) * k,
                 DR_FY + (DR_Y1 - DR_FY) * k, sinf(c.theta));
    }
    if (t > 760) {                                        /* then the hall goes dark */
        int k = (int)(256 * ez_out(ez_seg(tf, 760, 900)));
        for (int y = 0; y < LCD_H; y++) {
            px16 *row = g->px + y * g->stride;
            for (int x = 0; x < LCD_W; x++) row[x] = blend565(row[x], C565(0, 0, 0), k);
        }
    }
}
