# Building and running the Halloween Harry / Alien Carnage port

The port needs your own copy of the Alien Carnage freeware release (the folder containing
`HARRY5.-0`, `HARRY.-0`, `MAPS.-0`, `SFX.-0`, `HARRY.HSB`, `ALIEN.ICO`, ...).  Nothing from the
game is included in this source.

## Windows (Visual Studio 2022 + vcpkg)
1. Install Visual Studio 2022 with "Desktop development with C++" (includes CMake).
2. Install SDL2 with vcpkg:
   `git clone https://github.com/microsoft/vcpkg C:\vcpkg`, then `C:\vcpkg\bootstrap-vcpkg.bat`,
   then `C:\vcpkg\vcpkg install sdl2:x64-windows`.
3. In a "Developer PowerShell for VS 2022" in the `port` folder:
   `cmake -B build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake`
   `cmake --build build --config Release`
4. Run: `build\Release\liberty.exe -d "C:\Games\AlienCarnage"`
   (SDL2.dll is copied next to the exe by vcpkg), or copy `liberty.exe` and `SDL2.dll` into the
   game folder and run it from there.

## Linux / Steam Deck (desktop mode)
`sudo apt install libsdl2-dev cmake build-essential` (Pop!_OS/Ubuntu), then in `port`:
`cmake -B build && cmake --build build -j` and `./build/liberty -d ~/games/alien-carnage`.

## Options
- `-d <folder>` game folder (default: the executable's folder if the game is there, else the
  current folder)
- `--original` / `--enhanced` override the `mode` setting for this run
- `--demo` play the demo recording for the mission in HARRY.CFG
- `--mission M --zone Z` start at mission 1-4, zone 1-5 (zone 5 = boss)
- `--fullscreen`, `--scale N` (window size), `--nocorrect` (square pixels instead of 4:3)
- Alt+Enter toggles fullscreen.

The runner plays the whole game as CARNAGE.EXE did (start-up, logos, intro, menu, ...).
`--mission`/`--zone`/`--demo` start the in-game module directly instead.

## Settings file
`harryport.ini` in the game folder (created with comments on the first run) holds the port's
own settings; HARRY.CFG keeps the game's DOS setup.  `mode = original` plays the DOS game
exactly; `mode = enhanced` switches on the port's improvements.  `audio` (original / enhanced
/ auto): the Sound Blaster's own 8-bit mixing at 16 or 8 kHz, or the same music and effects
mixed at full quality.  `fullscreen`, `scale` (auto = the largest whole multiple that fits),
`aspect` (4:3 / square) set the window; `filter` (sharp / nearest / smooth), `integer` (whole
multiples only) and `vsync` the picture.  `framerate = high` draws in-between pictures at the
display's rate (the game still steps 27 times a second); `runahead = 1` shows each step one
frame early.  `text_screens` (show / skip) and `fades` (original / clean) too.  `widescreen` (off / fill /
16:9 / 16:10 / 21:9 ...) widens the play area; `hud` (on / off / overlay).  framerate, runahead,
text_screens, fades and audio default to `auto` = follow `mode`.  An older file
gets the new settings added on start.

Test switches: HH_OUTSHOT=n (window image at frame n), HH_IPCHECK=1 (each in-between redraw
at alpha 1 must equal the real frame and leave memory untouched), HH_RACHECK=1 (each
predicted frame must equal the real one when no key changed), HH_IPTRACE=1, HH_MOTION=1
(camera position actually shown at each present), HH_FAKEVSYNC=hz (presents wait like vsync).

## Automatic builds on GitHub (Actions)
`.github/workflows/build.yml` builds Windows and Linux versions on GitHub's machines whenever
you push.  The folder that contains `CMakeLists.txt` must be the root of the repository.
1. Push your commits with GitHub Desktop as usual.
2. On github.com open the repository, then the **Actions** tab: a "build" run appears.  Click
   it; when both jobs are green, the builds are under **Artifacts** at the bottom
   (`liberty-windows-x64.zip`, `liberty-linux-x64.tar.gz`; each downloads as that one archive).
3. To publish a release: in GitHub Desktop open **History**, right-click the commit, choose
   **Create Tag...**, name it like `v0.1.0`, then **Push origin** (it pushes the tag too).
   The run for that tag attaches both builds to a new Release on the repository's
   **Releases** page, where you can edit the release notes.
Players copy the archive's contents into their Alien Carnage folder (see README-PLAYERS.txt).

## Tests (Linux, Python 3 + unicorn + capstone)
`port/tests/run_all.sh` runs every differential test against the original under the bundled
emulator harness; `port/tests/run_e2e.sh` runs the long end-to-end checks.

## Exporting the art
`python tools/extract_art.py <game folder> <output folder>` (Python 3 with Pillow:
`pip install pillow`) writes the game's pictures, tile sets, whole levels, sprites, icons, fonts
and animations as PNG (indexed, with the game's palettes).  `--sprite-palettes` draws the sprites
once per mission palette; `--raw` also unpacks every file in the banks.

## Liberty's own art (new menus, widescreen pictures, branding)
Built into the executable: `assets/liberty/` holds the finished files (the menu font, the main
menu, both brands' pictures, the widened screens, the instruction pages' see-through pictures)
and the build turns them into C data (`embed.cmake`, at build time; nothing to install).  A
`liberty/` folder beside the game, if there is one, is read first, so art can be tried without
rebuilding.  `assets/art/` holds Paul's source art.  To remake the files after editing it:
`python tools/liberty_assets.py assets/art <game folder>` (it needs the game's own files for the
originals' palettes and the font layout), then copy <game folder>/liberty/ over assets/liberty/
and rebuild.
