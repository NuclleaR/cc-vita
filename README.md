# cc-vita

An unofficial native PS Vita port of Castle Crashers (the original, classic look, not Remastered). A custom engine runs the game's own Flash content and ActionScript from your copy of the game, drawn on the Vita's GPU at full speed.

This is a fan project. It is not made, approved or supported by The Behemoth, who own Castle Crashers.

**No game data is included, and none may ever be committed (see `.gitignore`).** You need your own copy of Castle Crashers on PC (Steam). The app reads the data files from it at runtime. Please don't ask for or share game files.

## Install

You need a PS Vita with HENkaku or Ensō and VitaShell, plus your own Steam copy of Castle Crashers on a PC.

### 1. Install the app

1. Get `cc-vita.vpk` from this repository's [releases](../../releases/latest), or build it yourself (see [Building](#building)).
2. Copy the VPK to the Vita, for example to `ux0:downloads/`.
3. In VitaShell, open the VPK and press Cross to install it. The "CC Vita (unofficial)" bubble appears on the home screen.

To update, install the new VPK over the old one. Your save and settings are kept.

### 2. Get the data files from your PC copy

In Steam, right-click Castle Crashers and choose Manage, then Browse local files. Copy the whole folder somewhere else first and work on the copy, never on the Steam folder itself.

The game's `data/game/*.pak` and `data/levels/*.pak` files are encrypted. Unpack them with the community Castle Mod Tool, which turns each `.pak` into a `.swf` file (for example `game/MAIN.pak` gives `MAIN.swf`).

You'll need these from your copy:

| On the Vita | Comes from | Needed for |
| --- | --- | --- |
| `game/*.swf` | `data/game/*.pak`, unpacked | The game itself (`MAIN.swf`, `MENU.swf`, `PLAYER.swf`, ...) |
| `levels/*.swf` | `data/levels/*.pak`, unpacked | The levels (`LEVEL1.swf`, ...) |
| `fonts/synjUnicode_20.fnt` and `fonts/synjUnicode_20_0.dds` | `data/fonts/` | All menu text |
| `sfx/*.mp3` | `data/sounds/*.xma`, with [`tools/convert_audio.py`](tools/convert_audio.py) | Sound effects |
| `music/*.mp3` | `data/music/*.xma`, with [`tools/convert_audio.py`](tools/convert_audio.py) | Music |
| `strings_en.txt` | `castle.exe`, with [`tools/extract_strings.py`](tools/extract_strings.py) | Menu and map text |
| `strings_help_en.txt` | `castle.exe`, with [`tools/extract_help.py`](tools/extract_help.py) | Help & Options pages |

Make the two text files on the PC, from a copy of `castle.exe` (Python 3):

```
python tools/extract_strings.py --exe "<your copy>/castle.exe" --out <folder>
python tools/extract_help.py --exe "<your copy>/castle.exe" --out strings_help_en.txt
```

`extract_strings.py` writes one `strings_<language>.txt` per language. You need `strings_en.txt`.

#### Make the sound files

You need Python 3 and ffmpeg (`winget install Gyan.FFmpeg` on Windows, `sudo apt install ffmpeg` on Debian or Ubuntu, `brew install ffmpeg` on macOS). Then run:

```
python tools/convert_audio.py --data "<your copy>/data" --out <folder>
```

This writes `<folder>/sfx/` and `<folder>/music/`, 466 MP3 files in all, keeping each file's name. Copy both folders to the Vita in the next step. The 17 `PBP_*.mp3` files aren't used yet, so you can leave them out.

#### Cut the shapes ahead (optional, for shorter loading)

The game's art is outlines, and cutting them into triangles is most of the time a file takes to load. The PC can do it once instead of the Vita at every start. On Linux or WSL, with gcc and zlib, from this repository:

```
tools/cut_shapes.sh <folder with game/ and levels/> <folder>/cut
```

Copy `cut/` (about 47 MB) to the Vita in the next step. Without it, or without a file in it, the Vita cuts the shapes itself and everything looks the same. Make it again if the game's files change.

