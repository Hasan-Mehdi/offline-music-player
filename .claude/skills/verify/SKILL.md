---
name: verify
description: Checks a change to Coda by really running the app and looking at it. Starts the web player on a throwaway copy with three fixture songs, opens the changed screen in a browser, and checks that it works, that a bad input fails, and that it fits the record-shop-poster theme.
---

# Verify a change in the running web player

Run `.claude\check.ps1` first; this is for what the tests cannot see. Everything runs from `$env:TEMP\coda-verify`, a copy of `scripts\` with no `data\` (a junction to drive E:) and no `auth\`, so the real library, the card and the YouTube Music account are out of reach. Device screens (firmware/ui) are not covered here. Variables do not carry over between PowerShell calls, so run each block in one call.

1. Build the copy, the web player and the safe data (the three songs from `tests/test_server_api.py`, with 30-second tones as audio), then start the server hidden on port 5077, with no GPU and the network pointed at a closed port:
```powershell
$repo = 'C:\Users\hasan\code\apps\offline-music-player'; $S = "$env:TEMP\coda-verify"; $py = "$repo\.venv\Scripts\python.exe"
Remove-Item $S -Recurse -Force -ErrorAction SilentlyContinue
robocopy "$repo\scripts" "$S\scripts" /E /XJ /XD __pycache__ /NFL /NDL /NJH /NJS /NP | Out-Null
Set-Location "$repo\web"; node node_modules\vite\bin\vite.js build --outDir "$S\web\dist" --emptyOutDir --configLoader native --logLevel warn
Set-Location $S; & $py -c "import sys, pathlib; sys.path.insert(0, r'$repo\tests'); from test_server_api import _build_db; m = pathlib.Path('data/music'); m.mkdir(parents=True); _build_db('data/library.db', m.resolve())"
Get-ChildItem "$S\data\music\*.opus" | ForEach-Object { ffmpeg -loglevel error -y -f lavfi -i "sine=frequency=330:duration=30" -c:a libopus $_.FullName }
$env:CUDA_VISIBLE_DEVICES = '-1'; $env:HTTP_PROXY = $env:HTTPS_PROXY = 'http://127.0.0.1:9'
$p = Start-Process $py '-c "import sys; sys.path.insert(0, \"scripts\"); import server; server.app.run(port=5077)"' -WorkingDirectory $S -WindowStyle Hidden -PassThru -RedirectStandardOutput "$S\server.log" -RedirectStandardError "$S\server.err"
$p.Id | Set-Content "$S\server.pid"; Set-Location $repo; Start-Sleep 4; (Invoke-WebRequest http://127.0.0.1:5077/api/stats -UseBasicParsing).Content
```
   If the change needs plays, likes or more songs, add them through the API (for example `POST /api/play`) or with sqlite3 on `$S\data\library.db`. Server errors land in `$S\server.err`.
2. Open the changed screen at `http://127.0.0.1:5077/#/<view>` (wheel, home, explore, library, artists, genres, liked, history, trash, ost).
   - With the chrome-devtools MCP tools: `new_page` with `isolatedContext: "coda-verify"` and `background: true`, then `take_snapshot`, `click`/`fill` to use the change, `take_screenshot` with a `filePath` in `$env:TEMP\coda-verify`, `list_console_messages`, and `emulate` with `colorScheme: "dark"` for the night look. Press Mute before anything plays (the window uses the owner's speakers), and `close_page` at the end.
   - Without them, take a screenshot with headless Chrome and Read the PNG. It shows the screen as it loads (clicking needs the MCP tools); add `--force-dark-mode` for the night look:
```powershell
$S = "$env:TEMP\coda-verify"; Start-Process 'C:\Program Files\Google\Chrome\Application\chrome.exe' -Wait -ArgumentList "--headless=new --disable-gpu --force-prefers-reduced-motion --user-data-dir=$S\chrome --window-size=1280,900 --virtual-time-budget=4000 --screenshot=$S\shot.png http://127.0.0.1:5077/#/library"
```
3. Check four things:
   - The changed part does what it should on screen, and the API call behind it answers as expected (`Invoke-WebRequest http://127.0.0.1:5077/api/...`).
   - One thing that should fail does fail: a bad id, an unknown name or an empty search gets a clear refusal (for example `/audio/nope` gives 404) and the screen shows a calm message, not a blank or a crash.
   - The new piece looks like the rest of the record-shop poster: it reuses Card, TrackList and Nav and the `app.css` tokens (`--paper`, `--ink`, `--blue`, `--red` only for live markers, Archivo Black through `--poster`), hairline rules and inversion instead of glow, and it still reads in the dark theme, which also comes on by itself from 19:00 to 07:00.
   - Nothing looks generically AI-made: no gradients, glow, shadows, glass blur, neon on black, letterspaced uppercase microcopy, new fonts, sidebars or card-grid shells (the full list is in `docs/DESIGN_NOTES.md`).
   Console 404s for `/art/<id>` are expected, because the fixture songs have no covers.
4. Clean up: `$S = "$env:TEMP\coda-verify"; Stop-Process -Id (Get-Content "$S\server.pid"); Remove-Item $S -Recurse -Force`

Never, while checking: run `scripts\server.py` from the repo or point anything at `data\`, read or write drive E: or the player, use `auth\`, the YouTube Music account or any network service, start GPU work (hum search, MuQ embeddings), use port 5000, touch the "Coda tide" scheduled task, or stop Python processes you did not start.
