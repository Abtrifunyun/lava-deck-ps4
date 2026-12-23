# Lava Deck

A music player for PS4 consoles running [GoldHEN](https://github.com/GoldHEN/GoldHEN), with the real
**MilkDrop** visualizer moving to your music at 1080p and about 60 frames per second.

Version 1.43, used on one PS4 Pro with firmware 13.52. Other models and firmware versions have not been tried, and
[Known limits](#known-limits) lists what else hasn't.

There are two apps from the same code. **Lava Deck** is for the PS4 and PS4 Slim. **Lava Deck Pro** (build with
`-DLAVA_PRO=ON`) runs in PS4 Pro mode and uses the Pro's whole graphics chip. They share your settings and music.

![Library](screens/library.png)

![Visuals](screens/visuals.png)

![Search](screens/search.png)

> **Flashing lights:** many of the visuals flash and move quickly. Please don't use them if you or someone
> watching is sensitive to that.

## What it does

- **MilkDrop visuals**, full screen or in a small window while you browse. 1,533 presets are built in and
  blend into each other. Mark the ones you like and play only those.
- **Library** sorted from the tags in your songs: artists, albums or folders. A folder of mixed artists can
  stay together.
- **Sorting** by name, year, artist, album, title, track order or recently added. Each list remembers its own.
- **Search** by song, artist or album. Results appear as you type, and accents and apostrophes don't matter.
- **Playlists**: press Triangle on any song to put it in one or take it out. They are plain `.m3u8` files in
  `/data/spin/playlists`.
- **Favorite songs** get their own page. Every song has a heart next to it, and so does the player.
- **Shuffle** plays every song in the list once, in random order, before any repeat.
- **Files** for browsing USB drives and the console's storage folder by folder.
- **Album covers** from your songs, from pictures in their folders, and, only when you ask, from
  [MusicBrainz](https://musicbrainz.org) and the [Cover Art Archive](https://coverartarchive.org).
- **Themes** for the menus, some with a slow moving background.
- **Music on the home screen**: the song goes on when you leave the app. The PS4's quick menu gets a Now Playing
  entry with the controls, your queue, your favorites and your albums. A small player is loaded into the PS4's own menu for
  this. It isn't loaded when **Settings > Keep playing when you leave** is off.
- **Equalizer** with six settings, and **volume leveling** that raises quiet songs and never turns a loud one down.
- **Volume** for the app itself, so other apps keep theirs.
- **Sync setting** for speakers that play late, such as Bluetooth.
- **Formats**: FLAC, MP3, M4A/AAC, OGG, Opus, WAV, WMA, AIFF, APE and WavPack, through
  [mpv](https://mpv.io).

![Folders](screens/folder.png)

## Adding music

Put songs on a USB drive formatted as exFAT or FAT32, or copy them to `/data/Music` on the console.
`tools/copy_music_to_ps4.py` copies a whole folder over GoldHEN's FTP server and checks every file:

```
python tools/copy_music_to_ps4.py "C:/My music" <PS4-IP>
```

Lava Deck looks for music when it starts. **Settings > Look for music again** checks without a restart.

## Controls

The controls are on the screen. Move with the D-pad, press **Cross** to use what's highlighted, and **Circle** to go
back.

| Button | In the menus | On the full-screen visuals |
|---|---|---|
| D-pad | Move | Change the visual |
| Sticks | Move | Steer the visual: left stick pushes it, right stick zooms and spins it |
| Cross | Press | Open the controls |
| Circle | Back | Back to the menus |
| Triangle | Playlists, on a song | Keep the bar on the screen |

From a list, **Left** opens the side menu and **Right** goes to the song's heart and then the player. L2 and R2 skip a
page in long lists.

## Known limits

- The part that plays on the home screen runs inside the PS4's own menu, so a fault there can crash the menu. A restart
  of the PS4 clears it. A new version of that part also needs a restart.
- Music on the home screen has not been tried while a game is running.
- The quick menu's entry stands in for Spotify's. A real Spotify app has not been tried next to it.
- Playing from a USB drive has not been tried on a console yet. `/data/Music` has.
- Downloading covers needs songs with artist and album tags. Covers inside songs and folders don't need it.
- Memory use grows slowly while visuals change, by very roughly 200 MB an hour. Restart the app if you leave
  it running all day.
- Songs in a playlist can't be moved around yet.
- MusicBrainz is asked only when you press **Get missing covers**. It is sent the album, artist and song names
  of albums without a cover.

## Building it

There are no ready-made packages. [BUILD.md](BUILD.md) explains how to build one on Windows. It builds its own
PS4 graphics driver, because MilkDrop needs OpenGL ES 3 and the console's own library only has version 2.

Earlier versions were called Spin, and some names inside the project (the data folder `/data/spin` and the
build target) still say so. It isn't a jailbreak, and it won't run on a PS4 without one.

Since 1.0 the title ID is `LAVA01963`, so it installs next to an older build instead of updating it. Your settings
and favorites carry over, and the old app can be deleted.

## Credits

- [MilkDrop](https://www.geisswerks.com/milkdrop/) by Ryan Geiss, through
  [projectM](https://github.com/projectM-visualizer/projectm) (LGPL-2.1), included here with changes for
  the PS4
- The presets are by their many authors, credited by name while they play. They come from projectM's
  [Cream of the Crop](https://github.com/projectM-visualizer/presets-cream-of-the-crop) collection, and the
  pictures some of them use from its
  [texture pack](https://github.com/projectM-visualizer/presets-milkdrop-texture-pack). They were shared
  freely for years but never had a formal licence. If one is yours and you want it removed, please open an
  issue.
- [ps4-kit](https://github.com/iHaiDeeZ/ps4-kit) (MIT), [OpenCE-PS4](https://github.com/iHaiDeeZ/OpenCE-PS4)
  and [OrbisWeb](https://github.com/iHaiDeeZ/OrbisWeb) (GPL-2.0 or later) by iHaiDeeZ: running
  [Mesa](https://mesa3d.org) on the PS4's graphics chip. `tools/milkdrop/mesa-patches` is built on that work.
- [pPlay](https://github.com/Cpasjuste/pplay) and [libcross2d](https://github.com/Cpasjuste/libcross2d) by
  Cpasjuste (GPL-3.0): the interface follows pPlay's design and uses some of its icons, and libcross2d, included
  here with changes, draws it
- [Shell Companion](https://github.com/Breezyslasher/playstation-shell-companion) by Breezyslasher (GPL-3.0, its client
  Apache-2.0): the player on the home screen, included here with changes, listed in
  `third_party/shell-companion/CHANGES.txt`
- [OrbisDesk](https://github.com/jl-casella/OrbisDesk), PS4 Multiboot and ps4-linux: what they found out about PS4 Pro mode
- [mpv](https://mpv.io) and [FFmpeg](https://ffmpeg.org): playing and reading music
- [pacbrew](https://github.com/PacBrew) and [OpenOrbis](https://github.com/OpenOrbis): the PS4 libraries and
  tools
- [Inter](https://rsms.me/inter/): the font, under the SIL Open Font License 1.1

The code was written by Claude, Anthropic's AI model.

The music and covers in the screenshots are made up.

## Licence

[GPL-3.0](LICENSE). The included libraries keep their own licences, found in their folders.

Lava Deck is not affiliated with or endorsed by Sony, Spotify, MusicBrainz or the makers of MilkDrop.
