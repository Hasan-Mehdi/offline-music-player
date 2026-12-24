#!/usr/bin/env python3
r"""Genre/soundtrack pass, step 3: tidy the sources, then write data/song_labels.tsv.

  --prep-sources   every distinct source the labeller wrote (plus the album rips' album
                   names), variants folded together (accents, case, punctuation, "&"/"and"),
                   -> data/genre_pass/src_in_NN.tsv for the docs/h2/genre_pass_SPEC_SOURCES.md pass
                   (key, songs, kind, examples). The labeller writes src_out_NN.tsv
                   (key, name, series, platform, keep).
  --write          labels.tsv + src_out_*.tsv (of every pass) -> data/song_labels.tsv, one
                   line per song (songs of earlier passes kept):
                   id, kind, source, series, version, platform, chip, style, mood
                   (chip = the sound chip a chip-music track is made on, from its title or
                   its game's platform; see song_labels.chip_of).

  .venv\Scripts\python scripts\genre_pass_merge.py [--dir data\genre_pass] --prep-sources
  .venv\Scripts\python scripts\genre_pass_merge.py [--dir data\genre_pass] --write
A later pass's --prep-sources lists only the names no earlier pass tidied.
"""
import argparse
import re
import sqlite3
import sys
import unicodedata
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import song_labels  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
DIR = ROOT / "data" / "genre_pass"
CH = 400


def fold_key(s):
    """Spelling-blind key: 'Pokemon Legends ZA' == 'Pokémon Legends: Z-A'."""
    s = unicodedata.normalize("NFKD", s or "").lower()
    s = "".join(c for c in s if not unicodedata.combining(c))
    s = s.replace("&", " and ").replace("+", " and ")
    s = re.sub(r"[^a-z0-9]+", "", s)
    return s


def read_labels():
    out = {}
    for line in (DIR / "labels.tsv").read_text(encoding="utf-8").splitlines():
        f = line.split("\t")
        if len(f) == 6:
            out[f[0]] = f[1:]
    return out


def song_rows():
    con = sqlite3.connect(ROOT / "data" / "library.db")
    return {r[0]: r for r in con.execute("SELECT video_id, artist, title, album FROM tracks")}


def prep_sources():
    labels, rows, known = read_labels(), song_rows(), read_sources()
    groups = defaultdict(lambda: {"names": Counter(), "kinds": Counter(), "ex": []})
    for vid, (kind, src, ver, sty, mood) in labels.items():
        if kind == "none":
            continue
        r = rows.get(vid)
        album = ((r[3] or "").strip() if r else "")
        for name in {src.strip(), album} - {""}:
            if fold_key(name) in known:
                continue
            g = groups[fold_key(name)]
            g["names"][name] += 1
            g["kinds"][kind] += 1
            if len(g["ex"]) < 3 and r:
                g["ex"].append((r[2] or "")[:70])
    items = sorted(groups.values(), key=lambda g: g["names"].most_common(1)[0][0].lower())
    for f in DIR.glob("src_in_*.tsv"):
        f.unlink()
    k = 0
    for s in range(0, len(items), CH):
        lines = []
        for g in items[s:s + CH]:
            key = g["names"].most_common(1)[0][0]
            lines.append("\t".join((key, str(sum(g["names"].values())), g["kinds"].most_common(1)[0][0],
                                   " | ".join(x.replace("\t", " ") for x in g["ex"]))))
        (DIR / f"src_in_{k:02d}.tsv").write_text("\n".join(lines) + "\n", encoding="utf-8")
        k += 1
    print(f"{len(items)} distinct sources -> {k} chunks (src_in_NN.tsv)")


def read_sources():
    """fold_key(raw name) -> (name, series, platform, keep)"""
    out = {}
    for p in sorted(ROOT.glob("data/genre_pass*/src_out_*.tsv")):
        for line in p.read_text(encoding="utf-8-sig").splitlines():
            f = [x.strip() for x in line.split("\t")]
            if len(f) < 5 or not f[0]:
                continue
            out[fold_key(f[0])] = (f[1] or f[0], f[2], f[3], f[4].lower() != "no")
    return out


def write():
    labels, rows, srcmap = read_labels(), song_rows(), read_sources()
    # every raw spelling folds onto its group's key, which the sources pass named
    unknown = Counter()
    out = {}
    path = ROOT / "data" / "song_labels.tsv"
    if path.exists():                     # earlier passes' songs stay
        for line in path.read_text(encoding="utf-8").splitlines()[1:]:
            out[line.split("\t", 1)[0]] = line
    for vid, (kind, src, ver, sty, mood) in sorted(labels.items()):
        r = rows.get(vid)
        album = ((r[3] or "").strip() if r else "")
        raw = album or src            # an album rip's album is the soundtrack it's from
        name = series = platform = ""
        if kind != "none" and raw:
            hit = srcmap.get(fold_key(raw)) or srcmap.get(fold_key(src))
            if hit and hit[3]:
                name, series, platform = hit[0], hit[1], hit[2]
            elif not hit:                 # not tidied yet: as the labeller wrote it
                name = raw
                unknown[raw] += 1
        title = (r[2] or "") if r else ""
        artist = (r[1] or "") if r else ""
        chip = song_labels.chip_of(title, artist, platform if ver == "original" else "", sty)
        out[vid] = "\t".join((vid, kind, name, series, ver, platform, chip, sty, mood))
    path.write_text("id\tkind\tsource\tseries\tversion\tplatform\tchip\tstyle\tmood\n" +
                    "\n".join(out[v] for v in sorted(out)) + "\n", encoding="utf-8")
    print(f"wrote data/song_labels.tsv: {len(out)} songs; sources not in the tidy list: "
          f"{sum(unknown.values())} songs / {len(unknown)} names")
    for n, c in unknown.most_common(15):
        print(f"   {c:4} {n}")


def main():
    global DIR
    ap = argparse.ArgumentParser()
    ap.add_argument("--prep-sources", action="store_true")
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--dir", default=str(DIR), help="the pass's folder (genre_pass_prep.py --dir)")
    a = ap.parse_args()
    DIR = Path(a.dir)
    if a.prep_sources:
        prep_sources()
    if a.write:
        write()


if __name__ == "__main__":
    main()
