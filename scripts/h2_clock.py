"""Leave the PC's time on the H2's card, so the player can set its clock from it.

The H2's clock runs on its own and drifts (13 minutes fast by 2026-10-25). The player reads
/.coda/clock.txt once at power-on (firmware/rockbox/coda/rb/plat_rockbox.c clock_from_pc),
sets its clock from it plus ~40 s for the card's trip, and deletes the note.

  .venv\\Scripts\\python scripts\\h2_clock.py E:\\           write it once
  .venv\\Scripts\\python scripts\\h2_clock.py E:\\ --watch   rewrite it every 20 s while the
                                                           card is in; exits when it's ejected

--watch is what keeps the note close to the moment the card leaves the PC. It never ejects.
"""
import argparse
import datetime as dt
import os
import time
from pathlib import Path


def write(card: Path) -> bool:
    d = card / ".coda"
    if not d.is_dir():
        return False
    tmp = d / "clock.tmp"
    try:
        tmp.write_text(dt.datetime.now().strftime("%Y-%m-%d %H:%M:%S") + "\n", encoding="ascii")
        os.replace(tmp, d / "clock.txt")
    except OSError:
        return False
    return True


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("card", nargs="?", default="E:\\")
    ap.add_argument("--watch", action="store_true")
    ap.add_argument("--every", type=float, default=20)
    a = ap.parse_args()
    card = Path(a.card)
    if not a.watch:
        print("clock.txt written" if write(card) else f"no card at {card}")
        return
    while write(card):
        time.sleep(a.every)
    print("card gone; done")


if __name__ == "__main__":
    main()
