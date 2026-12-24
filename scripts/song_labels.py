r"""What each song is: where it's from, whether it's the original, what it sounds like.

data/song_labels.tsv (scripts/genre_pass_*.py: an LLM pass over every song on the card, its
sources tidied by a second pass) has one line per song:

  id  kind  source  series  version  platform  chip  style  mood

  kind     game / anime / film / tv / none
  source   the game / anime / film / show, its official title ("Pokémon Black & White")
  series   the shelf it goes under ("Pokémon"), empty for one-offs
  version  original / remix / cover / edit / mashup / song
  platform the system a game's soundtrack was made for (SNES, DS, Switch...)
  chip     the sound chip a chip-music track is made on (SNES, Genesis, FM, 8-bit, ...)
  style    what it sounds like (orchestral, chiptune, jazz, lofi, animerap, ...)
  mood     calm / upbeat / intense / sad / epic

From those, genre_of() gives each song ONE genre (the device fences a genre station with
it) and soundtracks() lays out the Soundtracks shelves. A song the pass never saw (a card
filled after it) borrows style and mood from its nearest labelled neighbours by sound
(fill_by_sound) and its soundtrack from the old title parse.
"""
from __future__ import annotations

import re
import unicodedata
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LABELS = ROOT / "data" / "song_labels.tsv"
FIELDS = ("kind", "source", "series", "version", "platform", "chip", "style", "mood")


def load(path=LABELS):
    """id -> dict of FIELDS"""
    out = {}
    if not Path(path).exists():
        return out
    lines = Path(path).read_text(encoding="utf-8").splitlines()
    for line in lines[1:]:
        f = line.split("\t")
        if len(f) == len(FIELDS) + 1:
            out[f[0]] = dict(zip(FIELDS, f[1:]))
    return out


# ----------------------------------------------------------------------------- chips
# What the listener tells apart (SPC700 and YM2151 loved, plain NES 8-bit rarely played):
# the chip a track is made on, from what its title / channel says, else its game's platform.
CHIP_WORDS = [
    ("SNES", r"spc ?700|\bsnes\b|super nintendo|super famicom|\bsfc\b|16[- ]?bit snes"),
    ("Genesis", r"ym ?2612|ym ?3438|\bgenesis\b|mega ?drive|\bopn2\b|\bsega cd\b|\bmd\b version"),
    ("FM", r"ym ?2151|ym ?2203|ym ?2608|ym ?2610|ym ?3812|ymf ?262|\bopm\b|\bopna?\b|\bopl[23]?\b|"
           r"x68000|x68k|pc[- ]?98|pc[- ]?88|fm towns|\bmsx\b|sega ?pcm|\bcps[- ]?[12]\b|\barcade\b|"
           r"\bfm synth|\bfm\b version|neo ?geo"),
    ("8-bit", r"2a03|\bnes\b|famicom|famitracker|\bfds\b|\bn163\b|\bvrc[67]\b|\bmmc5\b|0cc|"
              r"\b8[- ]?bit\b|game ?boy(?! advance)|\bgbc?\b|\blsdj\b|\bdmg\b"),
    ("GBA", r"\bgba\b|game ?boy advance"),
    ("SID", r"\bsid\b|\bc64\b|commodore|\bsid ?chip"),
]
CHIP_RX = [(c, re.compile(rx, re.I)) for c, rx in CHIP_WORDS]
PLATFORM_CHIP = {
    "NES": "8-bit", "Game Boy": "8-bit", "Game Boy Color": "8-bit", "Master System": "8-bit",
    "SNES": "SNES", "Genesis": "Genesis", "Arcade": "FM", "PC-98": "FM", "X68000": "FM",
    "MSX": "FM", "PC Engine": "FM", "Game Boy Advance": "GBA", "C64": "SID",
}


def chip_of(title, artist, platform, style):
    """platform: the game's platform, passed only for the original soundtrack."""
    if style == "chiptune" or platform:
        text = f"{title} {artist}"
        for chip, rx in CHIP_RX:
            if rx.search(text):
                return chip
    if platform in PLATFORM_CHIP:
        return PLATFORM_CHIP[platform]
    return ""


