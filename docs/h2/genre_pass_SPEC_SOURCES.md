# Labelling spec: tidy the list of games, anime, films and shows

Each input line is one source that songs in a music library came from, as an earlier labeller
wrote it (spellings vary: "Pokemon Legends ZA", "Pokémon Legends: Z-A"). TAB-separated:

    key  songs  kind  examples

- `key`      the name as written (copy it back exactly)
- `songs`    how many songs carry it
- `kind`     game / anime / film / tv
- `examples` a few song titles, " | " between them

Output file: EXACTLY one line per input line, SAME ORDER, TAB-separated, 5 columns:

    key  name  series  platform  keep

- `name`: the official English title, spelled the standard way, specific to the entry
  (`Pokémon Legends: Z-A`, `Super Smash Bros. Ultimate`, `Xenoblade Chronicles 3`,
  `The Legend of Zelda: Ocarina of Time`, `Sonic the Hedgehog 2`, `Jujutsu Kaisen`). Pair titles
  with "&" (`Pokémon Black & White`, `Pokémon Sword & Shield`). Variants of one thing MUST get
  the identical name. Remakes keep their own name when the music is its own
  (`Pokémon Brilliant Diamond & Shining Pearl`). If the key is only a series ("Kirby",
  "Final Fantasy"), the name is the series.
- `series`: the shelf heading it belongs under, for anything that is part of a series with more
  than one entry: `Pokémon`, `The Legend of Zelda`, `Mario`, `Mario Kart`, `Mario & Luigi`,
  `Paper Mario`, `Sonic`, `Kirby`, `Donkey Kong`, `Metroid`, `Fire Emblem`, `Xenoblade`,
  `Final Fantasy`, `Kingdom Hearts`, `Persona`, `Undertale/Deltarune`, `Hollow Knight`,
  `Death Stranding`, `Mother`, `Castlevania`, `Mega Man`, `Street Fighter`, `Super Smash Bros.`,
  `Animal Crossing`, `Splatoon`, `Monster Hunter`, `Dragon Quest`, `Chrono`, `Banjo-Kazooie`,
  `Need for Madness`, `Touhou`, `Ace Attorney`, `Halo`, `Genshin Impact`/`Honkai` (HoYoverse games
  -> `HoYoverse`), `Jujutsu Kaisen`... Use these exact spellings when they fit; make up a short
  one in the same style otherwise. Pokémon Mystery Dungeon and Pokémon spin-offs -> `Pokémon`.
  Super Mario games, Mario Party, Super Mario RPG, Bowser's Fury -> `Mario`. Empty for a
  one-off with no series.
- `platform` (games only, else empty): the system its soundtrack was made for — the first
  release's hardware: `NES`, `Game Boy`, `Game Boy Color`, `SNES`, `Genesis`, `Master System`,
  `Sega CD`, `Saturn`, `Dreamcast`, `Arcade`, `PC-98`, `X68000`, `PC Engine`, `MSX`, `C64`,
  `Game Boy Advance`, `N64`, `GameCube`, `Wii`, `Wii U`, `DS`, `3DS`, `Switch`, `PS1`, `PS2`,
  `PS3`, `PS4`, `PS5`, `PSP`, `Vita`, `Xbox`, `Xbox 360`, `PC`, `Mobile`, `Browser`.
  For a fan game / ROM hack, the system it imitates (`B3313` -> `N64`).
- `keep`: `yes`, or `no` when it is not really a game/anime/film/show (a person, a channel,
  a playlist name, a word like "Title Theme", "Act 3", "Battle", "Remix", a fan remix album).

No header, no commentary, no quotes.
