# How Coda works: the script

The narration as it appears in the film (on-screen text, in Hasan's voice). Numbers are filled in
from the data at build time. The source of truth is `script()` in `coda.html`. Updated 2026-12-24
(current numbers, the new card, songs heard lately sitting out). The chapters follow how it was
made: the player, the hardware, the rewrite, the OS it boots into, then the radio, the themes and
what's next.

## 1. Why this player

> This is a HiFi Walker H2. It’s a $124 MP3 player, and it runs a music app I made called Coda.
>
> It has 53,481 of my songs on it.

> I wanted a separate music player with real buttons that fits in my pocket.
>
> Game Boy-style handhelds looked like Game Boys, and building my own meant soldering and designing a case.

> The H2 works because of Rockbox. It’s free, open-source software for music players that people have worked on for over twenty years.
>
> It replaces the software a player ships with, and all of its code is public, so you can change any part of it.
>
> The H2 is about the only player still being made that Rockbox runs on.

## 2. What’s inside

> Inside there’s a 1 GHz processor with 32 megabytes of memory, a chip that turns the music into a signal for headphones, a Bluetooth chip, a battery, and a memory card with the songs.

> When you turn it on, a tiny program called the bootloader runs first. It looks on the card for a folder called .rockbox and starts whatever is in it.
>
> So changing the whole system means copying a different folder onto the card.

## 3. Rewriting it in C

> Coda started as a website. It ran in a browser, with a Python program on my PC choosing the songs.
>
> The H2 has no browser and no Python, and a phone has about 250 times more memory.

> So Coda was rewritten in C, which turns into instructions for this exact processor with nothing in between. It’s over 20,000 lines.

> To check that the C version picks the same songs as the Python one, both get the same radios to plan, and they match every time.

> It’s built in layers. The brain picks songs. The UI draws every pixel. Under those is a thin layer that’s the only part allowed to touch the hardware.
>
> That bottom layer has two versions: one for the player, and one for my PC that saves every frame as a picture, so each screen could be checked before it went on the device.

> Decimal math is slow on this chip, so all the drawing uses whole numbers.
>
> Rockbox apps only get 2 megabytes of memory, so the library stays on the card and gets read a piece at a time.

> Anything heavy happens once, on my PC: shrinking the cover art, evening out the loudness, and packing every song’s data into files the player only has to read.

> A language model also went through every song’s title and channel and sorted the card into 42 genres and 679 soundtracks, so I can browse by game series.

## 4. Coda OS

> At first, Coda was an app inside Rockbox. You’d land in Rockbox’s menus and go to Plugins, then Applications, then Coda.

> Rockbox is built in layers too. At the bottom are the drivers for the chips, including battery charging. Then the codecs, which unpack music files into sound. Then playback, and the menus on top.

> Coda OS is my own build of Rockbox with Coda built in. The drivers, codecs and playback stay Rockbox’s, because charging a lithium battery wrong is dangerous.
>
> The menus get hidden, and Coda takes their place with 16 megabytes instead of 2.

> Now the player starts straight into Coda.
>
> The old menus are still there if you hold Menu and Back.

> Rockbox never had Bluetooth on the H2. Skye Green from the Rockbox community had started on it, and I got it the rest of the way.
>
> It works with my Galaxy Buds and in my car.

## 5. How it picks songs

> Coda opens on the Wheel. It’s the songs I’ve had on repeat lately and the playlists I keep going back to, basically Listen again from YouTube Music.
>
> I pick one, and Coda starts a radio from it with the next 25 songs already lined up.

> The first version of Coda picked songs by how they sound.
>
> An AI model listened to every song and turned each one into 512 numbers, and whatever was closest played next.

> It was fine for a few songs, then it wandered off.
>
> When I put it next to YouTube Music’s radios for the same songs, theirs stayed near where they started, and about a third of what they played were songs I already knew.
>
> Mine almost never played anything I knew.

> YouTube Music mostly goes by what people actually play together, so Coda does that now.
>
> It looks at which songs keep showing up together in YouTube Music radios, in public playlists, and in my own listening.

> My PC saves YouTube Music’s radio for the songs in my library. There are about 53,000 of them now.

> Sound still helps with songs too new to have any of that, like stuff I found this week.

> To test it, I hide a song’s YouTube Music radio and let Coda make its own.
>
> Only 3% of its first 25 songs used to show up in YouTube Music’s. Now it’s 30%.

> A radio from a desi song I just found is almost all new songs. A radio from a game soundtrack I’ve played for years is more than half songs I know.
>
> Coda copies whatever mix YouTube Music’s radio has for that song.

> If I skip a song partway through, Coda takes it as a no for the rest of that session and stays away from songs too much like it.
>
> It keeps the same radio going, though.
>
> Songs I heard in the last week or so sit out too, so I don’t get the same ones every time.

> It also kept playing the same song under different names. One rapper’s song had been uploaded again for every guest on it.
>
> Coda compares the melodies now, so only one version plays.

## 6. Themes

> Coda draws all of its own screens, so the themes can look however I want. They start as mockups with my real songs, at the player’s actual size.

> There are two right now. Sakurai is based on Masahiro Sakurai’s menus in Smash Bros. The panels are tilted, and the ones I use most are bigger.

> Diorama is my desk, drawn from photos of my room, and my cat Bubloo is on it.
>
> Everything on the desk opens something. The clock is the Wheel, the posters are Explore, the PC is the Library, and the address book has my artists.
>
> It switches to night at sunset.

> Diorama had a bug where turning the wheel cut out the music. Redrawing the whole desk on every click took so long that the music couldn’t keep up.
>
> Now only the parts that change get redrawn.

## 7. What’s next

> Plays sync back to my PC when I plug it in, so it keeps learning.
>
> My YouTube Music history syncs over every night, so the Wheel and the radios keep up with what I’m listening to.
>
> And since only the bottom layer of Coda touches hardware, the same app could move to a player I build myself.
