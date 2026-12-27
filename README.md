# Dynasty Warriors 2: Asset Viewer

![The first page of the viewer](docs/window.png)

Look at everything in the PlayStation 2 game: fly through the 8 stages, and turn every officer, general, soldier, horse, weapon, building and
object around, with all their moves. A small Windows program, nothing to install.

**You need your own copy.** Nothing of the game is in the download. The viewer makes its files from your disc, on your PC:

- **Dynasty Warriors 2**, USA, SLUS-20079, as a `.cue` / `.bin` or an `.iso`, or the disc itself in a drive

Other regions and the other games of the series do not work.

## How to start

1. Download [DW2-Asset-Viewer-Windows-x64.zip](../../releases/latest/download/DW2-Asset-Viewer-Windows-x64.zip) and unpack it.
2. Double-click **DW2 Asset Viewer**. If Windows asks: *More info*, *Run anyway* (the program is not signed).
3. Click **Choose your copy of the game**, or drop your disc image onto the window.
4. A few seconds later everything is there. This happens only once.

Your copy is only read, never changed, and the program never goes online. `.chd`, `.cso` and `.zso` images and packed files (`.zip`, `.7z`,
`.rar`) have to be unpacked first.

## What is in it

| | |
| --- | --- |
| **Stages** | All 8, complete, to fly through: with the light, fog and sky of the game |
| **People** | The 28 officers, the generals and the soldiers in their colours, with their weapons, moves, faces and result poses |
| **Things** | Horses, weapons, trees, buildings, walls, gates, bridges, ships, siege engines, items |
| **The opening film** | Its people, weapons and scenery |
| **Pictures** | Portraits, maps, endings, effects and lettering |

918 things in 15 categories, with a search. Sounds and music are not in it.

## Keys

| Looking at a model | |
| --- | --- |
| Drag, right drag, wheel | Turn, move, nearer or farther |
| Left / Right | Previous or next |
| Up / Down | Its moves (or click one in the list) |
| Space, S | Stop or go on, slow motion |
| C, V | Other colours, other weapon or none |
| P | The pictures it is painted with |

| Flying through a stage | |
| --- | --- |
| W A S D, E / Q | Fly, up and down |
| Hold a mouse button | Look around |
| Shift / Ctrl, wheel | Faster or slower |
| R / T | First view, from straight above |
| B, F | Brightness, fog |
| 1 to 8 | Another stage |

F11 is full screen, Esc goes back, and a gamepad works too. The rest is in the download's `READ ME.txt`.

## What your PC needs

Windows 10 or 11, 64-bit, a graphics card with OpenGL 3.3, and about 350 MB of free space. The files made from your copy are kept in
`%LOCALAPPDATA%\DW2 Asset Viewer`. To delete them or to choose another copy, press F2 on the first page. Please do not pass them on: they are
parts of the game.

## For the curious

The viewer is C++ with [raylib](https://www.raylib.com), about 3,900 lines in `source`. To build it you need Visual Studio (tested with 2026) with "Desktop
development with C++" (it brings CMake along). In its *Developer PowerShell*, in this folder:

    cmake -S source -B build
    cmake --build build --config Release --target asset_viewer

The first line downloads raylib 5.5. The program is then in `build/Release`.

| File | What is in it |
| --- | --- |
| `disc.h`, `disc_files.txt` | Reading a disc image or disc, and where its files are |
| `formats.h` | The game's formats: stages, models, pictures, moves |
| `stagefile.h`, `libraryfile.h`, `maker.cpp` | Making the viewer's own files from them ([docs/files.md](docs/files.md) describes these) |
| `stage.h`, `library.h`, `viewer.cpp`, `choose.inc` | Reading those, drawing, and the pages |
| `words.h`, `object_names.txt`, `units.csv` | Names of people, moves and objects |
| `tests.inc` | Tests without a visible window; the top of `viewer.cpp` lists them |

## Credits and licence

Made by [Senoka](https://github.com/Senoka) with [Claude](https://claude.com/claude-code) (Anthropic), which wrote the code.

- [raylib](https://www.raylib.com) by Ramon Santamaria and others (zlib licence) draws everything.
- [Burn Engine](https://github.com/PythWare/Burn-Engine) by PythWare: its research showed how the game's files are packed. None of its files
  are in the viewer.

The code is under the MIT licence, see [LICENSE](LICENSE). It covers the viewer only, not the game or anything made from your copy of it.

A fan project, not connected with or endorsed by KOEI TECMO or Sony. Dynasty Warriors is a trademark of
KOEI TECMO GAMES; PlayStation is a trademark of Sony Interactive Entertainment. Dynasty Warriors 2 was made by Omega Force and published by Koei.
