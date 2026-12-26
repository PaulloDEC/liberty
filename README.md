<img width="1600" alt="liberty_4x" src="https://github.com/user-attachments/assets/f0f888a5-b392-4bde-bfac-b4fde974c117" />

# Liberty - An Enhanced PC Port of "Alien Carnage" / "Halloween Harry"

**AI Disclosure: Pretty much the entire project was created by Claude AI. Widescreen-enhanced artwork and other minor graphic alterations are the exception.**

Liberty is a native, modern PC version of **Halloween Harry**, the 1993 DOS platform shooter by SubZero Software, published by Apogee and later renamed **Alien Carnage**. The whole game has been pulled apart and rebuilt from the ground up, so it now runs directly on Windows and Linux (including the Steam Deck, naturally). You can play it as it was in the '90s, or switch on a set of modern improvements.

| | | |
| :---: | :---: | :---: |
| <img width="3840" height="2160" alt="Screenshot (15)" src="https://github.com/user-attachments/assets/9ea71867-ee40-40dc-a0c1-5538f97930b2" /> | <img width="3840" height="2160" alt="Screenshot (17)" src="https://github.com/user-attachments/assets/264e13fc-32e7-40ed-b71c-33e619e37a82" /> | <img width="3840" height="2160" alt="Screenshot (20)" src="https://github.com/user-attachments/assets/7b5ecafa-06a1-41ac-aeb6-6f4f934138b7" /> |
| *Stunning 256-colour visuals* | *Gruesome foes and deadly hazards* | *Sprawling urban environments to explore* |

## Getting started

**You'll need:**

