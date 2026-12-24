# How Coda works (film #4)

A 7:27 explainer, narrated as on-screen text in Hasan's words (`SCRIPT.md`). In the order it was
made: why the H2, what's inside it, the rewrite in C, Coda OS (with Bluetooth), then what it does
once it's on (how it picks songs, the radio engine since 2026-10), the themes, and what's next.
Updated 2026-12-24 (current numbers and screens, a song of its own for the themes).

- `coda_film.mp4`: 1080p30 with the soundtrack. A copy for GitHub is at `docs/media/how-coda-works.mp4`,
  played by `docs/index.html` (https://hasan-mehdi.github.io/offline-music-player/). The chapter times there are typed in.
- `coda_film.html`: standalone (~17 MB, everything inlined). Double-click it, then press Play.
  Space pauses, `[` and `]` step between chapters, and `m` mutes.

The timeline is built from the words: each sentence gets 0.75 s + 0.255 s per word, and every
visual cue hangs off a sentence's start (`S(id,i)`) or the moment a given word is read
(`Wd(id,i,k)`). Edit a line in `script()` in `coda.html` and everything after it retimes.

## What's real

| on screen | source |
|---|---|
| 53,481 songs on the card | the 2026-11-23 card sync (256 GB card) |
| the Wheel, the themes, Diorama's pages | `docs/h2/film`: the device code rendered on the PC (`firmware/host` coda_shots with `docs/h2/film/shots_film.patch`, 2026-12-24, on `data/h2_pack_2026-10-22`) |
| the 25 songs lined up | the seed's real radio from the web player's engine (`server.radio_station`), the one the H2 runs |
| the 512-number fingerprints, the near and far song | centered MuQ vectors from `data/muq_embeddings.npz`, sorted by the hero song's values |
| "by sound" vs YouTube Music's radio, songs I know | a closest-sound chain from the seed beside its saved radio (`data/radio_cache`); known = in `data/listens.csv` |
| .60 → .35 vs .56 → .52, 34% vs 5% | `docs/RADIO_ENGINE.md` (1,572 signed-in radios, `scripts/eval_ytm.py`), quoted not re-run |
| 3% → 30% | measured 2026-12-24 with `scripts/eval_ytm.py`'s functions on 100 radios fetched since October, hidden from the model: how many of the first 25 songs are in YouTube Music's radio, old walk and today's radio (the version on my PC, a little ahead of the repo) |
| seen together: 33 radios, 3 playlists, 12 sittings | the seed and its partner in the radio cache, `data/playlist_cache` and listening sessions (`collab`) |
| about 53,000 radios | the files in `data/radio_cache` |
| the too-new song | the latest first listen in no radio and no playlist, with its closest songs by sound |
| 8% and 79% | the known share of Glow's and a Mario World radio, over each saved radio |
| the skip | **illustrated**: the struck-out songs are the two coming up that sound most like the skipped one |
| one song under 10 names | the Vxlious group in `data/same_recordings.csv` (melody match from the hum index) |
| 42 genres, 679 soundtracks, the series | `data/song_labels.tsv` through `song_labels.genres`; the soundtrack count is the card's (`h2_crates`) |
| lines of C, per file | counted by `build_data.py` (`firmware/ui`, `core`, `plat`, `rockbox/coda`) |
| 400 / 400 same picks | `firmware/tools/test_radio_parity.py` (C radio vs `radio.py`), **run by build_data.py** on the card's pack, else `data/h2_pack_2026-10-22` |
| older device screens, theme mockups | `docs/h2/c`, `docs/h2/{menu,inner,pixel,room}` |
| boot animation | the frames of `docs/h2/boot/boot.gif` (the approved one; the `boot_*.png` beside it are the old turntable) |
| the web player | `node viz/coda/capture.js web` with `scripts/server.py` running |
| Bluetooth | `docs/h2/BLUETOOTH.md`; works with Galaxy Buds and the car since 2026-10-15 |
| music | seven songs the H2 has played (`plays.source='h2'`), one per stretch of the film, each about a minute and a half at most (`CLIPS` in `build_data.py`, placed by `buildCues` in `coda.html`); Polytope comes in on the boot's hit |

The exploded board in "What's inside" is a diagram: the parts are real, but the layout isn't.

## Rebuild (repo root)

```
node viz\coda\capture.js web                  # assets/web.png (needs scripts\server.py up)
.venv\Scripts\python viz\coda\build_data.py   # coda_data.json + assets/ (~4 min)
                                              # (build_data.py clips: redo only the music)
.venv\Scripts\python viz\coda\bundle.py       # coda_film.html
node viz\coda\capture.js render 30            # frames/ + audio_cues.json (~5 min, in 4 browsers)
.venv\Scripts\python viz\coda\mux.py          # coda_film.mp4
```

`node viz\coda\capture.js preview 26 44 258` writes stills to `preview/`, and `smoke` prints
every page's timing. Delete `frames/` after muxing (it's several GB).

Gotchas: the device shots are raw PNGs (0.9 MB a frame), so build_data recompresses them. The
library changes under the film (60,021 songs on 2026-12-24), so its counts are read at build time. The card's are
typed in (`build_data.py`, `device` and `build_genres`), from its last sync. build_data imports
`scripts/server.py` for the radio (inside `server.app.app_context()`); every `song()` call has to
happen before `radio.jpg` is written, or that cover comes out blank. Pages that share a scene
(`sc`) must stay next to each other in `script()`: a scene draws from its first page's start to
its last page's end.
