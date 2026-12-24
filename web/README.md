# The web player

Svelte 5 and Vite. `scripts/server.py` (Flask) serves the built player and its API on
`http://127.0.0.1:5000`.

```powershell
npm install
npm run build     # web/dist, which server.py serves
npm run dev       # while working on it: Vite's server, passing /api and /audio on to server.py
```

| file | what it is |
|---|---|
| `src/App.svelte` | the frame: navigation, the current view, the now-playing bar |
| `src/lib/views/` | one file per page: Wheel, Home, Explore, Songs, Artists, Genres, OST, Liked, History, Trash |
| `src/lib/player.svelte.js` | playback, the queue and autoplay |
| `src/lib/api.js` | calls to the server |
| `src/app.css` | colours and type, day and night |

The look and what it avoids: [`docs/DESIGN_NOTES.md`](../docs/DESIGN_NOTES.md).
