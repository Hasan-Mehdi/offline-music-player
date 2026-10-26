/* Diorama, Songs, Artists and History (part of app.c, after th_dio_crate.h; drafts in
 * docs/h2/diorama/list_drafts/lists_*, 2026-10-25).
 *
 *   Songs and Artists: a row of keycaps under the header, the keyboard's, A to Z between #
 *   (digits and signs, sorted first) and あ (other scripts, sorted last). It follows your
 *   place: the letter you're in stands up, the rail slides when the letter changes, and
 *   letters with nothing in them are faint. 18,000 songs on a wheel; now you can see
 *   where you are.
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
#define LR_H 31                    /* what the rail takes off the top of the list, px */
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

static float lr_pos;
static int lr_view = -1;
static uint32_t lr_ms;

/* the rail: keycaps either side of the letter you're in, the rail easing over to it */
static void dio_letter_rail(app *a, gfx *g, int kind, int sel, int n)
{
    if (n <= 0) return;
    int cur = lr_row(a, kind, sel);
    uint32_t dt = a->now_ms - lr_ms;
    lr_ms = a->now_ms;
    if (lr_view != a->view) { lr_view = a->view; lr_pos = (float)cur; }
    if (lr_pos < cur - 3) lr_pos = (float)cur - 3;
    if (lr_pos > cur + 3) lr_pos = (float)cur + 3;
    lr_pos += (cur - lr_pos) * (1 - expf(-(float)(dt > 100 ? 16 : dt) / 80.0f));
    if (fabsf(cur - lr_pos) < 0.02f || a->now_ms - a->ui_t0 > 700) lr_pos = (float)cur;
    const int slot = 26, y = LIST_Y + 4, h = 21;
    g_fill_a(g, 0, y + h + 3, LCD_W, 1, C565(0, 0, 0), 40);
    int k0 = (int)floorf(lr_pos) - 7;
    for (int pass = 0; pass < 2; pass++)             /* the one you're in last: it's on top */
        for (int k = k0; k <= k0 + 15; k++) {
            if (k < 0 || k >= LR_N || (k == cur) != pass) continue;
            int x = LCD_W / 2 + (int)lrintf((k - lr_pos) * slot) - slot / 2 + 2;
            if (x < -slot || x > LCD_W) continue;
            int d = abs(k - cur), none = lr_count(a, kind, k, n) == 0;
            dio_key(a, g, x, y, slot - 5, h, LR_KEY[k], 3, k == cur, none ? 9 : d < 3 ? d : 3);   /* faint: empty */
        }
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
