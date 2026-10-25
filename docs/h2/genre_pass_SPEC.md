# Labelling spec: where each song is from, and what it sounds like

You are labelling songs from one person's music library (mostly video-game music, plus anime
music, lofi, hip hop, city pop, future funk and more). The songs were downloaded from YouTube,
so titles are messy and the "artist" is often just the uploader's channel (e.g.
"GamesMusicArchiv", "Classic Game Music", "SEGA SOUND TEAM", "GAME FREAK", a remix channel).

Input file: one song per line, TAB-separated: `id  artist  title  album` (album usually empty).

Output file: EXACTLY one line per input line, SAME ORDER, TAB-separated, 6 columns:

    id  kind  source  version  style  mood

No header, no blank lines, no commentary, no quotes. Copy `id` exactly as given.

## kind (one word)
- `game`  - from a video game: official OST, or a remix/cover of a game song. Fan games,
            ROM hacks and mods count too (B3313, Need for Madness, Friday Night Funkin' mods, Pizza Tower...).
- `anime` - from an anime (opening, ending, insert song, score) or a remix/cover of one.
- `film`  - from a film (score or soundtrack song), incl. animated films (Spider-Verse).
- `tv`    - from a non-anime TV show or cartoon.
- `none`  - a standalone song, not from any game/anime/film/show. Songs merely ABOUT a game or
            anime (e.g. an anime rap "Gojo Rap", a fan song) are `none`.

## source
The game / anime / film / show it comes from, as its official English title, specific to the
entry when you can tell (e.g. `Pokémon Black 2 & White 2`, `Super Mario 64`,
`The Legend of Zelda: Tears of the Kingdom`, `Sonic the Hedgehog 3`, `Xenoblade Chronicles 2`,
`Jujutsu Kaisen`, `Spider-Man: Across the Spider-Verse`, `Undertale`, `Deltarune`, `Persona 5`).
Use Pokémon with the accent, "&" between paired titles ("Black & White", "Sword & Shield").
For a remix or cover, give the game the ORIGINAL song is from (a remix of Green Hill Zone ->
`Sonic the Hedgehog`). Smash Bros. arrangements -> the Smash game. If you only know the series,
give the series (`Kirby`). Empty when kind is `none`, or when you genuinely can't tell.
Never put the artist, channel or composer here.

## version (one word)
- `original` - the soundtrack's own recording (OST rip, official soundtrack, the anime's actual OP).
- `remix`    - a remix, remake, "8-bit/16-bit version", producer flip, fan re-creation, lofi remix.
- `cover`    - performed by someone else: band/metal/guitar/piano/orchestra/a cappella/vocal cover.
- `edit`     - slowed, reverb, sped up, nightcore, extended, looped, bass boosted version.
- `mashup`   - two or more songs mashed together, or a medley.
- `song`     - a standalone song (always use this when kind is `none`).

## style (one word: what it SOUNDS like)
orchestral, piano, ambient, chiptune, rock, metal, jazz, funk, electronic, synthwave, lofi,
hiphop, animerap, phonk, montagem, futurefunk, citypop, vaporwave, pop, jpop, kpop, desi, rnb,
classical, folk, latin, vocaloid, other

- `chiptune` = made on (or imitating) a sound chip: NES, Game Boy, SNES, Genesis/Mega Drive,
  arcade, PC-98, X68000, PC Engine, C64... Original soundtracks of games for those systems are chiptune.
- `animerap` = rap about anime/games or by that scene (OmarCameUp, DizzyEight, Shofu, Vxlious,
  Errol Allen, Rustage, None Like Joshua, Daddyphatsnaps, GameboyJones...).
- `desi` = Indian / Pakistani / Punjabi music of any kind (pop, film, hip hop, indie).
- `montagem` = Brazilian funk / montagem / automotivo. `phonk` = phonk / drift phonk.
- `futurefunk` = future funk (Night Tempo, Yung Bae, Macross 82-99...). `citypop` = Japanese city pop.
- `electronic` = EDM, house, drum & bass, dubstep, trance, glitch, breakcore, hyperpop beats.
- `jpop` = Japanese pop/rock vocal songs incl. anime openings, unless clearly rock/metal.
- For game/anime/film scores pick the closest sound: an orchestral boss theme is `orchestral`,
  a Persona 5 song is `jazz` or `funk`, a Pokémon DS route theme is `other` unless it fits one.
- `other` only when nothing fits.

## mood (one word)
calm, upbeat, intense, sad, epic
- calm = relaxing, peaceful, chill, ambient, towns, menus, lofi.
- upbeat = cheerful, bouncy, danceable, routes, fun.
- intense = battle, boss, action, aggressive, hard rap, metal.
- sad = melancholic, emotional, bittersweet.
- epic = grand, heroic, cinematic, finale.

## Examples (input -> output)
    bxf6NZ296es  New Super Mario Bros 2 (NSMB2) Credits Theme
      -> bxf6NZ296es  game  New Super Mario Bros. 2  original  other  upbeat
    _SNmpx_wFFQ  Graeme Revell  Out Of Time Theme (Guitar Mix)
      -> _SNmpx_wFFQ  film  Out of Time  original  rock  calm
    abcdefghijk  Sonic's Mixtapes  Hydrocity Zone Act 2 - Lofi Remix
      -> abcdefghijk  game  Sonic the Hedgehog 3  remix  lofi  calm
    abcdefghij2  Drake  Whisper My Name
      -> abcdefghij2  none    song  hiphop  calm
    abcdefghij3  Lyn  Life Will Change
      -> abcdefghij3  game  Persona 5  original  jazz  upbeat
    abcdefghij4  Shofu  GOJO
      -> abcdefghij4  none    song  animerap  intense
    abcdefghij5  .diedlonely, Jay Karin  home (Slowed)
      -> abcdefghij5  none    edit  pop  sad
    abcdefghij6  Yu-Peng Chen, HOYO-MiX  Clear Sky over Liyue
      -> abcdefghij6  game  Genshin Impact  original  orchestral  calm
    abcdefghij7  Ariis, Duduzinho  dança zip
      -> abcdefghij7  none    song  montagem  intense

(In the examples the separators are shown as spaces; write real TAB characters. When `source`
is empty, leave the column empty: two TABs in a row, AFTER the kind, e.g.
`abcdefghij2<TAB>none<TAB><TAB>song<TAB>hiphop<TAB>calm` — kind is always column 2.)