- A 64-bit Windows or Linux PC, or a Steam Deck
- The freeware release of Alien Carnage, from [DOS Games Archive](https://www.dosgamesarchive.com/download/alien-carnage) or wherever else you can find it. Other versions haven't been tested.

No original game files are included.

1. **Download the game** and unzip it into a folder.
2. **Download the latest Liberty release** for your system from the [Releases](../../releases) page.
3. **Copy everything from the Liberty download** into the game folder, alongside `HARRY.-0`.
4. **Run `liberty.exe`** (Windows) or `liberty` (Linux).

You can change nearly everything from the in-game **Game Options** menu (**F3**, or **Start** on a controller).

**Steam Deck:** follow the same steps with the Linux version in Desktop Mode, then add `liberty` to Steam as a non-Steam game. SDL2 is included, so there's nothing else to install.

**If it doesn't start**, check that Liberty is in the same folder as the game, and that everything in `required_files.txt` is there. On Linux, running it from a terminal shows any error messages.

> **Windows might warn you** about an unknown publisher, because the program isn't signed. Choose **More info**, then **Run anyway**.

## What's new

Choose **Original mode** and Liberty plays like the DOS game, quirks and all. The one deliberate difference is that answering "No" to the quit prompt now works.

**The big ones**

- **Widescreen.** 16:9, 16:10, 21:9 or whatever shape your window is, with extended artwork in some cases.
- **Smooth motion.** 60 fps or your display's full refresh rate, with run-ahead to cut input delay.
- **Full controller support.** This includes menus and name entry, and both keys and buttons can be remapped.
- **Quicksave and quickload.** F5 and F9, or the bumpers.
- **Decaf Mode.** An optional, gentler control scheme with finer steps, tap-to-step, jetpack momentum and softer falls.
- **Better audio.** High-quality mixing, with sound effects that no longer cut each other (or the music) off.
- **What's in a name?** Your choice of Halloween Harry or Alien Carnage branding

**Also included**

- Classic, floating/overlay or no HUD options
- New "Game Options" menus in the game's own style, usable during play
- Crisp scaling filters, windowed or fullscreen
- Fixes for a few original bugs

## Good to know

- Game Options isn't available in Original mode. To get it back, set `menus = new` in `harryport.ini`.
- There's one quicksave slot, and it only loads in the mission and zone where it was made.
- Regular saves (F2) restart you from the beginning of the level, as they always did.
- In widescreen, enemies in the extra space at the sides wait until you get closer before they move.
- Liberty uses one controller at a time. If you unplug it, you may need to restart the game.
- Settings live in `harryport.ini` in the game folder, next to your saves.
- **Found a bug?** Please [open an issue](../../issues). Include your system, your `harryport.ini`, the mission and zone, and a screenshot if it's something you can see. It also helps to know whether it happens in Original mode.

---

# Under the hood

Everything below is for the curious. You don't need any of it to play.

## How it was made

### Taking it apart

Halloween Harry isn't one program but sixteen. `CARNAGE.EXE` is a small launcher that runs a chain of separate Turbo Pascal programs for the logos, the intro, the main menu, the mission briefings, the credits and so on. `HARRY5.-0` is the game itself. They talk to each other through files on disk and DOS exit codes. Two of the sixteen are leftovers that the freeware game never runs.

Custom tools mapped each program. `hhdis.py` disassembles them, `xmap.py` and `callgraph.py` chart how they fit together, and `procmatch.py` and `units.py` recognise code shared between programs, so each shared routine only had to be understood once.

Another tool, `pcemu.py`, is a small DOS PC built on the Unicorn CPU emulator. It runs the original programs unmodified, which is what made the testing below possible.

### Rebuilding it

Liberty reproduces the launcher, all the front-end programs and the game engine in about 14,000 lines of C, using SDL2.

The code keeps the original's memory layout on purpose. One large array stands in for the DOS PC's memory, and the game's variables live at their original addresses inside it. That sounds odd, but it means the port can be **compared against the original, memory image by memory image**.

Only the logic was rebuilt. The text, tables and palettes inside the original programs are still read from them at start-up, which is why Liberty needs those files alongside the game data.

### Checking it against the original

- **Routine by routine.** An original routine runs in the emulator and its replacement runs in C, both from the same starting point. All of conventional memory except the stack is then compared.
- **Whole demos.** All four of the game's demo recordings run to their end with memory matching exactly on every frame: 3,460 frames in total. Long runs of random play were compared the same way.
- **Front end.** The menus and story screens run side by side in both versions, comparing what's on screen and the files they write.
- **Audio.** The sound mixer and music player are compared byte for byte with the original's output, for every song.

This turned up a long list of original quirks. Drawing an empty string really drew 65,536 characters, some bosses ignored their own invulnerability timer, and the quit prompt's "No" never worked. Apart from that last one, they're all reproduced in Original mode.

### The new parts

- **Smooth motion.** The game still runs at its original 27.3 steps a second. Liberty draws in-between pictures by sliding the player, enemies, shots and scenery between steps.
- **Run-ahead.** Because the entire game state sits in one block of memory, Liberty can copy it, run the next step early to show the result sooner, then put everything back.
- **Widescreen.** The original already drew into buffers wider than the screen, which made a wider view practical. Liberty fills in the extra margins and swaps in hand-drawn wide versions of the full-screen pictures.
- **Decaf Mode and the rest.** Everything new is a separate layer that can be switched off, so Original mode isn't affected.

## For developers

You'll need a C compiler, CMake and SDL2. See [BUILDING.md](BUILDING.md) for Windows (Visual Studio and vcpkg) and Linux. GitHub Actions builds both on every push.

| Path | Contents |
| --- | --- |
| `src/` | The port: engine, front-end programs, launcher and platform layer |
| `tests/` | The comparison tests, run with `run_all.sh` |
| `tools/` | The emulator, disassembly and analysis tools, and the asset-pack builder |
| `assets/` | Liberty's own artwork, built into the program |
| `HH_NOTES.md` | The full research notes: file formats, memory layout, quirks and design decisions |

## Credits

- **Halloween Harry / Alien Carnage** (1993) by John Passfield, Robert Crane and Tony Ball (SubZero Software), published by Apogee. Re-released as freeware in 2007. Halloween Harry is © John Passfield.
- **Liberty:** Built with Claude AI, guided and tested by PaulloDEC.
- **font8x8** by Daniel Hepper, based on work by Marcel Sondaar.

## Licence

Liberty's own source code and tools are released under the [MIT licence](LICENSE).

Liberty uses SDL2 (zlib licence) and font8x8 (public domain). Its decompressor was written from the documentation in Mark Adler's `blast.c`.

The MIT licence doesn't cover the game, its data files or artwork derived from it, which remain the property of their respective owners. This is an unofficial fan project, not affiliated with or endorsed by them.
