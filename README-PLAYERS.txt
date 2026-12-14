Liberty - a native port of Halloween Harry / Alien Carnage
==========================================================

This is an engine only: it contains no game data.  You need the Alien Carnage freeware
release (the folder with HARRY5.-0, HARRY.-0, MAPS.-0, SFX.-0, HARRY.HSB, ALIEN.ICO ...).

1. Copy everything from this archive into that game folder.
2. Run liberty (liberty.exe on Windows).

The game folder can also be given on the command line:  liberty -d <folder>

Options: --fullscreen, --scale N (window size), --nocorrect (square pixels instead of 4:3),
         --mission M --zone Z (start a level directly), --demo.
Alt+Enter toggles fullscreen.  Game controllers are supported:
  in play   d-pad / stick move, A fire (Yes in questions), B thrust (No), X next weapon,
            LT / RT look up / down, LB / RB quicksave / quickload, Back = Esc (quit question),
            Start = Game Options
            (Game Options > Controller and > Keyboard change the buttons and keys, also during play)
  in menus  d-pad move, A / X / Y / Start choose, B / Back go back, shoulders turn pages
In play, F3 opens Game Options from the keyboard; P still pauses.
Quicksave / quickload: F5 / F9 in play (bindable on the Keyboard and Controller pages; one
quicksave, kept in quick.sav, loads only in the mission and zone it was made in).
Writing a name with a controller: Up / Down change the letter, Right adds one, Left or B
deletes, A finishes, Back cancels.

Settings: harryport.ini in the game folder (made on the first run, with notes on every
setting).  mode = original plays exactly like the DOS game; mode = enhanced turns on the
improvements: full-quality sound mixing with sound effects that no longer cut each other off,
smooth motion at your display's refresh rate (framerate = high, 60 or original), and
run-ahead (less input delay), no DOS text screens at start and exit, clean fade-ins on the
logo screens (fades = clean), and widescreen (widescreen = fill / 16:9 / off; hud = on / off /
overlay).  Picture options: filter = sharp / nearest / smooth, integer,
scale, aspect, vsync.
Sound: choose Sound Blaster in the game's setup screen for music and digital effects
(PC speaker effects otherwise).

Game Options (new menus): Up/Down choose, Left/Right or Enter change, PgUp/PgDn (or the
shoulder buttons) turn the page, Esc saves and leaves.  Changes take effect at once
(Window sets the window size as a multiple of the picture, or fullscreen).
Branding: Alien Carnage or Halloween Harry title art (branding = carnage / halloween).
Liberty starts in Enhanced mode (mode = original in harryport.ini for the DOS game exactly).

Decaf Mode: press F12 while playing (or set decaf = 1 in harryport.ini) for gentler movement:
smaller steps, a short tap moves one step, slower running, the jetpack keeps your momentum and
letting go of it eases into the fall.  The decaf_* settings tune it.
