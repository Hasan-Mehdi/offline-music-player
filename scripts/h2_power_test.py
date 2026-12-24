r"""What each change in the H2's power test would save (Coda OS, Settings > Sleep > Power test,
which writes /.coda/power_test.csv).

  .venv\Scripts\python scripts\h2_power_test.py --card E:\          # the last run
  .venv\Scripts\python scripts\h2_power_test.py --file x.csv --all  # every run in a copy

The player has no current meter, so the test reads the battery's voltage instead: the more
the player draws, the more the voltage sags (the cell's own resistance, a few tenths of an
ohm). Each change is switched on and off in turns, 15 s a half, four pairs; within a pair
the difference between the halves is the change's effect, in mV. A pair is dropped if
either half had the screen lit, a pause or Bluetooth not streaming (the flags L, P, B).
The card (D) is touched in nearly every half -- Coda saves its queue and logs every few
seconds, a few ms each, too little to move a 12 s average -- and a new song (T) is a few
seconds of reading: both kept unless --strict. The "nothing" step changes nothing, so its
pairs are the noise.

mV become mA through the resistance, which isn't known: shown for 0.15 and 0.30 ohm, the
range for a small phone-style cell with its protection board. Hours assume the draw of
pocket use (--ma, from battery.csv: ~9 %/h of 1300 mAh on the earbuds = ~117 mA).
"""
import argparse
import math
from pathlib import Path

ICC_MA = [0, 25, 50, 75, 100, 125, 150, 175, 200, 300, 400, 500, 600, 700, 800, 900, 1000]
CV = {1: "4.0 V", 2: "4.1 V", 3: "4.2 V", 4: "4.35 V", 5: "4.4 V"}
RAILS = ["dcdc1", "dcdc2", "dcdc3", "dcdc4", "dcdc5", "aldo1", "aldo2", "aldo3", "aldo4",
         "bldo1", "bldo2", "dldo1", "dldo2", "cpusldo"]
WHAT = {"nothing": "nothing (the noise)", "dac": "DAC + headphone amp off on Bluetooth",
        "cpu2": "CPU at half speed", "cpu4": "CPU at a quarter speed",
        "dcdc": "power chip's regulators automatic", "bitpool": "Bluetooth at 60% bitrate"}
DROP = set("LPB")
CELL_MAH = 1300


def runs(path):
    """the file's runs: each a dict(header lines, notes, rows)"""
    out = []
    for line in open(path, encoding="ascii", errors="replace"):
        line = line.strip()
        if not line:
            continue
        if line.startswith("# power test"):
            out.append(dict(header=[line], notes=[], rows=[], cols=False))
            continue
        if not out:
            out.append(dict(header=[], notes=[], rows=[], cols=False))
        r = out[-1]
        if line.startswith("#"):                  # the setup above the column line, notes below
            if line.startswith("# ts,"):
                r["cols"] = True
            else:
                (r["notes"] if r["cols"] else r["header"]).append(line)
            continue
        f = line.split(",")
        if len(f) < 10:
            continue
        r["rows"].append(dict(ts=int(f[0]), step=f[1], pair=int(f[2]), on=int(f[3]), n=int(f[4]),
                              mean_uv=int(f[5]), sd_uv=int(f[6]), lo=int(f[7]), hi=int(f[8]),
                              busy=int(f[9]), flags=f[10] if len(f) > 10 else ""))
    return out


def decode_header(lines):
    for line in lines:
        if line.startswith("# pmu"):
            regs = {}
            for kv in line[5:].split():
                k, v = kv.split("=")
                regs[int(k, 16)] = int(v, 16)
            out = []
            if 0x80 in regs:
                on = [f"dcdc{i + 1}" for i in range(5) if regs[0x80] >> i & 1]
                out.append("DCDCs on: " + ", ".join(on) + ("; continuous conduction forced"
                                                           if regs[0x80] & 0x40 else ""))
            if 0x81 in regs:
                forced = [f"dcdc{i + 1}" for i in range(4) if regs[0x81] >> (i + 2) & 1]
                out.append("forced PWM: " + (", ".join(forced) if forced else "none (automatic)"))
            if 0x64 in regs:
                out.append(f"charges to {CV.get(regs[0x64] & 7, f'? ({regs[0x64] & 7})')}")
            if 0x62 in regs:
                i = regs[0x62] & 0x1f
                out.append(f"charge current {ICC_MA[i] if i < len(ICC_MA) else '?'} mA")
            if 0x63 in regs:
                out.append(f"charge ends at {(regs[0x63] & 0xf) * 25} mA"
                           + ("" if regs[0x63] & 0x10 else " (termination off)"))
            print("  power chip: " + "; ".join(out))
        elif line.startswith("# rails"):
            vals = line.split(")", 1)[1].split()
            on = [f"{n} {int(v) / 1000:.2f}V" for n, v in zip(RAILS, vals) if int(v) > 0]
            off = [n for n, v in zip(RAILS, vals) if int(v) <= 0]
            print("  rails on: " + ", ".join(on) + (f"; off: {', '.join(off)}" if off else ""))
        elif line.startswith("# cpu") or line.startswith("# power test"):
            print("  " + line[2:])


