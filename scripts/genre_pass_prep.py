#!/usr/bin/env python3
r"""Genre/soundtrack pass, step 1: the card's songs, in chunks for an LLM labelling pass.

Every song on the card (E:\.coda\pack) that data/song_labels.tsv doesn't have yet goes into
<dir>/in_NN.tsv: first the songs without an album tag, sorted by artist so a chunk sees an
artist's songs together, then the official album rips (harvest_ost_playlists /
harvest_ytm_albums) by album. Each line: id, artist, title, album. The labeller follows
docs/h2/genre_pass_SPEC.md and writes <dir>/out_NN.tsv; then genre_pass_check.py and
genre_pass_merge.py (same --dir).

  .venv\Scripts\python scripts\genre_pass_prep.py --pack E:\.coda\pack --dir data\genre_pass_2026-11
The first pass (2026-10-25, every song on the card) is data/genre_pass.
"""
import argparse
import sqlite3
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from h2_crates import read_pack  # noqa: E402
from h2_layout import short_id  # noqa: E402
import song_labels  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
CH = 450


def clean(s):
    return " ".join((s or "").replace("\t", " ").split())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pack", default=r"E:\.coda\pack")
    ap.add_argument("--dir", required=True, help="a new folder for this pass's chunks")
    args = ap.parse_args()
    out = Path(args.dir)
    if any(out.glob("out_*.tsv")):
        sys.exit(f"{out} already has a pass's labels in it: use a new --dir")
    vids, _recs, _s = read_pack(Path(args.pack))
    on = set(vids)
    have = {short_id(v) for v in song_labels.load()}
    con = sqlite3.connect(ROOT / "data" / "library.db")
    rows = [r for r in con.execute("SELECT video_id, artist, title, album FROM tracks")
            if short_id(r[0]) in on and short_id(r[0]) not in have]
    loose = sorted((r for r in rows if not (r[3] or "").strip()),
                   key=lambda r: (clean(r[1]).lower(), clean(r[2]).lower()))
    rips = sorted((r for r in rows if (r[3] or "").strip()),
                  key=lambda r: (clean(r[3]).lower(), clean(r[2]).lower()))
    out.mkdir(parents=True, exist_ok=True)
    for f in out.glob("in_*.tsv"):
        f.unlink()
    k = 0
    for part in (loose, rips):                     # a chunk never mixes the two
        for s in range(0, len(part), CH):
            lines = ["\t".join((r[0], clean(r[1]), clean(r[2]), clean(r[3]))) for r in part[s:s + CH]]
            (out / f"in_{k:02d}.tsv").write_text("\n".join(lines) + "\n", encoding="utf-8")
            k += 1
    print(f"card {len(vids)} songs, {len(have & on)} labelled already; {len(loose)} songs + "
          f"{len(rips)} album rips to label -> {k} chunks in {out}")


if __name__ == "__main__":
    main()
