#!/usr/bin/env python3
"""Precompute everything viz/coda's film needs -> viz/coda/coda_data.json + assets/.

"How Coda works" (see SCRIPT.md). Real data only, apart from which songs the skip shot
strikes out (the two coming up that sound most like the skipped one):

  * covers.jpg      a 24x14 atlas of real embedded cover art (library sample, seeded)
  * hero            one real track (the V-Ron Media cover on the old device screenshots): its
                    cover, plus its nearest and a far song, with all three centered MuQ
                    fingerprints in the hero's sorted order (similar songs follow its ramp)
  * radio           the v4 radio: the 25 songs Coda lines up for a seed (server.radio_station),
                    its YouTube Music radio beside a closest-sound chain, the play-together
                    evidence for one pair, the radio count, a too-new song, two radios' known
                    share, one song under several names (build_radio)
  * parity          firmware/tools/test_radio_parity.py is RUN here (C radio == radio.py)
  * labels          every card song's genre (song_labels), the biggest game series
  * code            line counts of Coda's C, per file, counted here
  * screens / boot  renders from the device code (docs/h2/c; the boot frames are split out
                    of docs/h2/boot/boot.gif, the approved animation)
  * themes          the mockup sheets in docs/h2/{menu,inner,pixel,room}, copied
  * web.png         the web player (node viz/coda/capture.js web, with server.py up)
  * clips           seven songs the H2 itself has played (plays.source='h2'), one per stretch,
                    level-matched by the player's own r128 rule

Rebuild (repo root, Windows):
    .venv\\Scripts\\python viz\\coda\\build_data.py
    .venv\\Scripts\\python viz\\coda\\build_data.py clips   # just the music, into the json
    .venv\\Scripts\\python viz\\coda\\bundle.py        # -> coda_film.html (standalone)
    node viz\\coda\\capture.js render 30                # -> frames/ + audio_cues.json
    .venv\\Scripts\\python viz\\coda\\mux.py            # -> coda_film.mp4
"""
from __future__ import annotations

import base64
import io
import json
import os
import re
import shutil
import sqlite3
import subprocess
import sys
from collections import Counter
from datetime import datetime, timezone
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUT = Path(__file__).resolve().parent
ASSETS = OUT / "assets"
ASSETS.mkdir(exist_ok=True)
sys.path.insert(0, str(ROOT / "scripts"))

FFMPEG = r"C:\Users\hasan\ffmpeg\ffmpeg-7.1.1-essentials_build\bin\ffmpeg.exe"
if not os.path.exists(FFMPEG):
    FFMPEG = shutil.which("ffmpeg") or "ffmpeg"

DB = ROOT / "data" / "library.db"
EMB = ROOT / "data" / "muq_embeddings.npz"
SEED = 20261011

HERO_VID = "U2Rs8h-ShQ8"          # V-Ron Media, "You Can Always Come Home" (on c_now / c_wheel_a)

# songs the H2 played (plays where source='h2'), in film order: one per stretch of the film
# (coda.html buildCues), none playing much over a minute and a half
CLIPS = [
    # key,     video_id,      start s, seconds, film target LUFS, mix gain, credit
    ("pick",   "eBUp0hj3-jY", 0.0, 82.0, -18.0, 0.55,       # chapters 1-2
     "“Travel Journal” ({artist}, from Mario & Luigi: Dream Team)"),
    ("build",  "KTKdhiy6gbM", 0.0, 120.0, -18.0, 0.5,       # 3, the rewrite
     "“The Underground / Captured a Flag!” jazz arrangement ({artist})"),
    ("os",     "k9WtyKlUrp0", 2.7, 70.0, -15.0, 0.5,        # 4, Coda OS up to the power-on
     "“Coronet Highlands” ({artist}, from Pokémon Legends: Arceus)"),
    ("boot",   "hRc_QTLPpyA", None, 120.0, -15.0, 0.62,     # the boot (start = the hit after ~61 s)
     "“Polytope” ({artist})"),
    ("radio",  "oXr5AErjFo0", 0.0, 125.0, -15.0, 0.5,       # 5, from play-together on
     "“Chainlink Charge (Night)” ({artist}, from Mario Kart World)"),
    ("themes", "1QXt3j-ak-M", 0.0, 95.0, -18.0, 0.5,        # 6, the themes (Diorama's monitor plays it)
     "“Brambles” ({artist})"),
    ("end",    "XHDaKTbE-rs", 0.0, 90.0, -18.0, 0.5,        # 7, to the end
     "“Tazmilian Woods” ({artist})"),
]
LOUDNESS_OFFSET_DB = 9.0      # player rule: R128 -23 reference retargeted to -14
MAKEUP_MAX = 12.0