def pairs_of(rows, step, drop=DROP):
    """(diff in mV, on-busy, off-busy) per clean pair; how many were dropped"""
    by = {}
    for r in rows:
        if r["step"] == step:
            by.setdefault(r["pair"], {})[r["on"]] = r
    out, dropped = [], 0
    for p, h in sorted(by.items()):
        if 0 not in h or 1 not in h:
            continue
        if any(set(h[k]["flags"]) & drop or h[k]["n"] < 20 for k in (0, 1)):
            dropped += 1
            continue
        out.append(((h[1]["mean_uv"] - h[0]["mean_uv"]) / 1000.0, h[1]["busy"], h[0]["busy"]))
    return out, dropped


def stats(xs):
    if not xs:
        return None, None
    m = sum(xs) / len(xs)
    if len(xs) < 2:
        return m, None
    sd = math.sqrt(sum((x - m) ** 2 for x in xs) / (len(xs) - 1))
    return m, sd / math.sqrt(len(xs))


def report(run, ma, drop=DROP):
    decode_header(run["header"])
    for n in run["notes"]:
        print("  " + n[2:])
    steps = []
    for r in run["rows"]:
        if r["step"] not in steps:
            steps.append(r["step"])
    if not steps:
        print("  no measurements")
        return
    noise = None
    if "nothing" in steps:
        d, _ = pairs_of(run["rows"], "nothing", drop)
        if d:
            noise = max(abs(x[0]) for x in d)
    print(f"\n  {'change':40s} {'pairs':>5s} {'mV':>7s} {'+-':>5s}  {'mA (0.15-0.30 ohm)':>18s}"
          f"  {'hours':>12s}  cpu on/off")
    for s in steps:
        d, dropped = pairs_of(run["rows"], s, drop)
        m, se = stats([x[0] for x in d])
        name = WHAT.get(s, s)
        if m is None:
            print(f"  {name:40s} {0:5d}  (all {dropped} pairs dropped: screen, pause or Bluetooth)")
            continue
        lo_ma, hi_ma = m / 0.30, m / 0.15
        sem = f"{se:5.2f}" if se is not None else "    -"
        busy_on = [x[1] for x in d if x[1] >= 0]
        busy_off = [x[2] for x in d if x[2] >= 0]
        cpu = (f"{sum(busy_on) / len(busy_on) / 10:4.1f}% / {sum(busy_off) / len(busy_off) / 10:4.1f}%"
               if busy_on and busy_off else "-")
        real = se is not None and abs(m) > 2 * se and (noise is None or abs(m) > noise)
        if s == "nothing" or not real:
            mas, hrs = "       -", "nothing seen" if s != "nothing" else ""
        else:
            mas = f"{lo_ma:5.1f} to {hi_ma:5.1f}"
            h0 = CELL_MAH / ma
            hrs = (f"+{CELL_MAH / max(ma - lo_ma, 1) - h0:3.1f} to +{CELL_MAH / max(ma - hi_ma, 1) - h0:3.1f}"
                   if m > 0 else "costs more")
        print(f"  {name:40s} {len(d):5d} {m:7.2f} {sem}  {mas:>18s}  {hrs:>12s}  {cpu}"
              + (f"  ({dropped} dropped)" if dropped else ""))
    if noise is not None:
        print(f"\n  noise: the do-nothing step moved up to {noise:.2f} mV; smaller effects aren't real")
    print(f"  hours: from {CELL_MAH / ma:.1f} h at {ma:.0f} mA (pocket use on the earbuds)")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--card", default="E:\\")
    ap.add_argument("--file", default=None, help="a copied power_test.csv instead of the card")
    ap.add_argument("--all", action="store_true", help="every run in the file, not just the last")
    ap.add_argument("--ma", type=float, default=117.0, help="the player's draw in pocket use, mA")
    ap.add_argument("--strict", action="store_true", help="also drop halves with card use or a new song")
    a = ap.parse_args()
    path = Path(a.file) if a.file else Path(a.card) / ".coda" / "power_test.csv"
    if not path.exists():
        raise SystemExit(f"{path}: no power test yet (Settings > Sleep > Power test)")
    rs = runs(path)
    if not rs:
        raise SystemExit("no runs in the file")
    for i, r in enumerate(rs if a.all else rs[-1:]):
        print(f"run {i + 1 if a.all else len(rs)} of {len(rs)}")
        report(r, a.ma, DROP | set("DT") if a.strict else DROP)
        print()


if __name__ == "__main__":
    main()
