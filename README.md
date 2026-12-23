<img width="1400" alt="liberty_github" src="https://github.com/user-attachments/assets/926dd80a-5650-47c9-a529-62176e5bdb6d" />

**AI Disclosure: Pretty much the entire project was created by Claude AI. Widescreen-enhanced artwork and other minor graphic alterations are the exception.**

Liberty is a native, modern PC version of **Alien Carnage** (also known as **Halloween Harry**), the 1993 DOS platform shooter by SubZero Software, published by Apogee. The whole game has been pulled apart and rebuilt from the ground up, so it now runs directly on Windows, Linux (including the Steam Deck, naturally). You can play it exactly as it was in 1993, or switch on a set of modern improvements.

## Getting started

1. Download the freeware game from [DOS Games Archive](https://www.dosgamesarchive.com/download/alien-carnage) (or wherever else you can find it) and unzip it into a folder.
2. Download the latest Liberty build for your system from the [Releases](../../releases) page.
3. Copy everything from the Liberty download into the game folder (alongside `HARRY.-0`).
4. Run `liberty.exe` (Windows) or `liberty` (Linux / Steam Deck).

`required_files.txt` lists the game files Liberty needs. Settings live in `harryport.ini`, which is created on the first run, but you can change nearly everything from the in-game **Game Options** menu (**F3**, or **Start** on a controller).

## What does Liberty offer over the original release?

- **Widescreen**: 16:9, 16:10 and 21:9 views with extended artwork, plus HUD options (classic, off or overlay).
- **Smooth motion** at 60 fps or your display's full refresh rate, with run-ahead to cut input delay.
- **Full controller support**, including menus and name entry, plus remappable keys and buttons.
- **Quicksave and quickload** (F5 / F9, or the bumpers).
- **New Game Options menus** in the game's own style, usable during play.
- **Decaf Mode**: an optional gentler control scheme with finer steps, tap-to-step, jetpack momentum and softer falls.
- **Better audio**: high-quality mixing, and sound effects that no longer cut each other (or the music) off.
- **Halloween Harry or Alien Carnage** title branding, your choice.
- Crisp scaling filters, windowed or fullscreen, fixes for a few original bugs, and an **Original mode** that plays exactly like the DOS game.

---

## How it was made (for the technically minded)

### The starting point

Halloween Harry is not one program but sixteen. `CARNAGE.EXE` is a small launcher that runs a chain of separate Turbo Pascal 7 executables (`HARRY0.-0` to `HARRY15.-0`, plus `HARRY99.-0`), one after another. They include the setup screen, the logos, the intro cutscene, the main menu, the mission briefings, the elevator tally, game over and the credits, and `HARRY5.-0` is the game itself (about 105 KB of 16-bit real-mode code). The programs talk to each other through files on disk (`HARRY.CFG`, `HARRY.TOP`, a resume file) and DOS exit codes. The art, maps, music and sounds live in archive files compressed with PKWARE's DCL "implode".

Liberty reproduces all of it: the launcher's scene sequencing, all of the front-end programs, and the engine.

### Reverse engineering

- **Our own tooling.** A disassembler and annotation tools (`tools/hhdis.py`, `xmap.py`, `callgraph.py`) map out each executable. Turbo Pascal's runtime library and the units shared between the programs are recognised by fuzzy matching (`procmatch.py`, `units.py`), so each shared routine only has to be understood once.
- **An emulator built for the job.** `tools/pcemu.py` is a small DOS PC built on the Unicorn CPU emulator: an MZ loader, the DOS and BIOS services the game uses, a PIT timer interrupt at the programmed rate, keyboard IRQs, VGA mode 13h with a DAC, and the vertical-retrace port. It runs the original programs unmodified, from `CARNAGE.EXE` through to gameplay.
- **Notes as we go.** `HH_NOTES.md` records every file format, memory layout, unit map, quirk and decision. It is the project's real design document.

### The port's architecture

The C code keeps the original's memory model on purpose. There is a flat 1 MB+64 KB array standing in for real-mode memory. The game's variables live in it at their original data-segment addresses, behind macros. Turbo Pascal's heap manager is ported exactly, so every pointer the game makes is the same pointer the original made. That sounds odd, but it pays off in several ways:

- Save files (raw dumps of the data segment) stay compatible with the original layout.
- The game's sprite cache, which evicts round-robin, behaves byte for byte the same.
- Most importantly, the port can be **compared against the original, memory image by memory image**.

Only the logic is rebuilt: at start-up each program's original executable is still loaded into that memory to provide its initialised data (text, tables, palettes), which is why Liberty asks for the original program files alongside the game data.

Blocking screens (prompts, pause, the save menu) keep the original's busy-wait loops. Each spin calls into the platform layer (SDL2), which pumps input, runs due timer ticks and presents the picture. Hardware is replaced by hooks: the timer interrupt, the keyboard interrupt (PC scan codes, including the E0 prefix), the VGA palette, retrace and the Sound Blaster DMA. The same core runs headless inside the tests and behind SDL in the game.

### Proving it's the same game: differential testing

Every routine was checked against the original running in the emulator:

- **Unit tests.** Snapshot the original at a point in gameplay, then far-call one original routine in the emulator and the ported routine in a shared library with the same inputs. Compare all of conventional memory afterwards (except the stack).
- **End-to-end tests.** Run the original in demo mode and capture the whole of memory at every pass of the game loop. The port must turn frame *k* into frame *k+1* exactly, given the same number of timer interrupts. All four demo recordings run to their end **bit-exact** (655 + 780 + 1166 + 859 frames), as do long runs of random keyboard play, including deaths, respawns and game over.
- **Front-end tests.** The front-end programs run in both versions side by side, and the sequence of distinct visible states (screen, palette, text buffer) must match, along with the exit code and the files written.
- **Audio.** The Sound Blaster mixer and MOD-style music player are transcribed and compared byte for byte with the original's DMA blocks, for every song with random effects, mutes and volume changes.

The suite is 154 test groups (`tests/run_all.sh`). Writing it surfaced a long list of original quirks, such as an empty string drawn as 65,536 characters, sprites one pixel wide drawn as 65,536 words, a one-frame-late input snapshot, bosses that ignore their invulnerability timer, and a QUIT prompt whose "No" never worked. Every one is reproduced in Original mode and listed in `HH_NOTES.md`.

### Timing

The game sets the PC timer to about 54.6 Hz and steps its logic every second tick, so it runs at about **27.3 steps a second**. Liberty keeps that exactly. The Smooth motion options don't speed the game up. They draw **in-between pictures** by interpolating the positions of actors, shots, the player, the camera and the quarter-speed parallax layer, timed against the game's own even 27 Hz timeline.

**Run-ahead** uses the flat memory model. The entire game state is that memory array plus a few variables, so Liberty can snapshot it, run the next logic step early to show its result a frame sooner, then restore and continue. Sound calls are held back while it predicts. A test mode checks that every predicted frame equals the real one.

### Widescreen

The original already draws into off-screen buffers 408 pixels wide with a 320-pixel window, which made widening the view practical. Liberty widens the visible area, redraws the extra margins (including sprites the original's cache never loaded, because they were never on its 4:3 screen), keeps the backdrop wrapping sideways, and swaps in widened artwork for full-screen pictures. The widened art is drawn by hand and built into the executable.

### Enhanced features without breaking the original

Everything new is a switchable layer, and **Original mode stays bit-exact**:

- **Decaf Mode** adds its own code paths in the player tick (finer steps, a tap latch so short presses register, jetpack momentum, eased falls), so demos and original play are untouched.
- **Audio.** Original audio uses the transcribed 8-bit Sound Blaster mixer. Enhanced audio runs the same replayer at full output quality, and gives sound effects their own voices instead of stealing two of the four music channels.
- **New menus** are drawn with the game's own fonts, and character colours are re-mapped onto each screen's palette.
- **Quicksave** stores the whole memory image plus a few display and input variables.
- **Name entry by controller** works by editing the game's own string buffer in place.

### Building it yourself

Liberty needs a C compiler, CMake and SDL2. See [BUILDING.md](BUILDING.md) for Windows (Visual Studio and vcpkg) and Linux. GitHub Actions builds both on every push.

### Repository layout

| Path | What's there |
|---|---|
| `src/` | The port: engine, front-end programs, launcher, platform layer (about 14,000 lines of C) |
| `tests/` | Differential tests against the original running in the emulator |
| `tools/` | Emulator, disassembly and analysis tools, asset extraction and the asset-pack builder |
| `assets/` | Liberty's own artwork (widened pictures, overlays, menu font, icon), built into the exe |
| `HH_NOTES.md` | The full reverse-engineering and design notes |

No original game data is included in this repository. You need the freeware release to play.

## Credits

- **Halloween Harry / Alien Carnage** (1993) by John Passfield, Robert Crane and Tony Ball (SubZero Software), published by Apogee. Re-released as freeware in 2007. Halloween Harry is © John Passfield.
- **Liberty**: PaulloDEC (Gnusto), built with Claude AI.

## License

The Liberty source code and tools are released under the [MIT License](LICENSE). The game itself, its data files and artwork derived from it remain the property of their respective owners.