SCREENS = ["c_now", "c_wheel_a", "c_wheel_a_spin", "c_menu", "c_explore", "c_search_typed",
           "c_osts", "c_genres", "c_now_station", "c_queue_ost", "c_now_night",
           "c_wheel_a_night", "c_artists", "c_settings_v2", "c_now_sheet"]

FILM = ["f_wheel", "f_sak_home", "f_sak_night", "f_sak_now", "f_queue", "f_dio_day", "f_dio_night",
        "f_dio_clock", "f_dio_posters", "f_dio_pc", "f_dio_wheel", "f_dio_artists", "f_dio_songs"]
# docs/h2/film: the screens as they are now (firmware/host coda_shots, 2026-12-24, against
# data/h2_pack_2026-10-22): Sakurai plays WHEEL_SONG, Diorama "Brambles" (1QXt3j-ak-M)
WHEEL_SONG = "F1WaIIvuuy0"         # BACK TO THE BASICS, OmarCameUp: the Wheel's, and the radio chapter's

THEMES = [  # (docs/h2 path, asset name)
    ("menu/A@2x.png", "th_menu_a.png"), ("menu/B@2x.png", "th_menu_b.png"),
    ("menu/C@2x.png", "th_menu_c.png"),
    ("inner/now@2x.png", "th_inner_now.png"), ("inner/explore@2x.png", "th_inner_explore.png"),
    ("inner/library@2x.png", "th_inner_library.png"), ("inner/queue@2x.png", "th_inner_queue.png"),
    ("inner/settings@2x.png", "th_inner_settings.png"),
    ("pixel/jukebox_menu@2x.png", "th_px_jukebox.png"), ("pixel/toybox_menu@2x.png", "th_px_toybox.png"),
    ("pixel/deck_queue@2x.png", "th_px_deck.png"), ("pixel/crate_menu@2x.png", "th_px_crate.png"),
    ("pixel/receiver_menu@2x.png", "th_px_receiver.png"), ("pixel/room_now@2x.png", "th_px_room.png"),
    ("room/menu@2x.png", "th_room_menu.png"),
]


def p(*a):
    print(*a, flush=True)


# --------------------------------------------------------------------------- covers


def art_bytes(path):
    """Embedded cover art, the same route as server._extract_art."""
    from mutagen.flac import Picture
    from mutagen.oggopus import OggOpus
    try:
        b64 = (OggOpus(path).tags or {}).get("metadata_block_picture", [None])[0]
        return Picture(base64.b64decode(b64)).data if b64 else None
    except Exception:
        return None