### 3. Copy the data to the Vita

1. Connect the Vita to the PC. You can use VitaShell's FTP server (press Select in VitaShell, then connect an FTP client such as FileZilla or WinSCP to the address it shows, with no login), or its USB mode. Keep the Vita awake while copying.
2. On the Vita, create the folder `ux0:data/CastleCrashers/`.
3. Copy the files into it as shown below. Don't rename the `.swf` files.

When you're done, it should look like this:

```
ux0:data/CastleCrashers/
├── game/MAIN.swf          (and the other game .swf files)
├── levels/LEVEL1.swf      (and the other level .swf files)
├── fonts/synjUnicode_20.fnt
├── fonts/synjUnicode_20_0.dds
├── sfx/*.mp3
├── music/*.mp3
├── cut/*.cut              (optional: shorter loading)
├── strings_en.txt
└── strings_help_en.txt
```

Check that each folder holds its files directly. A common mistake is ending up with `ux0:data/CastleCrashers/data/game/` or `game/game/`.

Optional extras:
- **Volleyball** (the PS3 mini game) needs `VMENU.swf` from your own PS3 copy, in `game/`.
- **Custom characters and a custom pet** go in `custom/` and `custom/animal/`. The release notes explain how to make them.

### Sound and music

Without `sfx` or `music` the game still runs, just without that kind of sound. If there's no sound:
- Check that the files are in `ux0:data/CastleCrashers/sfx/` and `ux0:data/CastleCrashers/music/`, not in a subfolder.
- Check the Music and SFX volumes in Help & Options, then Settings.
- Check the Vita's own volume.

### 4. Start the game

Tap the bubble. If `MAIN.swf` is missing, the app says so instead of starting. For anything else that's missing, `ux0:data/CastleCrashers/log.txt` says which file and where it expected it. Include that file with any bug report.

## Controls

| Button | Action |
| --- | --- |
| Left stick | Move: a light tilt walks, a full tilt runs |
| D-pad | Run, menu selection |
| Square | Light attack |
| Triangle | Heavy attack |
| Cross | Jump, accept |
| Circle | Use item, back |
| L | Block |
| Hold R + an attack | Magic |
| Right stick flick | Switch item (touch can do this too, see Settings) |
| Start | Pause |
| Select + Up | Stats overlay |

Buttons can be remapped in Help & Options, then Controls.

Menus follow the console's own confirm button. On a Japanese Vita, where the system confirms with Circle, Circle accepts and Cross goes back in every menu and on the map, and the on-screen prompts show it. In a fight nothing changes: Cross jumps and Circle uses the item.

The small number in the top right corner is the frames shown per second (the game itself runs at 30).

## Settings

Help & Options, then Settings: Music and SFX volume, Auto Potion, Block / Magic (swaps the two shoulder buttons), Item Switch (right stick, front or rear touch), HUD Size (Small to Extra Large), Menu Text Size (Normal to Extra Large), Language (English, Ukrainian), and on the title screen's Settings, FRESH Look (BETA).

### Ukrainian

The Ukrainian texts and letters come with the app: no other files are needed for them. The letters go with the font from your own copy, so `fonts/` has to be there. Texts that are part of the game's pictures stay in English.

## Saves

Progress, characters and unlocks are kept in `ux0:data/CastleCrashers/save.dat`, settings in `settings.txt` and achievements in `achievements.dat`, all in the same folder. Back them up before deleting the app's bubble.

## Multiplayer (BETA)

