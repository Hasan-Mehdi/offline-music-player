# Coda

An offline music player that picks the next song for me. It runs in a browser on my PC, and as its
own firmware on a $124 HiFi Walker H2.

[![The HiFi Walker H2 running Coda](docs/media/teaser.gif)](docs/media/how-coda-works.mp4)

**[▶ Watch the film: How Coda works (7:26, with sound)](docs/media/how-coda-works.mp4)**
(from October 2026, so its song counts are lower than the ones below)

| | |
|---|---|
| **Library** | about 60,000 songs, picked to match my taste |
| **Picking** | a radio from the song I start on, built mostly from what people play together |
| **Taste** | my YouTube Music history (about 12,000 listens), and what I play on the H2 |
| **Device** | HiFi Walker H2 running Coda OS (Rockbox with Coda built in), 53,481 songs on a 256 GB card |
| **Code** | Python (library, engine), Svelte (web player), C (device, ~20k lines) |

## How it picks the next song

![Picking by sound next to YouTube Music's radio for the same song](docs/media/pick.gif)

- **The first version went by sound.** MuQ-MuLan turned every song into 512 numbers, and the closest one played next. After a few songs it had wandered off, and it almost never played anything I knew.
- **Now it goes by what people play together:** songs that share YouTube Music radios, public playlists and my own listening sessions. Sound still helps with songs too new to have any of that.
- **Listen again.** The Wheel holds what I've had on repeat lately. Picking a song starts a radio from it, with the next 25 songs lined up.
- **Familiar or new** follows the song: mostly new music from something I just found, mostly songs I know from a soundtrack I've played for years.
- **A skip** counts as a no for the rest of the session, and songs too much like it stay away.
- **Test:** hide a song's YouTube Music radio, let Coda make its own, and compare the first 25 songs. The old engine matched **1%** of them, the radio **17%**. Details: [`docs/RADIO_ENGINE.md`](docs/RADIO_ENGINE.md).

## The player: HiFi Walker H2

![Build my own, a Game Boy-style handheld, or the H2](docs/media/player.gif)

- **Why this one:** pocket-sized, real buttons and a scroll wheel, and it runs [Rockbox](https://www.rockbox.org), open-source player firmware. It's about the only player still being made that Rockbox supports.
- **Inside:** Ingenic X1000 (1 GHz, 32 MB of memory), ES9018K2M audio chip, CYW4343W Bluetooth chip, 1300 mAh battery, microSD.
- **Installing a system is copying a folder.** The bootloader starts whatever is in `/.rockbox` on the card. [`scripts/install_coda_os.py`](scripts/install_coda_os.py) swaps it, and `--revert` puts the old one back.

## Rewritten in C

The web version needs a browser and Python. The H2 has neither, so Coda was rewritten in C, in three layers:

| layer | what it does |
|---|---|
| [`firmware/core`](firmware/core) | the brain: picks songs |
| [`firmware/ui`](firmware/ui) | the UI: draws every pixel |
| [`firmware/plat`](firmware/plat) | the only part that touches hardware. One version runs on Rockbox, the other saves every screen as a PNG on the PC ([`docs/h2/c`](docs/h2/c)) |

- **Same picks as the PC:** the C radio and the Python one agree on all 400 test cases ([`firmware/tools/test_radio_parity.py`](firmware/tools/test_radio_parity.py)).
- **Fitting the hardware:** drawing uses whole numbers, since decimal math is slow on the X1000. The library stays on the card and is read a piece at a time.

## Coda OS

![Rockbox's layers, with Coda taking the place of the menus](docs/media/coda-os.gif)

- My own Rockbox build with Coda compiled in. It boots straight into Coda, with 8 MB of memory instead of the 2 MB a Rockbox app gets.
- Rockbox's drivers, codecs, playback and battery charging stay as they are. Its menus are hidden behind **Menu + Back**, and a second build removes them altogether (1,270 KB → 664 KB).
- Build: [`firmware/rockbox/os/`](firmware/rockbox/os). Plan and status: [`docs/H2_APP_PLAN.md`](docs/H2_APP_PLAN.md).

## Themes

Real screens, rendered by the device's code:

<img src="docs/media/sakurai-home.png" width="400" alt="Sakurai's home: tilted panels, the ones used most are bigger"> <img src="docs/media/sakurai-now.png" width="400" alt="Sakurai's Now playing">
<img src="docs/media/diorama-day.png" width="400" alt="Diorama by day: my desk, with Bubloo on the monitor"> <img src="docs/media/diorama-night.png" width="400" alt="Diorama at night: Bubloo asleep on the PC case">

- **Sakurai** is after Masahiro Sakurai's Smash Bros. menus: tilted panels, and the ones I use most are bigger.
- **Diorama** is my desk, drawn from photos of my room, with my cat Bubloo living on it. The clock opens the Wheel, the posters open Explore, the PC opens the Library. It gets dark in the evening.
- **Two games** play along with the music: one runs on the song's beat, and in the other Bubloo fishes up songs I've never played.

## Bluetooth

![The H2's processor and Bluetooth chip talking, working with my Galaxy Buds and my car](docs/media/bluetooth.gif)

- **It works, with my Galaxy Buds and in my car.** Volume is shared with the earbuds, their battery shows on screen, music pauses when they come out, and the car's display shows the song.
- Rockbox has no Bluetooth for the H2. This starts from Skye Green's unmerged port, with fixes and features on top ([`firmware/rockbox/bt/patches`](firmware/rockbox/bt/patches)). What was wrong and how it was fixed: [`docs/h2/BLUETOOTH.md`](docs/h2/BLUETOOTH.md).

## What's next

Only the bottom layer of Coda touches hardware, so the same app could move to a player I build myself.

## Repo map

| folder | what's in it |
|---|---|
| [`scripts/`](scripts) | the library, the engine (`server.py`, `player_server/`), the card, evaluation |
| [`web/`](web) | the Svelte web player |
| [`firmware/`](firmware) | Coda in C, the Rockbox port, Coda OS, Bluetooth patches |
| [`docs/`](docs) | experiments, plans, device notes |
| [`viz/`](viz) | films and figures ([`viz/coda`](viz/coda) is the film above) |
| [`tests/`](tests) | pytest |

## Run the web player

```powershell
python -m venv .venv
.venv\Scripts\python -m pip install -r requirements.txt -r requirements-ml.txt   # GPU install order: see requirements-ml.txt
cd web; npm install; npm run build; cd ..
.venv\Scripts\python scripts\server.py      # http://127.0.0.1:5000
.venv\Scripts\python -m pytest -q
```

The library lives outside the repo (`D:\OfflineMusic`). `auth/`, `data/`, `music/` and `external/`
are gitignored: they hold credentials, personal data and clones.

<details>
<summary><b>Scripts</b></summary>

**Listening history and loudness**
- `parse_takeout_history.py`: Takeout watch-history → frequency/recency-weighted seeds
- `merge_takeout.py`: folds a new Takeout export into the cumulative history (Google only exports ~7 months, so always merge)
- `ytm_sync.py`: keeps up with my YouTube Music account, read-only (Listen again, history, radios)
- `scan_loudness.py`: EBU R128 scan → `R128_TRACK_GAIN` tags (the player normalizes to −14 LUFS, attenuate-only)

**Curation / labeling**
- `llm_prep.py` / `llm_merge.py`: LLM VGM/series classification of titles → `data/llm_series.csv`
- `label_artists.py` / `merge_artist_genre.py`: artist genre labels (feed genre caps)

**Algorithm / analysis**
- `muq_run.py`: incremental MuQ-MuLan embedding (GPU) → `data/muq_embeddings.npz`
- `build_salience_index.py` / `deep_salience.py` / `hum_search.py`: hum-to-search v2 (polyphonic melody salience + GPU local alignment, `POST /api/hum`); re-run the build after adding songs, it only indexes new tracks
- `build_melody_index.py` / `melody_match.py` / `eval_hum.py`: hum-to-search v1 (CREPE + DTW), the fallback when there's no salience index or no GPU
- `player_server/radio.py`: the radio; `eval_ytm.py` measures it against YouTube Music's
- `eval_methods.py`: collaborative method benchmark (recall@K, MRR, nDCG)
- `eval_autoplay.py`: autoplay measurement (`sim`, `replay`, `taste` holdout)
- `autoplay.py`: hybrid autoplay from the command line (`--text "mood"` or `--seed-contains "track"`)
- `genre_map.py` / `vgm_space.py`: genre map and VGM sub-space → `viz/`
- `tune_autoplay.py`, `visualize.py`, `make_playlists.py`, `analyze_playlists.py`

**Device**
- `export_h2.py`: picks the songs for the card, copies them with small covers and loudness tags, writes the device pack
- `radio_pack.py`: ranks every card song's radio on the PC, for the H2 to play from
- `h2_autosync.py`: gets new songs ready and syncs the card when it's in the reader
- `install_coda_os.py`: installs or reverts Coda OS on the card
- `h2_sync.py`: pulls the H2's play log back into the PC's `plays` table

**Suite**
- `run_all.py`: every embed + eval + map + playlist + tune + figure + test → `docs/REPORT.md`

</details>