def square(raw, px):
    from PIL import Image
    im = Image.open(io.BytesIO(raw)).convert("RGB")
    w, h = im.size
    s = min(w, h)
    im = im.crop(((w - s) // 2, (h - s) // 2, (w - s) // 2 + s, (h - s) // 2 + s))
    return im.resize((px, px), Image.LANCZOS)


def tile_of(con, vid, px):
    row = con.execute("SELECT path FROM tracks WHERE video_id=?", (vid,)).fetchone()
    if not row or not row[0] or not os.path.exists(row[0]):
        return None
    raw = art_bytes(row[0])
    if not raw:
        return None
    try:
        return square(raw, px)
    except Exception:
        return None


def atlas(tiles, cols, px, name):
    from PIL import Image
    rows = (len(tiles) + cols - 1) // cols
    im = Image.new("RGB", (cols * px, rows * px), (233, 230, 220))
    for i, t in enumerate(tiles):
        im.paste(t, ((i % cols) * px, (i // cols) * px))
    im.save(ASSETS / name, "JPEG", quality=84)


def build_covers(con, cols=24, rows=14, px=96):
    rng = np.random.default_rng(SEED)
    vids = [r[0] for r in con.execute("SELECT video_id FROM tracks ORDER BY video_id")]
    tiles, tried = [], 0
    for i in rng.permutation(len(vids)):
        if len(tiles) >= cols * rows:
            break
        tried += 1
        t = tile_of(con, vids[i], px)
        if t is not None:
            tiles.append(t)
    atlas(tiles, cols, px, "covers.jpg")
    p(f"covers: {len(tiles)} tiles from {tried} tried -> assets/covers.jpg")
    return {"file": "covers.jpg", "cols": cols, "rows": rows, "px": px, "n": len(tiles)}


# --------------------------------------------------------------------------- fingerprints


def load_emb(con):
    z = np.load(EMB, allow_pickle=True)
    ids = z["ids"]
    lib = {r[0] for r in con.execute("SELECT video_id FROM tracks")}
    keep = np.array([v in lib for v in ids])
    X = z["embeddings"][keep].astype(np.float64)
    X /= np.linalg.norm(X, axis=1, keepdims=True) + 1e-12
    return X, ids[keep]


def build_lean(X):
    m = X.mean(0)
    mnorm = float(np.linalg.norm(m))
    rng = np.random.default_rng(SEED)
    a = rng.integers(0, len(X), 40000)
    b = rng.integers(0, len(X), 40000)
    ok = a != b
    raw_cos = float(np.mean(np.sum(X[a[ok]] * X[b[ok]], 1)))
    C = X - m
    C /= np.linalg.norm(C, axis=1, keepdims=True) + 1e-12
    cen_cos = float(np.mean(np.sum(C[a[ok]] * C[b[ok]], 1)))

    u1 = m / mnorm
    S = (X - m)[rng.choice(len(X), 8000, replace=False)]
    _, _, vt = np.linalg.svd(S, full_matrices=False)
    u2 = vt[0] - (vt[0] @ u1) * u1
    u2 /= np.linalg.norm(u2)
    pick = rng.choice(len(X), 320, replace=False)
    before = np.stack([X[pick] @ u1, X[pick] @ u2], 1)
    after = before - np.array([mnorm, 0.0])          # subtracting m moves every tip by -|m| u1
    p(f"lean: n={len(X)}  |mean|={mnorm:.3f}  random cos raw={raw_cos:.3f} centered={cen_cos:.3f}")
    return {
        "n": int(len(X)), "mean_norm": round(mnorm, 3),
        "random_cos_raw": round(raw_cos, 3), "random_cos_centered": round(cen_cos, 3),
        "before": np.round(before, 4).tolist(), "after": np.round(after, 4).tolist(),
        "dim": int(X.shape[1]),
    }, C


def norm_title(s):
    return re.sub(r"[^a-z0-9]+", "", (s or "").lower())[:24]


def build_neighbours(con, C, vids):
    """The hero, its nearest song and a far one (centered cosine), and its 40 nearest."""
    hi = int(np.where(vids == HERO_VID)[0][0])
    cos = C @ C[hi]
    meta = {v: (t, a) for v, t, a in con.execute("SELECT video_id, title, artist FROM tracks")}
    ht = norm_title(meta[HERO_VID][0])
    seen, cands = {ht}, []
    for j in np.argsort(-cos):
        if j == hi:
            continue
        v = str(vids[j])
        nt = norm_title(meta[v][0])
        if nt in seen:
            continue
        t = tile_of(con, v, 96)
        if t is None:
            continue
        seen.add(nt)
        cands.append((v, float(cos[j]), t))
        if len(cands) >= 40:
            break
    atlas([c[2] for c in cands], 8, 96, "cands.jpg")
    near_v = cands[0][0]
    # far: a song near the 0.5th percentile of similarity, with a cover
    order = np.argsort(cos)
    far_v = None
    for j in order[int(len(order) * 0.005):]:
        if tile_of(con, str(vids[j]), 96) is not None:
            far_v = str(vids[j])
            break
    sort = np.argsort(C[hi])
    out = {}
    for key, v in (("hero", HERO_VID), ("near", near_v), ("far", far_v)):
        j = int(np.where(vids == v)[0][0])
        square(art_bytes(con.execute("SELECT path FROM tracks WHERE video_id=?", (v,)).fetchone()[0]),
               480).save(ASSETS / f"fp_{key}.jpg", "JPEG", quality=88)
        out[key] = {"vid": v, "title": meta[v][0], "artist": meta[v][1], "cos": round(float(cos[j]), 3),
                    "cover": f"fp_{key}.jpg", "sorted": np.round(C[j][sort], 4).tolist()}
    out["order"] = sort.tolist()       # rank r of the sorted bars sits at dimension order[r]
    p(f"neighbours: near {out['near']['cos']:+.3f} {out['near']['artist']} / "
      f"far {out['far']['cos']:+.3f} {out['far']['artist']}; {len(cands)} candidates")
    return out, {"file": "cands.jpg", "cols": 8, "px": 96, "n": len(cands),
                 "top": [{"title": meta[v][0], "artist": meta[v][1], "cos": round(c, 3)}
                         for v, c, _ in cands[:5]]}


# --------------------------------------------------------------------------- the radio (v4)

RADIOS = ROOT / "data" / "radio_cache"
GLOW_VID = "0WhRgpIHnEc"          # Kushagra, "Glow": a desi song whose radio is almost all new to me
DUPE_HINT = ("my mind", "broken mind")   # the Vxlious song re-uploaded under each guest's name
LANE = 24


def build_radio(con, C, vids):
    """Chapter 1's radio shots, all real: a seed's YouTube Music radio beside the chain you
    get by always taking the closest-sounding song; the play-together evidence for one pair
    of songs; how many radios are saved; a song too new to have any; the known share of two
    radios; and one song uploaded under several names (data/same_recordings.csv)."""
    import csv as _csv
    from player_server import collab
    idx = {str(v): i for i, v in enumerate(vids)}
    meta = {v: (t, a) for v, t, a in con.execute("SELECT video_id, title, artist FROM tracks")}
    radios = collab.load_radios(str(RADIOS))
    rad = dict(radios)
    listens = collab.load_listens(str(ROOT / "data" / "listens.csv"))
    known = {v for _, v in listens}
    plays = Counter(v for _, v in listens)
    labels = {r["id"]: r for r in _csv.DictReader(open(ROOT / "data" / "song_labels.tsv", encoding="utf-8"),
                                                  delimiter="\t")}
    tiles, tile_at, art = [], {}, {}

    def has_art(v):
        if v not in art:
            art[v] = tile_of(con, v, 96) if v in idx else None
        return art[v] is not None

    def tile(v):
        """atlas index of v's cover (radio.jpg), -1 when it isn't in the library or has none"""
        if v not in tile_at:
            tile_at[v] = len(tiles) if has_art(v) else -1
            if has_art(v):
                tiles.append(art[v])
        return tile_at[v]

    def song(v):
        t, a = meta.get(v, ("", ""))
        return {"vid": v, "title": t, "artist": a, "tile": tile(v), "known": v in known}

    def cos(a, b):
        return round(float(C[idx[a]] @ C[idx[b]]), 3)

    def share(seed):
        m = rad[seed]
        return sum(v in known for v in m) / len(m)

    # the seed the chapter follows: the song on the Wheel in f_wheel, with a long radio, mostly
    # in the library
    seed = WHEEL_SONG
    assert (seed in rad and seed in idx and len(rad[seed]) >= 60
            and sum(m in idx for m in rad[seed]) >= 40 and has_art(seed)), "pick another Wheel song"
    seen_t = {norm_title(meta[seed][0])}
    ytm = []
    for v in rad[seed]:
        if v in idx and norm_title(meta[v][0]) not in seen_t:
            seen_t.add(norm_title(meta[v][0]))
            ytm.append(v)
        if len(ytm) >= LANE:
            break
    chain, used, cur, seen_t = [], {seed}, idx[seed], {norm_title(meta[seed][0])}
    for _ in range(LANE):                   # always the closest-sounding song to the last one
        sims = C @ C[cur]
        for j in np.argsort(-sims):
            v = str(vids[j])
            if v not in used and norm_title(meta[v][0]) not in seen_t:
                break
        used.add(v)
        seen_t.add(norm_title(meta[v][0]))
        chain.append(v)
        cur = idx[v]
    lanes = {"sound": [dict(song(v), sim=cos(seed, v)) for v in chain],
             "ytm": [dict(song(v), sim=cos(seed, v)) for v in ytm]}

    # the 25 Coda lines up for the seed: the web player's own radio (server.radio_station, the
    # engine the H2 runs too); for the skip shot, the later songs most like the third one
    import server
    with server.app.app_context():
        plan = [r.get("id") or r["video_id"] for r in server.radio_station(seed, 25)]
    skip_at = 2
    like = sorted(range(skip_at + 1, skip_at + 9), key=lambda j: -cos(plan[skip_at], plan[j]))[:2]
    queue = {"songs": [dict(song(v), sim=cos(seed, v)) for v in plan], "skip_at": skip_at,
             "like": sorted(like), "like_sim": [cos(plan[skip_at], plan[j]) for j in sorted(like)]}

    # play-together evidence for my most-played song with a long radio: baskets with it, per
    # source, and the partner song seen with it in all three
    ts = next(v for v, _ in plays.most_common()
              if v in rad and v in idx and len(rad[v]) >= 60 and sum(m in idx for m in rad[v]) >= 40
              and has_art(v))
    sits = collab.sittings(listens)
    src = {"radio": [[s] + m for s, m in radios],
           "playlist": [ids for _, ids in collab.load_playlists(str(ROOT / "data" / "playlist_cache"))],
           "sitting": [c for st in sits for c in collab.chunks(st)]}
    with_seed = {k: [b for b in bs if ts in b] for k, bs in src.items()}
    co = {k: Counter(v for b in bs for v in set(b) if v != ts) for k, bs in with_seed.items()}
    pool = [v for v in co["radio"] if v in idx and v in co["playlist"] and v in co["sitting"]] or \
           [v for v in co["radio"] if v in idx and v in co["playlist"]]
    partner = max((v for v in pool if has_art(v)),
                  key=lambda v: co["radio"][v] + co["playlist"][v] + co["sitting"][v])
    examples = {}
    for k, bs in with_seed.items():
        ex = []
        for b in bs:
            if partner in b:
                i, j = b.index(ts), b.index(partner)
                lo = max(0, min(i, j) - 2)
                ex.append([dict(song(v), mark=1 if v == ts else 2 if v == partner else 0)
                           for v in b[lo:lo + 7]])
            if len(ex) >= 3:
                break
        examples[k] = ex
    together = {"seed": song(ts), "partner": song(partner),
                "counts": {k: co[k][partner] for k in src}, "with_seed": {k: len(b) for k, b in with_seed.items()},
                "examples": examples}

    # a song too new for any of that: the latest first listen in no radio and no playlist
    in_any = set(rad) | {m for _, ms in radios for m in ms} | {v for b in src["playlist"] for v in b}
    first = {}
    for t, v in listens:
        first.setdefault(v, t)
    fresh = next(v for v in sorted(first, key=first.get, reverse=True)
                 if v in idx and v not in in_any and has_art(v))
    sims = C @ C[idx[fresh]]
    near, seen_t = [], {norm_title(meta[fresh][0])}
    for j in np.argsort(-sims):
        v = str(vids[j])
        if norm_title(meta[v][0]) in seen_t or not has_art(v):
            continue
        seen_t.add(norm_title(meta[v][0]))
        near.append(dict(song(v), sim=round(float(sims[j]), 3)))
        if len(near) >= 6:
            break

    # how much of a radio I already know: Glow's, and the game soundtrack radio that's most known
    game = next(s for s in sorted((s for s in rad if len(rad[s]) >= 60 and labels.get(s, {}).get("kind") == "game"
                                    and s in idx), key=lambda s: (-share(s), s)) if has_art(s))
    familiar = []
    for s in (GLOW_VID, game):
        familiar.append({"seed": song(s), "share": round(share(s), 3), "n": len(rad[s]),
                         "slots": [song(v) for v in rad[s][:LANE]]})

    # one song under several names: the same_recordings.csv pairs around the Vxlious song
    pairs = list(_csv.DictReader(open(ROOT / "data" / "same_recordings.csv", encoding="utf-8")))
    group = {v for v, (t, a) in meta.items() if any(h in (t or "").lower() for h in DUPE_HINT)
             and "vxlious" in f"{t} {a}".lower()}
    same = [r for r in pairs if float(r["cover_short"]) >= 0.6]
    grew = True
    while grew:                             # the copies of copies, the way radio.works joins them
        grew = False
        for r in same:
            if (r["a"] in group) != (r["b"] in group):
                group |= {r["a"], r["b"]}
                grew = True
    score = [float(r["cover_short"]) for r in same if r["a"] in group and r["b"] in group]
    dupes = {"songs": [song(v) for v in sorted(group, key=lambda v: meta[v][1].lower())][:8],
             "n": len(group), "melody": round(float(np.median(score)), 2) if score else None}

    fresh_song = song(fresh)                # (every song() call before the atlas is written)
    atlas(tiles, 12, 96, "radio.jpg")
    p(f"radio: seed {meta[seed][1]} - {meta[seed][0]}; partner {meta[partner][0]} "
      f"{together['counts']}; fresh {meta[fresh][0]}; familiar Glow {familiar[0]['share']:.0%}, "
      f"{meta[game][0]} {familiar[1]['share']:.0%}; dupes {dupes['n']}; {len(radios)} radios; {len(tiles)} covers")
    return {"seed": song(seed), "lanes": lanes, "queue": queue, "together": together, "radios": len(radios),
            "fresh": {"song": fresh_song, "near": near}, "familiar": familiar, "dupes": dupes,
            # docs/RADIO_ENGINE.md, "Why": 1,572 signed-in radios (scripts/eval_ytm.py), quoted not re-run;
            # P@25 measured 2026-12-24 with eval_ytm.py's functions, on the same 100 radios (fetched
            # since October, hidden from the model); the radio alone over 400: 30.4%
            "bench": {"p25_old": 2.7, "p25_new": 29.8, "test_radios": 100, "sim_ytm": [0.56, 0.52], "sim_old": [0.60, 0.35],
                      "known_ytm": 34, "known_old": 5, "radios": 1572},
            "atlas": {"file": "radio.jpg", "cols": 12, "px": 96, "n": len(tiles)}}


def run_radio_parity():
    """firmware/tools/test_radio_parity.py: the C radio (omp_radio.c) against radio.py, on the
    card's pack when it's in, else the copy in data/h2_pack_2026-10-22."""
    pack = Path("E:/.coda/pack")
    if not (pack / "radio.bin").exists():
        pack = ROOT / "data" / "h2_pack_2026-10-22"
    out = subprocess.run([sys.executable, str(ROOT / "firmware" / "tools" / "test_radio_parity.py"), str(pack), "400"],
                         capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=900,
                         env=dict(os.environ, PYTHONUTF8="1"))
    m = re.search(r"(\d+)/(\d+) identical picks", out.stdout)
    assert m and m[1] == m[2], f"radio parity did not pass:\n{out.stdout}\n{out.stderr}"
    p(f"radio parity: {m[1]}/{m[2]} identical picks ({pack})")
    return {"cases": int(m[2]), "match": int(m[1])}


def build_genres():
    """Chapter 4's labels: every card song's genre from data/song_labels.tsv (song_labels.genres,
    the same mapping the card's Genres use), the biggest game series, and the card's soundtrack
    count (scripts/h2_crates.py, 2026-11-23: 679 crates)."""
    import song_labels as sl
    facts = sl.load()
    g = Counter(sl.genres(facts).values())
    series = Counter(f["series"] for f in facts.values() if f.get("kind") == "game" and f.get("series"))
    p(f"genres: {len(facts)} songs labelled, {len(g)} genres")
    return {"genres": len(g), "soundtracks": 679, "labelled": len(facts),
            "names": [[n, c] for n, c in g.most_common()],
            "series": [[s, n] for s, n in series.most_common(10)]}


# --------------------------------------------------------------------------- device facts


def code_lines():
    """Coda's C: the UI, the brain (core), the hardware layer (plat) and the Rockbox side."""
    groups = {"ui": "firmware/ui", "core": "firmware/core", "plat": "firmware/plat",
              "rockbox": "firmware/rockbox/coda"}
    files = []
    for g, d in groups.items():
        for f in sorted((ROOT / d).rglob("*")):
            if f.suffix in (".c", ".h"):
                n = sum(1 for _ in f.open(encoding="utf-8", errors="replace"))
                files.append({"name": f.name, "group": g, "lines": n})
    total = sum(f["lines"] for f in files)
    files.sort(key=lambda f: -f["lines"])
    p(f"code: {total} lines of C in {len(files)} files")
    return {"total": total, "files": files[:14], "n_files": len(files)}


def copy_png(src, dst):
    """the device shots are raw PNGs (~0.9 MB a frame); recompress, pixels unchanged."""
    from PIL import Image
    Image.open(src).convert("RGB").save(dst, "PNG", optimize=True)


def copy_media():
    h2 = ROOT / "docs" / "h2"
    for s in SCREENS:
        copy_png(h2 / "c" / f"{s}@2x.png", ASSETS / f"{s}.png")
    for s in FILM:
        copy_png(h2 / "film" / f"{s}@2x.png", ASSETS / f"{s}.png")
    # the boot animation the user approved is boot.gif (rendered by the device code); the
    # boot_*.png frames beside it are left over from the first, rejected turntable version
    from PIL import Image, ImageSequence
    for f in ASSETS.glob("boot_*.png"):
        f.unlink()
    boot, boot_ms = [], []
    for i, fr in enumerate(ImageSequence.Iterator(Image.open(h2 / "boot" / "boot.gif"))):
        name = f"boot_{i:02d}.png"
        fr.convert("RGB").save(ASSETS / name, "PNG", optimize=True)
        boot.append(name)
        boot_ms.append(int(fr.info.get("duration", 33)))
    themes = []
    for src, name in THEMES:
        if (h2 / src).exists():
            copy_png(h2 / src, ASSETS / name)
            themes.append(name)
    assert (ASSETS / "web.png").exists(), "assets/web.png missing: run `node viz/coda/capture.js web` with server.py up"
    p(f"media: {len(SCREENS) + len(FILM)} device renders, {len(boot)} boot frames ({sum(boot_ms)} ms), "
      f"{len(themes)} theme mockups")
    return {"screens": SCREENS + FILM, "boot": boot, "boot_ms": boot_ms, "themes": themes}


# --------------------------------------------------------------------------- audio


def lufs(path):
    err = subprocess.run([FFMPEG, "-hide_banner", "-i", str(path), "-af",
                          "ebur128=framelog=quiet", "-f", "null", os.devnull],
                         stderr=subprocess.PIPE).stderr.decode("utf-8", "ignore")
    m = re.findall(r"I:\s+(-?\d+(?:\.\d+)?)\s+LUFS", err)
    return float(m[-1]) if m else None


def cut(path, start, seconds, gain, out, fade_in):
    af = (f"volume={gain:.4f},alimiter=limit=0.92,afade=t=in:d={fade_in:.2f},"
          f"afade=t=out:st={max(0.1, seconds - 0.8):.2f}:d=0.8")
    subprocess.run([FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
                    "-ss", f"{start:.3f}", "-t", f"{seconds:.2f}", "-i", path,
                    "-vn", "-map", "0:a:0", "-ac", "1", "-ar", "44100", "-af", af,
                    "-c:a", "aac", "-b:a", "128k", str(out)], check=True)


def find_hit(path, lo=59.0, hi=64.0):
    """Polytope drops after a near-silent breath at ~61 s: find that onset at 10 ms."""
    raw = subprocess.run([FFMPEG, "-v", "error", "-ss", f"{lo}", "-t", f"{hi - lo}", "-i", path,
                          "-vn", "-map", "0:a:0", "-ac", "1", "-ar", "8000", "-f", "f32le", "-"],
                         stdout=subprocess.PIPE, check=True).stdout
    y = np.frombuffer(raw, "<f4")
    win = 80
    e = np.array([np.sqrt(np.mean(y[i:i + win] ** 2)) + 1e-9 for i in range(0, len(y) - win, win)])
    db = 20 * np.log10(e)
    quiet = int(np.argmin(db))                          # the breath
    rise = quiet + int(np.argmax(db[quiet:quiet + 60] > db.max() - 12))
    return lo + rise * win / 8000.0


def build_clips(con):
    out = {}
    for key, vid, start, secs, target, gain, credit in CLIPS:
        path, dur, g, title, artist = con.execute(
            "SELECT path, duration, r128_gain_db, title, artist FROM tracks WHERE video_id=?",
            (vid,)).fetchone()
        fade_in = 0.6
        if start is None:
            start = find_hit(path) - 0.03
            fade_in = 0.02
        secs = min(secs, float(dur) - start - 0.2)
        mult = 1.0 if g is None else min(1.0, 10 ** ((float(g) + LOUDNESS_OFFSET_DB) / 20.0))
        f = ASSETS / f"clip_{key}.m4a"
        cut(path, start, secs, mult, f, fade_in)
        got = lufs(f)
        makeup = 0.0
        if got is not None and got < target:
            makeup = min(MAKEUP_MAX, target - got)
            if makeup > 0.5:
                cut(path, start, secs, mult * 10 ** (makeup / 20.0), f, fade_in)
        got2 = lufs(f)
        p(f"clip {key}: {artist} - {title[:50]}  start {start:.2f}s  {secs:.0f}s  "
          f"makeup {makeup:+.1f} dB  {got2:.1f} LUFS")
        out[key] = {"file": f.name, "vid": vid, "title": title, "artist": artist,
                    "start": round(start, 3), "len": round(secs, 2), "lufs": got2,
                    "gain": gain, "credit": credit.format(artist=artist)}
    return out


# --------------------------------------------------------------------------- fonts


def fonts():
    """Archivo Black is copied; Archivo and Inconsolata are variable fonts here, so they
    are instanced at the weights the film uses and subset to Latin + the few symbols."""
    from fontTools.ttLib import TTFont
    from fontTools.varLib import instancer
    from fontTools import subset
    src = ROOT / "firmware" / "assets" / "fonts"
    shutil.copyfile(ROOT / "viz" / "think" / "assets" / "archivo-black-400.woff2",
                    ASSETS / "archivo-black-400.woff2")
    text = ("".join(chr(c) for c in range(0x20, 0x7f)) +
            "\u2019\u2018\u201c\u201d\u2013\u2014\u2026\u00d7\u2192\u2190\u00b7\u2713\u2212\u00e9\u00a0")
    for name, file, wght in [("archivo-400", "Archivo.ttf", 400),
                             ("archivo-600", "Archivo.ttf", 600),
                             ("inconsolata-500", "Inconsolata.ttf", 500)]:
        f = TTFont(src / file)
        if "fvar" in f:
            axes = {a.axisTag: a.defaultValue for a in f["fvar"].axes}
            axes["wght"] = wght
            if "wdth" in axes:
                axes["wdth"] = 100
            f = instancer.instantiateVariableFont(f, axes)
        opts = subset.Options()
        opts.flavor = "woff2"
        opts.layout_features = ["kern", "liga", "tnum", "lnum"]
        sub = subset.Subsetter(opts)
        sub.populate(text=text)
        sub.subset(f)
        f.flavor = "woff2"
        f.save(ASSETS / f"{name}.woff2")
    p("fonts: archivo-black-400, archivo-400, archivo-600, inconsolata-500 (woff2)")


# --------------------------------------------------------------------------- main


def main():
    con = sqlite3.connect(DB)
    if sys.argv[1:] == ["clips"]:           # just the music, into the existing coda_data.json
        path = OUT / "coda_data.json"
        data = json.loads(path.read_text(encoding="utf-8"))
        for f in ASSETS.glob("clip_*.m4a"):
            f.unlink()
        data["clips"] = build_clips(con)
        path.write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")
        p("wrote coda_data.json (clips only)")
        return
    n_tracks = con.execute("SELECT COUNT(*) FROM tracks").fetchone()[0]
    X, vids = load_emb(con)
    _lean, C = build_lean(X)                # the centered fingerprints
    fp, _cands = build_neighbours(con, C, vids)
    data = {
        "built": datetime.now().isoformat(timespec="seconds"),
        "library_tracks": n_tracks,
        "fp": fp,
        "covers": build_covers(con),
        "radio": build_radio(con, C, vids),
        "parity": run_radio_parity(),
        "labels": build_genres(),
        "code": code_lines(),
        "device": {"name": "HiFi Walker H2", "price": "$124", "card_songs": 53481, "card_gb": 256,   # the 2026-11-23 sync
                   "plugin_mb": 2, "os_heap_mb": 16, "audio_buf_mb": 7.8, "ram_mb": 32},
        "media": copy_media(),
        "clips": build_clips(con),
    }
    fonts()
    (OUT / "coda_data.json").write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")
    p(f"wrote coda_data.json ({(OUT / 'coda_data.json').stat().st_size / 1e3:.0f} KB)")


if __name__ == "__main__":
    main()
