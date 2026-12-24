# Coda on the HiFi Walker H2

Coda in C. It runs on the H2 inside Rockbox, and on the PC for tests and screenshots.

| folder | what's in it |
|---|---|
| `core/` | the brain, plain C11 with no hardware in it. `omp_radio` picks the next song from radios ranked on the PC, `omp_pack` reads the library from the card, `omp_playlog` writes down what I play. `omp_engine3` and `omp_brain` are the earlier engines |
| `ui/` | the app: drawing, the Wheel, search, the themes (`th_poster` is Sakurai, `th_dio*` is Diorama), the games |
| `plat/` | the only part that touches hardware. `plat.h` is what the app asks for, and `plat/host` answers on the PC |
| `rockbox/coda/` | the same for Rockbox |
| `rockbox/os/` | Coda OS: Rockbox with Coda as the app it starts into |
| `rockbox/bt/` | Bluetooth: Skye Green's port plus my patches ([`docs/h2/BLUETOOTH.md`](../docs/h2/BLUETOOTH.md)) |
| `host/` | tests, and the program that saves every screen as a PNG |
| `tools/` | parity tests against the Python, and the generators for fonts and art |
| `esp/` | a start on an ESP32 player, from before I had the H2. It never ran on hardware |

## Tests and screenshots, on the PC

```powershell
.venv\Scripts\python -m pip install ziglang                 # the C compiler, once
powershell -File firmware\host\build.ps1                    # the tests
powershell -File firmware\host\build_coda.ps1               # the screens
firmware\host\build\test_pyrand.exe                         # needs no data
.venv\Scripts\python firmware\tools\test_radio_parity.py <card folder>\.coda\pack
firmware\host\build\coda_shots.exe <card folder>\.coda data\device_pack docs\h2\c
```

`test_radio_parity.py` gives the C radio and `scripts/player_server/radio.py` the same random
sittings and compares every pick. A change to one belongs in the other. The card folder is made by
`scripts/export_h2.py`.

## Coda OS, in WSL

```bash
bash firmware/rockbox/wsl_setup.sh                          # once: packages
bash firmware/rockbox/fetch_and_toolchain.sh                # once: Rockbox and its compiler
bash firmware/rockbox/os/build_os.sh sim                    # Rockbox's simulator
bash firmware/rockbox/os/build_os.sh target                 # out/coda-os.zip, for the H2

bash firmware/rockbox/bt/setup_bt_tree.sh                   # with Bluetooth
SRC=~/rockbox-bt OUTNAME=coda-os-bt bash firmware/rockbox/os/build_os.sh target
```

`scripts/install_coda_os.py --card E:\` puts it on the card, and `--revert` puts the old system back.
The bootloader is never touched.