# ----------------------------------------------------------------------------- genres
# Section, then genre names in the order the device lists them. Game music is most of the
# card, so it is split by sound; chip music by chip; everything else by style.
SEC_GAME, SEC_CHIP, SEC_SCREEN, SEC_SONGS = "Game music", "Chip music", "Anime, film & TV", "Everything else"
CHIP_GENRE = {"SNES": "SNES", "Genesis": "Genesis & Mega Drive", "FM": "Arcade & FM",
              "8-bit": "NES & Game Boy", "GBA": "Game Boy Advance", "SID": "Chiptune"}
GAME_STYLE = {"piano": "Game: piano", "rock": "Game: rock & metal", "metal": "Game: rock & metal",
              "jazz": "Game: jazz & funk", "funk": "Game: jazz & funk",
              "electronic": "Game: electronic", "synthwave": "Game: electronic",
              "futurefunk": "Game: electronic", "vaporwave": "Game: electronic",
              "phonk": "Game: electronic", "lofi": "Game: lofi & chill"}
# orchestral and everything without a clear style of its own (most game music) by mood
GAME_MOOD = {"calm": "Game: calm", "sad": "Game: calm", "upbeat": "Game: upbeat",
             "intense": "Game: battle & epic", "epic": "Game: battle & epic"}
SONG_STYLE = {
    "hiphop": "Hip hop", "animerap": "Anime rap", "phonk": "Phonk", "montagem": "Montagem",
    "lofi": "Lofi", "futurefunk": "Future funk", "citypop": "City pop", "vaporwave": "Vaporwave",
    "jazz": "Jazz & funk", "funk": "Jazz & funk", "electronic": "Electronic",
    "synthwave": "Synthwave", "pop": "Pop", "jpop": "J-pop", "kpop": "K-pop", "desi": "Desi",
    "rnb": "R&B", "rock": "Rock & metal", "metal": "Rock & metal",
    "orchestral": "Orchestral & classical", "classical": "Orchestral & classical",
    "piano": "Piano", "ambient": "Ambient", "folk": "Folk & acoustic", "latin": "Latin",
    "vocaloid": "Vocaloid", "chiptune": "Chiptune", "other": "Other",
}
# a genre with fewer than MIN_GENRE songs on the card folds into the next one here
MIN_GENRE = 25
FOLD = {
    "Game Boy Advance": "Chiptune", "NES & Game Boy": "Chiptune", "Genesis & Mega Drive": "Chiptune",
    "Arcade & FM": "Chiptune", "SNES": "Chiptune",
    "Game: piano": "Game: calm", "Game: lofi & chill": "Game: calm",
    "Game: jazz & funk": "Game: upbeat", "Game: electronic": "Game: upbeat",
    "Game: rock & metal": "Game: battle & epic",
    "Vocaloid": "J-pop", "K-pop": "Pop", "Latin": "Pop", "Folk & acoustic": "Pop", "R&B": "Hip hop",
    "Phonk": "Hip hop", "Montagem": "Electronic", "Synthwave": "Electronic", "Chill electronic": "Electronic", "Vaporwave": "Future funk",
    "Ambient": "Piano", "Piano": "Orchestral & classical", "Anime scores": "Anime", "Anime songs": "Anime",
    "Chiptune": "Game: upbeat",
}


def raw_genre(f):
    kind, style, mood, chip = f.get("kind"), f.get("style"), f.get("mood"), f.get("chip")
    if chip:
        return CHIP_GENRE.get(chip, "Chiptune")
    if style == "chiptune":
        return "Chiptune"
    if kind == "game":
        return GAME_STYLE.get(style) or GAME_MOOD.get(mood, "Game: upbeat")
    if kind == "anime":
        return "Anime songs" if style in ("jpop", "rock", "metal", "pop", "hiphop", "animerap",
                                          "electronic", "kpop") else "Anime scores"
    if kind in ("film", "tv"):
        return "Film & TV"
    if style == "electronic" and mood in ("calm", "sad"):
        return "Chill electronic"
    return SONG_STYLE.get(style, "Other")


def section_of(genre):
    if genre.startswith("Game:"):
        return SEC_GAME
    if genre in CHIP_GENRE.values() or genre == "Chiptune":
        return SEC_CHIP
    if genre in ("Anime songs", "Anime scores", "Film & TV"):
        return SEC_SCREEN
    return SEC_SONGS


SECTION_ORDER = [SEC_GAME, SEC_CHIP, SEC_SCREEN, SEC_SONGS]