Wi-Fi co-op Vita to Vita, and online co-op by game code (the host's router needs UPnP), up to 4 players. Every player needs the same version. Custom characters and pets are off in Wi-Fi and online games. On a Vita TV, extra controllers can join local co-op.

A New 3DS with our port of the game can play along on the same Wi-Fi, if both have the same network version (`NET_VERSION` in `src/net.h`). Best open the game on the 3DS and join it on the Vita.

## Not working

- Trophies.
- Steam Workshop characters (their files are encrypted).

## Building

With [VitaSDK](https://vitasdk.org) installed and `VITASDK` set, plus libmpg123 for the Vita in the SDK:

```
mkdir build && cd build
cmake ..
make
```

This builds `cc_vita.vpk`. Python 3 is needed, too: it draws the Ukrainian letters and the LiveArea art.

### A VPK for others

`tools/release/make_release.sh` builds the VPK that may be published, and puts what has to go with it in `build/release/publish`: the sources of the two LGPL libraries in it (mpg123 and pthread-embedded) and the sums of all the files. It stops if something of the game's, or a library without its license, got in. Put all the files in one release, its tag on the commit they were built from, so that anyone can build the program again with other versions of those libraries.

### Benchmark

`cmake -DCC_BENCH=ON ..` builds CC Bench instead, an app of its own beside the game. It uses the same files in `ux0:data/CastleCrashers/`, gets through the menus by itself, plays levels the same way every time, and writes what they took to `bench.txt` there (the report before stays as `bench_prev.txt`). It never touches the save, the achievements or the settings. A `bench.cfg` beside the report can change what it plays:

```
ticks = 900
levels = 11 9 7
msaa = 4
```

### LiveArea art

The VPK has a bubble and LiveArea art of its own, drawn by `tools/livearea/draw_cover.py`. The game starts from the system's own gate, the framed picture with the blue Start button.

For your own console you can have the game's art there. `tools/livearea/make_livearea.sh GAME_DIR FONTS_DIR OUT` renders it from your game files (it needs Python with Pillow and NumPy), then `cmake -DLIVEAREA_DIR=OUT ..` puts it in the VPK, which is then named "Castle Crashers". That art belongs to The Behemoth: don't commit it, and don't share a VPK with it.

## Desktop harness

`tools/hosttest.c` builds the engine for Linux or WSL and writes frames as PPM images, so changes can be checked without a Vita. Its options and environment variables are listed in [`HANDOFF.md`](HANDOFF.md), along with the project's current state and the facts that cost time to find.

`tests/run.sh` builds it and runs the tests (gcc and Python 3). `tests/run.sh GAME_DIR`, with the folder you copied to the Vita, also checks the menus with the game's own font and art, and the buttons in the game's own files.

## How it works

- `src/swf.c` parses the game's SWF files: shapes, sprites, timelines and ActionScript.
- `src/as_*.c` is an ActionScript 1/2 interpreter that runs the game's own scripts. The parts of the game that live in `castle.exe` (menus, pause menu, saves, natives the scripts call) are reimplemented in `src/cc_host.c`, `src/cc_native.c`, `src/pause_menu.c` and `src/help_book.c`.
- `src/render.c` tessellates each shape once with libtess2 and caches it. Each frame becomes one triangle list for the GPU. Masks use the stencil buffer.
- `src/audio.c` mixes the sound effects and streams the music with libmpg123.
- `src/language.c` switches the texts' language. The Ukrainian ones are in `data/text/`, and `tools/draw_letters.py` draws the letters the game's font lacks from the strokes in `data/font/uk.txt`.
- `src/main.c` is the Vita app.
- `third_party/libtess2` is vendored from memononen/libtess2 (SGI Free Software License B), see its `VERSION`.

`sce_gap.ld` works around a VitaSDK quirk: `vita-elf-create` fails with "segment 1 overlaps" when the code happens to end just below a 64 KB boundary.

## License

The source code is under the MIT License, see `LICENSE`. That does not cover Castle Crashers or any of its art, audio, data or names, which belong to The Behemoth.

The program has libraries in it under licenses of their own, among them mpg123 and pthread-embedded under the LGPL 2.1. [`licenses/README.txt`](licenses/README.txt) lists them all; the VPK has it with their full texts, in `licenses/`.

---

<p align="center">
  <a href="https://buymeacoffee.com/sirjahjah">
    <img src="assets/buy-me-a-coffee.png" alt="Buy me a coffee" width="250">
  </a>
</p>
