#!/usr/bin/env python3
r"""Same recording under another upload, found by melody: data/same_recordings.csv.

The library holds one song several times when other channels re-upload it under their
own names. 10-27: ten copies of Vxlious's "My Mind" (Big GZ, Sayn, SB Locca... "feat.
Vxlious"; Chris Steez's "Broken Mind"; Quinton's "Hurt"), each the same first 100 s with
one guest verse swapped, and a Signs radio on the H2 played four of them back to back,
because radio.work_key (first artist + title) saw ten songs.

Neither metadata nor MuQ tells them apart: the copies sit at MuQ 0.94-0.99 of each other
and Vxlious's other songs at 0.94-0.97. The hum index does (data/salience_index: the
top-3 melody-salience peaks per 0.1 s of every song): align two songs' pitch rolls at
their best lag (+-30 s) and count the frames where they agree. Copies agree on 62-86% of
the shorter song, different songs on 7-31%, even same artist, same beat maker.

Candidates are each library song's MuQ neighbours (data/muq_embeddings.npz, cosine, top
TOP_K) at sim >= --sim (library.db `neighbors` misses songs added since it was built: 5k
on 10-27, the original "My Mind" among them); each is scored and written with both coverages (of the shorter and of the longer song), so a single
track inside a 40-minute compilation shows as covering the short one only.

  .venv\Scripts\python scripts\same_recordings.py [--sim 0.92] [--workers 8]
"""
from __future__ import annotations

import argparse
import csv
import glob
import os
import sqlite3
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
DB = ROOT / "data" / "library.db"
SAL = ROOT / "data" / "salience_index"
FLAT = SAL / "flat"                # the shards as one memory-mappable array (built on first run)
OUT = ROOT / "data" / "same_recordings.csv"
NB = 72                            # semitone bins (MIDI 24..95)
EMB = ROOT / "data" / "muq_embeddings.npz"
TOP_K = 150
MAX_LAG = 300                      # frames of 0.1 s
AGREE = 0.5                        # a frame agrees at this cosine of the two pitch rolls


def flatten():
    """data/salience_index/shard_*.npz -> flat/{ids.npy, ptr.npy, bins.npy, vals.npy}."""
    if (FLAT / "ptr.npy").exists():
        return
    FLAT.mkdir(exist_ok=True)
    ids, bins, vals, ptr = [], [], [], [0]
    for p in sorted(glob.glob(str(SAL / "shard_*.npz"))):
        z = np.load(p)
        ids += [str(v) for v in z["ids"]]
        bins.append(z["bins"]); vals.append(z["vals"])
        ptr += list(ptr[-1] + z["ptr"][1:])
    np.save(FLAT / "bins.npy", np.concatenate(bins))
    np.save(FLAT / "vals.npy", np.concatenate(vals))
    np.save(FLAT / "ids.npy", np.array(ids))
    np.save(FLAT / "ptr.npy", np.asarray(ptr, dtype=np.int64))


_IDX = {}


def _index():
    if not _IDX:
        ids = np.load(FLAT / "ids.npy")
        _IDX.update(pos={str(v): i for i, v in enumerate(ids)}, ptr=np.load(FLAT / "ptr.npy"),
                    bins=np.load(FLAT / "bins.npy", mmap_mode="r"),
                    vals=np.load(FLAT / "vals.npy", mmap_mode="r"))
    return _IDX


