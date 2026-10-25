#!/usr/bin/env python3
r"""Genre/soundtrack pass, step 2: check the labeller's out_NN.tsv files against in_NN.tsv.

Reports per chunk how many lines came back, how many are malformed (unknown kind / version /
style / mood, wrong column count) and which ids are missing; --redo writes the missing and
malformed songs to redo_NN.tsv for another round (their labels then come back as
redo_out_NN.tsv, which wins over out_NN.tsv). --write gathers every good label into
data/genre_pass/labels.tsv.

  .venv\Scripts\python scripts\genre_pass_check.py [--dir data\genre_pass] [--redo] [--write]
"""
import argparse
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DIR = ROOT / "data" / "genre_pass"
KINDS = {"game", "anime", "film", "tv", "none"}
VERSIONS = {"original", "remix", "cover", "edit", "mashup", "song"}
STYLES = set("""orchestral piano ambient chiptune rock metal jazz funk electronic synthwave lofi
hiphop animerap phonk montagem futurefunk citypop vaporwave pop jpop kpop desi rnb classical folk
latin vocaloid other""".split())
MOODS = {"calm", "upbeat", "intense", "sad", "epic"}


def read_in(p):
    out = []
    for line in p.read_text(encoding="utf-8").splitlines():
        if line.strip():
            out.append(line.split("\t")[0])
    return out


def parse_out(p):
    """id -> (kind, source, version, style, mood) for the well-formed lines; bad count."""
    good, bad = {}, 0
    if not p.exists():
        return good, bad
    for line in p.read_text(encoding="utf-8-sig").splitlines():
        if not line.strip():
            continue
        f = [x.strip() for x in line.split("\t")]
        if len(f) == 5 and f[1] == "none":            # "none" with the empty source dropped
            f = [f[0], f[1], ""] + f[2:]
        if len(f) == 6 and not f[1] and f[2] == "none":   # kind and the empty source swapped
            f = [f[0], "none", ""] + f[3:]
        if len(f) != 6:
            bad += 1
            continue
        vid, kind, src, ver, sty, mood = f
        kind, ver, sty, mood = kind.lower(), ver.lower(), sty.lower().replace(" ", ""), mood.lower()
        sty = {"hip-hop": "hiphop", "hiphop/rap": "hiphop", "anime-rap": "animerap",
               "future-funk": "futurefunk", "city-pop": "citypop", "j-pop": "jpop",
               "k-pop": "kpop", "r&b": "rnb"}.get(sty, sty)
        if kind not in KINDS or ver not in VERSIONS or sty not in STYLES or mood not in MOODS:
            bad += 1
            continue
        if kind == "none":
            src = ""
        good[vid] = (kind, src, ver, sty, mood)
    return good, bad


def main():
    global DIR
    ap = argparse.ArgumentParser()
    ap.add_argument("--redo", action="store_true")
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--dir", default=str(DIR), help="the pass's folder (genre_pass_prep.py --dir)")
    args = ap.parse_args()
    DIR = Path(args.dir)
    lines = {}
    for p in DIR.glob("in_*.tsv"):
        for line in p.read_text(encoding="utf-8").splitlines():
            if line.strip():
                lines[line.split("\t")[0]] = line
    allgood, tot_missing = {}, 0
    for p in sorted(DIR.glob("in_*.tsv")):
        k = p.stem[3:]
        ids = read_in(p)
        good, bad = parse_out(DIR / f"out_{k}.tsv")
        rgood, rbad = parse_out(DIR / f"redo_out_{k}.tsv")
        good.update(rgood)
        missing = [v for v in ids if v not in good]
        extra = len(set(good) - set(ids))
        tot_missing += len(missing)
        state = "-" if not (DIR / f"out_{k}.tsv").exists() else f"{len(ids) - len(missing)}/{len(ids)}"
        print(f"  {k}: {state}  bad {bad + rbad}  missing {len(missing)}  extra {extra}")
        allgood.update({v: good[v] for v in ids if v in good})
        if args.redo and missing and (DIR / f"out_{k}.tsv").exists():
            (DIR / f"redo_{k}.tsv").write_text("\n".join(lines[v] for v in missing) + "\n",
                                               encoding="utf-8")
    print(f"labelled {len(allgood)} of {len(lines)}; missing {tot_missing}")
    if args.write:
        out = ["\t".join((v,) + allgood[v]) for v in sorted(allgood)]
        (DIR / "labels.tsv").write_text("\n".join(out) + "\n", encoding="utf-8")
        print(f"wrote {DIR / 'labels.tsv'}")


if __name__ == "__main__":
    main()