def genres(facts):
    """facts: id -> fields. -> id -> genre name, small genres folded into their neighbours."""
    g = {v: raw_genre(f) for v, f in facts.items()}
    while True:
        n = Counter(g.values())
        small = [x for x, c in n.items() if c < MIN_GENRE and x in FOLD]
        if not small:
            return g
        for v, x in g.items():
            if x in small:
                g[v] = FOLD[x]


# ----------------------------------------------------------------------------- by sound
def fill_by_sound(missing, labelled, emb_of, k=15):
    """Style and mood for songs the pass never saw: the vote of the k nearest labelled songs
    (cosine on the embeddings emb_of[id], L2-normalised; a dict, or an array indexed by id).
    Game music when most neighbours are; the source comes from the title parse, if any."""
    import numpy as np
    if not isinstance(emb_of, dict):
        emb_of = {i: emb_of[i] for i in range(len(emb_of))}
    have = [v for v in labelled if v in emb_of]
    if not missing or not have:
        return {}
    A = np.stack([emb_of[v] for v in have]).astype("float32")
    out = {}
    q = [v for v in missing if v in emb_of]
    for s in range(0, len(q), 512):
        Q = np.stack([emb_of[v] for v in q[s:s + 512]]).astype("float32")
        S = Q @ A.T
        nn = np.argpartition(-S, k, axis=1)[:, :k]
        for r, v in enumerate(q[s:s + 512]):
            near = [labelled[have[j]] for j in nn[r]]
            vote = lambda key: Counter(x[key] for x in near).most_common(1)[0][0]
            game = sum(x["kind"] == "game" for x in near) > k * 0.6
            out[v] = {"kind": "game" if game else "none", "source": "", "series": "",
                      "version": "original" if game else "song", "platform": "", "chip": "",
                      "style": vote("style"), "mood": vote("mood"), "by_sound": "1"}
    return out


# ----------------------------------------------------------------------------- soundtracks
MIN_OST = 5          # songs on the card for a soundtrack of its own
SCREEN = {"anime": "Anime", "film": "Film & TV", "tv": "Film & TV"}
LOOSE = "More games"


def fold_title(t, source=""):
    """'Gerudo Valley (From "Ocarina of Time") [OST]' and 'Gerudo Valley' are one song."""
    s = unicodedata.normalize("NFKD", t or "").lower()
    s = "".join(c for c in s if not unicodedata.combining(c))
    if source:
        s = s.replace(fold_plain(source), " ")
    s = re.sub(r"[\(\[][^\)\]]*[\)\]]", " ", s)
    s = re.sub(r"\b(ost|original soundtrack|soundtrack|official|music|theme|hq|hd|extended)\b", " ", s)
    s = re.sub(r"^\s*(#?\d{1,3}[\s.\-:]+)", " ", s)
    return re.sub(r"[^a-z0-9]+", "", s)


def fold_plain(s):
    s = unicodedata.normalize("NFKD", s or "").lower()
    return "".join(c for c in s if not unicodedata.combining(c))


def _track_no(title, track_no):
    if track_no is not None:
        return int(track_no)
    m = re.match(r"\s*#?(\d{1,3})[\s.\-:]", title or "")
    return int(m.group(1)) if m else 9999