@lru_cache(maxsize=256)
def roll(vid):
    """(T, NB) pitch roll: each frame's salience peaks on semitones, a semitone either side
    at half weight (tuning wobble), rows unit length (0 where silent)."""
    ix = _index()
    i = ix["pos"].get(vid)
    if i is None:
        return None
    a, b = ix["ptr"][i], ix["ptr"][i + 1]
    pk, s = np.asarray(ix["bins"][a:b]), np.asarray(ix["vals"][a:b]).astype(np.float32) / 255
    T = len(pk)
    M = np.zeros((T, NB), np.float32)
    semi = np.clip(pk // 5, 0, NB - 1)
    rows = np.arange(T)
    for k in range(pk.shape[1]):
        np.maximum.at(M, (rows, semi[:, k]), s[:, k])
    M = np.maximum(M, np.maximum(np.roll(M, 1, 1), np.roll(M, -1, 1)) * 0.5)
    n = np.linalg.norm(M, axis=1, keepdims=True)
    return np.divide(M, n, out=np.zeros_like(M), where=n > 0)


def score(a, b):
    """(frames agreeing / shorter song, / longer song, lag in s) at the best lag."""
    A, B = roll(a), roll(b)
    if A is None or B is None or len(A) < 50 or len(B) < 50:
        return None
    n = 1 << int(np.ceil(np.log2(max(len(A), len(B)) + MAX_LAG + 1)))
    xc = np.fft.irfft((np.fft.rfft(A, n, axis=0) * np.conj(np.fft.rfft(B, n, axis=0))).sum(1), n)
    lags = np.r_[np.arange(0, MAX_LAG + 1), np.arange(-MAX_LAG, 0)]
    lag = int(lags[np.argmax(xc[lags % n])])
    a0, b0 = max(0, lag), max(0, -lag)
    m = min(len(A) - a0, len(B) - b0)
    hit = int(((A[a0:a0 + m] * B[b0:b0 + m]).sum(1) > AGREE).sum())
    return hit / min(len(A), len(B)), hit / max(len(A), len(B)), lag / 10


def candidates(ids, sim):
    """[(a, b, cosine)] once per pair: each song's TOP_K nearest library songs by MuQ at >= sim."""
    z = np.load(EMB)
    pos = {str(v): i for i, v in enumerate(z["ids"])}
    ids = sorted(v for v in ids if v in pos)
    X = z["embeddings"][[pos[v] for v in ids]].astype(np.float32)
    X /= np.linalg.norm(X, axis=1, keepdims=True) + 1e-9
    out = []
    for s0 in range(0, len(ids), 2000):
        S = X[s0:s0 + 2000] @ X.T
        for r in range(len(S)):
            i = s0 + r
            row = S[r]
            row[i] = -1
            top = np.argpartition(-row, TOP_K)[:TOP_K]
            out += [(ids[i], ids[j], float(row[j])) for j in top if j > i and row[j] >= sim]
    return out


def _work(pairs):
    out = []
    for a, b, sim in pairs:
        s = score(a, b)
        if s is not None:
            out.append((a, b, sim, *s))
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--sim", type=float, default=0.92, help="MuQ neighbour sim to score (default 0.92)")
    ap.add_argument("--workers", type=int, default=8)
    ap.add_argument("--limit", type=int, default=0, help="score only the first N pairs (timing)")
    args = ap.parse_args(argv)
    t0 = time.time()
    flatten()
    con = sqlite3.connect(f"file:{DB}?mode=ro", uri=True)
    lib = {v for (v,) in con.execute("SELECT video_id FROM tracks")}
    pairs = candidates(lib & set(_index()["pos"]), args.sim)
    if args.limit:
        pairs = pairs[:args.limit]
    print(f"{len(pairs)} pairs at MuQ >= {args.sim} ({time.time() - t0:.0f} s)", flush=True)
    chunks = [pairs[i:i + 2000] for i in range(0, len(pairs), 2000)]
    rows, t1 = [], time.time()
    with ProcessPoolExecutor(args.workers) as ex:
        for i, r in enumerate(ex.map(_work, chunks)):
            rows += r
            if i % 10 == 9:
                el = time.time() - t1
                print(f"  {len(rows)}/{len(pairs)} scored, {el:.0f} s, ~{el / (i + 1) * (len(chunks) - i - 1):.0f} s left",
                      flush=True)
    tmp = OUT.with_suffix(".tmp")
    with open(tmp, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["a", "b", "muq", "cover_short", "cover_long", "lag_s"])
        for r in sorted(rows, key=lambda r: -r[3]):
            w.writerow([r[0], r[1], f"{r[2]:.4f}", f"{r[3]:.3f}", f"{r[4]:.3f}", f"{r[5]:.1f}"])
    os.replace(tmp, OUT)
    print(f"wrote {OUT} ({len(rows)} pairs, {time.time() - t0:.0f} s)")


if __name__ == "__main__":
    sys.exit(main())