def soundtracks(card, facts, rows, listens):
    """The Soundtracks shelves for the songs on the card.

    card    ids on the card;  facts  id -> fields
    rows    id -> (title, duration, track_no, album);  listens  id -> how often you've played it
    Returns [ {name, section, members [ids in album order], seconds, sub} ] in display order
    (sub: made_for, "DS · 2010"):
    each game series as a section, then More games, Anime, Film & TV; sections most played
    first. In a series its soundtracks most played first, then '<series>: other games' (its
    games with too few songs on the card for their own, or with no entry named), then
    '<series>: remixes & covers'."""
    orig = defaultdict(list)          # (section, name) -> ids
    covers = defaultdict(list)        # section -> ids
    for v in card:
        f = facts.get(v)
        if not f or f["kind"] == "none" or not f["source"]:
            continue
        # games shelve under their series; anime / film / TV each under one heading
        sec = SCREEN.get(f["kind"]) or f["series"]
        if f["version"] == "original":
            orig[(sec, f["source"])].append(v)
        elif sec:
            covers[sec].append(v)

    def order(ids, source):
        """album by album (rips first), each in track order; a duplicate rip of a track once"""
        seen, out = set(), []
        ids = sorted(ids, key=lambda v: (not rows[v][3], fold_plain(rows[v][3]),
                                         _track_no(rows[v][0], rows[v][2]), fold_plain(rows[v][0])))
        for v in ids:
            key = fold_title(rows[v][0], source) or v
            if key in seen:
                continue
            seen.add(key)
            out.append(v)
        return out

    crates = []
    spill = defaultdict(list)
    for (sec, name), ids in orig.items():
        m = order(ids, name)
        # a crate named for the series itself ("Final Fantasy") is games we couldn't tell apart
        if len(m) >= MIN_OST and not (sec and name == sec and sec not in SCREEN.values()):
            crates.append({"name": name, "section": sec, "members": m})
        elif sec:
            spill[sec] += m
    for sec, ids in spill.items():
        if len(ids) >= MIN_OST:
            more = "more" if sec in SCREEN.values() else "other games"
            crates.append({"name": f"{sec}: {more}", "section": sec, "members": order(ids, ""), "tail": 1})
    for sec, ids in covers.items():
        m = sorted(order(ids, ""), key=lambda v: -listens.get(v, 0))    # a grab bag: favourites first
        if len(m) >= MIN_OST:
            crates.append({"name": f"{sec}: remixes & covers", "section": sec, "members": m, "tail": 2})
    # a series is a section when it has a soundtrack of its own and something else beside it;
    # a lone soundtrack goes with the loose games, and a series with no soundtrack of its own
    # (system music, remixes only) becomes one crate there under the series' name
    own = Counter(c["section"] for c in crates if not c.get("tail"))
    per = Counter(c["section"] for c in crates)
    merged = {}
    for c in crates:
        sec = c["section"]
        if not sec:
            c["section"] = LOOSE
        elif sec in SCREEN.values():
            continue
        elif not own[sec]:
            if sec in merged:
                merged[sec]["members"] += c["members"]
                c["drop"] = True
            else:
                merged[sec] = c
                c.update(name=sec, section=LOOSE, tail=0)
        elif per[sec] < 2:
            c["section"] = LOOSE
    crates = [c for c in crates if not c.get("drop") and len(c["members"]) >= MIN_OST]
    years = release_years()
    for c in crates:
        c["listens"] = sum(listens.get(v, 0) for v in c["members"])
        c["seconds"] = int(sum(rows[v][1] or 0 for v in c["members"]))
        c["sub"] = made_for(c, facts, years)
    # series most played first, then the loose games, anime, film & TV. In a series its games
    # in release order (the plays can't say: an album rip is another upload than the one you
    # played); in the loose sections A to Z
    sec_listens = Counter()
    for c in crates:
        sec_listens[c["section"]] += c["listens"]
    last = {LOOSE: 1, "Anime": 2, "Film & TV": 3}

    def within(c):
        if c["section"] in last:
            return (c.get("tail", 0), 0, fold_plain(c["name"]))
        return (c.get("tail", 0), years.get(c["name"]) or 9999, fold_plain(c["name"]))
    crates.sort(key=lambda c: (last.get(c["section"], 0), -sec_listens[c["section"]], c["section"].lower(),
                               within(c)))
    return crates


def made_for(crate, facts, years):
    """a soundtrack's line under its name: what it was made for and when, 'DS · 2010' (the
    system most of its songs name, when most do; the year it first came out)"""
    plats = Counter(facts[v]["platform"] for v in crate["members"] if facts.get(v, {}).get("platform"))
    p, n = plats.most_common(1)[0] if plats else ("", 0)
    if n * 2 < len(crate["members"]):
        p = ""
    y = years.get(crate["name"]) if not crate.get("tail") else 0
    return " · ".join(x for x in (p, str(y) if y else "") if x)


YEARS = ROOT / "data" / "soundtrack_years.tsv"


def release_years(path=YEARS):
    """soundtrack name -> the year it first came out (data/soundtrack_years.tsv, from the
    labelling pass); 0 / missing = unknown"""
    out = {}
    if Path(path).exists():
        for line in Path(path).read_text(encoding="utf-8").splitlines():
            f = line.split("\t")
            if len(f) == 2 and f[1].strip().isdigit():
                out[f[0]] = int(f[1])
    return out
