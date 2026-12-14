# Halloween Harry / Alien Carnage decompilation notes

Version: freeware "Alien Carnage" (ver acs 1.0, May 2007 release incl. DOSBox-team patch).
Status marks: [V] verified by test, [D] from docs (ModdingWiki), [R] read from code, not yet tested, [?] guess.

## 1. Files and hashes
| File | Size | SHA1 | Role |
|---|---|---|---|
| CARNAGE.EXE | 9968 | c32b4439e27a792db2a2302bcee9b4ee3f60592d | TP7 launcher / scene sequencer |
| HARRY0.-0 | 24000 | c11ee4cea42ffc531666ce56c544a99cce23a245 | setup (keys, joystick, sound) |
| HARRY1.-0 | 17680 | 4639f8306a9444aa6fe7a80e8d0bf83d78edefca | startup checks + banner/settings |
| HARRY2.-0 | 32896 | 22a25953193aa13fd88dbb61b0bd2218d2813fca | Continue screen |
| HARRY3.-0 | 37680 | 605539b00176463a04d3f9a1f09c840c0e1989b3 | end-of-mission dialogue |
| HARRY4.-0 | 29312 | a206173f433c320676e9155b2af1ecce80f2bb9c | ? (boom3.4bt, clear.mod) |
| HARRY5.-0 | 110272 | d1f8afe6bb9c137a048d9fd519c1dcaec4347b4f | GAME ENGINE |
| HARRY7.-0 | 18096 | 23fa8fab71cab78b658ff47b7de0c71ddb9c3df9 | high score table |
| HARRY8.-0 | 36320 | 3aa725fe94d6271d8eb4f5ce349ef1a61f03c748 | game over / name entry |
| HARRY9.-0 | 40592 | 638311d2dfd75f504990676b56d2198cc790d4af | main menu, help, ordering |
| HARRY10.-0 | 33488 | b8b837376cc8e0e8b8b4326370918742de99d26f | end-of-level elevator tally |
| HARRY11.-0 | 28064 | 1b6634be64f97ad909428a72057b12f047a3589f | mission / difficulty select |
| HARRY13.-0 | 30560 | 5f58faf222b71fe69b70da4a731de6e0a02c10e0 | logos (Apogee, SubZero, IBI) |
| HARRY14.-0 | 37776 | 62e2c4d6... see sha1sum | intro cutscene |
| HARRY15.-0 | 33184 | 1523c6a12ebcc70ff77a1d58878df1a2e4664faa | credits |
| HARRY99.-0 | 22896 | f341f8e18901a9d6dbcd7bd57f8cfa2d29bff7a9 | ending |
| HARRY.-0 | 1977013 | 2ba04ff4cec3ae3a6e8a0debcac036780807c940 | BNK archive, 88 files |
| MAPS.-0 | 115023 | 16b375efbe0c8aefe1c1cefa4875d4b1591d0944 | BNK, 20 GMF maps |
| INTRO.-0 | 292702 | 75a4c0464f37f7c4144ce9566e5808587a4b70d6 | BNK, intro assets |
| ORDER.-0 | 19813 | 192eb81f89e6640ae73e3971d9842188525c4072 | BNK, help/order text |
| SFX.-0 | 26540 | 685db53c00f4dec0dd3cf89862c54c1295f117ed | BNK, 23 .4BT samples |
| HARRY.HSB | 462848 | 1394c57f96ce9a3cd630bc58bd737d0006c39a30 | 467 sprites |
| DT.1-4 | | | demo input recordings [?] |
| REGEND.SCR | 4000 | | 80x25 text screen shown on exit |
harry6.-0 and harry12.-0 are referenced by CARNAGE (menu exit codes 4 and 5) but not shipped.

## 2. Archives (BNK) [V]
Entry: `"\x04-ID-"`, len byte, name[12], u32 packed, u32 unpacked, data. All entries compressed with
PKWARE DCL implode; port/src/dcl.c decompresses all 172 entries to exact sizes. Game also writes
temp files ".$$$" while extracting (seen in emulator) [R].

## 3. Asset formats
- PCX 320x200x8 + palette [V]. ICO/BBK/JFT: (u16 w, u16 h, w*h bytes)* [V].
- CHR: 255 tiles 16x16 raw [V]; tile byte 255 = empty [V].
- HSB: (u8 a, u8 b, u16 c, u16 w, u16 h, data)*, 467 sprites [V decode]; a/b/c meaning TODO.
- GMF: header 0x11"SubZero Game File", u32 0, u16 startX, u16 startY (tiles), u16, u8 flags (bg mode),
  pal[768] (6-bit), tileflags[256], unk[10], u16 nActors, actors[n*128], u16 w, u16 h, bg[w*h], fg[w*h] [V].
  unk10 bytes per mission: M1 "57 50", M2 "53 50", M3 zero, M4 "57 50 5f 5a"/"57 50 5f 58".
  M4Z1-3 have nonzero u32 at +18 and u16 at +26.
- DLG, INS: text scripts [D].
- TOP: 5 x (len, name[10], u32 score, u8 level, u32 ?) = 100 bytes [D].

## 4. Executables [V]
All modules: Turbo Pascal 7 ("Portions Copyright (c) 1983,92 Borland"), real mode, {$G+} (enter/leave,
push imm), {$R+} in places (range-check calls), 386-aware LongMul/LongDiv in System.
Each module = main program at seg 0000, units, System last, DGROUP after.
Modules pass state through files: HARRY.CFG (53 bytes), HARRY.TOP (100 bytes), harry.$$$ (resume
state) and the DOS exit code.

### 4.1 CARNAGE.EXE flow (s0000_07a6) [R]
1. Read CFG/TOP; if missing create defaults (keys 4B 4D 48 50 38 1D; hiscores ROBERT 50/1.5, STEVEN 40/1.4,
   TONY 30/1.3, JOHN 20/1.2, DARREN 10/1.1), set "first run" flag.
2. Param flags: SLOWPAL, DEMOONLY, SHWR (shareware mode), SKIP, /C.
3. run harry1 (args passed through). If first run or /C: harry0 -RUN (setup).
4. Unless SKIP: harry13 (logos), harry14 -RUN (intro, s0000_01fe), s0000_028b (harry15 / seb7.mod).
5. Loop: harry9 (menu) -> exit code: 0/1 s0000_03f7(n) (play), 2 harry0, 3 harry7, 4 harry6, 5 harry12,
   6 quit (text mode, REGEND.SCR / SHWREND.scr), 100 s0000_028b.
Exec helper s0000_011e appends " -RUN" (or " -RUN SHWR"); exit code 0xFF/0xFE = abort.

### 4.2 HARRY.CFG (53 bytes; HARRY5 loads it at DS:F718) [R]
+0x03 f71b ? (default 1, sound related), +0x09 f721 SVGA paging (0 Tseng, 1 Trident, 2 off),
+0x0A f722 =100, +0x10 f728 word =20, +0x12 f72a =2, +0x13 f72b mission (1-4), +0x14 f72c zone (1-5),
+0x1D =2, +0x28 =1, +0x2A..+0x2F key scancodes L R U D fire thrust, +0x33 f74b turbo, +0x34 f74c.
f74d = set to 1 if CFG read failed.

### 4.3 HARRY5 unit map (segments in unrelocated image) [R]
| seg | size | role |
|---|---|---|
| 0000 | 4610 | main program: session (s0000_4345), frame (s0000_230d), HUD, shop, save/load, demo |
| 0461 | 20 | tiny unit (init only) |
| 0463 | be80 | engine: actors (dispatcher s0463_b1aa), physics, collisions, rendering helpers |
| 104b | 1c0 | input (keyboard/joystick abstraction) |
| 1067 | 4b0 | mouse (INT 33h) |
| 10b2 | 150 | joystick (port 201h) |
| 10c7 | 310 | palette, init (harry1.jft) |
| 10f8 | 2450 | graphics: off-screen buffers (2x64K at f2e2/f2e6), frames (harry.hsb), icons, fonts, PCX, VGA |
| 133d | b10 | Sound Blaster digital (22Eh) + Real48 math |
| 13ee | 9c0 | 4MD music player |
| 148a | f0 | DMA controller |
| 1499 | 30 | PIT programming |
| 149c | 150 | CFG/TOP load (s149c_0014) |
| 14b1 | 170 | keyboard ISR (port 60h) |
| 14c8 | 140 | ? (called after bank reads) |
| 14dc | 1730 | bank file access (harry.-0 / maps.-0 ...), PKWARE DCL explode |
| 164f | 180 | error message box |
| 1667 | 620 | TP Crt |
| 16c9 | 90 | DOS memory helpers? |
| 16d2 | 1630 | TP System |
DGROUP = 1835. Unit groups shared with other modules: see work/units.txt (fuzzy mnemonic matching).

### 4.4 HARRY5 main flow [R]
- main: unit inits, s0000_4493: if ParamStr(1)='*DEMOSAVE*' create DT file; if [fec] (demo playback) load from
  harry.$$$ (BlockRead whole file into DS:1C2E); s0000_4455 loads harry.hsb, font-d.fnt, alien.ICO, sfx.
- session s0000_4345: s0000_32a8 load map (maps.-0 MxZy.gmf + missionN.chr), start music
  zone-Na/b/c.4md (13ee_04af), SB init, s0000_2e00 mission start screen (mission%d.pcx, wait key),
  loop { s0000_230d (tick); s0463_b1aa (actors); if turbo [f74b]: again; s0000_3e7a; s0000_408c; ... }
  until [1c23].
- Actors: DS:3BCE + i*128 (i from 1), type byte at +0; dispatcher calls generic behaviours with params
  (s0463_10ec walker with 11 args, s0463_1e45 with 4 args, ...).
- Video: mode 13h, renders into RAM buffers then copies; [f2d8] SVGA bank select, [f2dc] CRTC start.

## 5. System RTL (TP7) names
See port/tools/names_h5.txt.

## 6. Emulator harness (port/tools/pcemu.py) [V]
Unicorn-based DOS PC: MZ loader + PSP/env, INT 21h subset incl. EXEC/exit codes, INT 10h/16h/1Ah/33h,
PIT IRQ0 at programmed rate, keyboard IRQ1 via port 60h, mode 13h + DAC, 3DAh by virtual time.
Runs CARNAGE.EXE -> harry1 -> harry13 -> harry14 unmodified, and HARRY5 directly ( -RUN) into gameplay.
Lessons:
- Unicorn keeps stale translated blocks after uc.mem_write over old code: call ctl_flush_tb() after
  loading a program (EXEC reuses memory). Symptom looked like "IP in the middle of an instruction".
- Default INT 9 stub must send EOI or the PIC blocks IRQ0 (Crt init waits for BIOS tick change).
- The environment block must be allocated before the program (maxalloc FFFF takes all memory).
- Hooks added mid-run miss already-translated blocks unless ctl_flush_tb() is called.

## 7. Port architecture (port/src) [V]
- Real-mode memory model: `uint8_t MEM[1MB+64K]`, DGROUP at segment DSEG; heap blocks in MEM too.
  Named DS variables are macros over B()/W()/I()/DW() (h5vars.h). Far pointers resolve with FP().
  This keeps the resume file (raw DS dump) and all heap pointers identical to the original.
- TP7 heap manager ported exactly (sys.c tp_getmem/tp_freemem/tp_maxavail): identical pointers,
  so the on-demand sprite cache (incl. round-robin eviction) matches byte for byte.
- Platform effects via hooks (NULL in tests): e_sample_hook (SB samples), e_dac_hook/g_dac_hook,
  g_vsync_hook, kb_emergency_exit_hook, tp_runerror_hook.
- Unit files: engine.c (seg 0463), game.c (seg 0000), gfx.c (10f8), input.c (14b1/104b), sys.c
  (System RTL), files.c (data files), dcl.c (archives), vf.c (bank unit 14DC: entries are exploded
  into memory instead of the original's PARRY.$$$ temp file; DS:F9BA eof / F9DA size / FF28 kept),
  tpreal.c (TP 6-byte Real mul/div/round transcribed from the RTL: HUD bars round like the original),
  audio.c (4-channel Paula-style mixer + ProTracker replayer; see 7.2), h5boot.c (start-up image),
  sdl_main.c (SDL2 platform), testsupport.c (e2e test only).
- Blocking UI (Y/N prompts, "Ready", pause, save menu, help) keeps the original busy-wait loops;
  each spin calls tp_idle() (platform: pump events, run due timer ticks, present).  Crt ReadKey /
  KeyPressed / Delay, Halt, screen on/off, DAC, sound and music are hooks.
- DAC shadow g_dac[768] (gfx.c): every palette write goes through it; INT 10h/101Bh grey-scale
  (monochrome CFG option) and the read-back are served from it.

### 7.1 Start-up (h5boot.c) and platform (sdl_main.c)
- h5_boot(): the user's HARRY5.-0 image is relocated to load segment 0114h in MEM exactly like the
  reference runs (DGROUP 1949h), heap HeapOrg = HeapPtr = FreeList = 2D3C:0000, HeapEnd = A000:0.
  No game data is compiled in: tables/typed constants come from the user's own executable.
- m_main() (s0000_45aa) runs the module; Halt -> longjmp back to main() with the exit code.
- Timer ISR (e_timer_tick) runs at 1193182/21845 Hz = 54.6 Hz from real time inside idle/delay;
  the 27 Hz frame rate follows from the original's wait for 2 ticks.  Presentation at most 70 Hz.
- Keyboard: SDL scancodes -> PC set-1 (E0 prefix for extended keys) into kb_isr; key repeat is
  passed on as typematic make codes (the game counts them).  While the game hands INT 9 back to
  the BIOS (prompts) a BIOS key queue serves ReadKey.
- Controller: d-pad/left stick -> the CFG direction keys, A fire (Y in prompts), B thrust (N),
  X next weapon, Y Enter, Start Esc, Back pause, shoulders look up/down.  Joystick (port 201h)
  reports "absent".
- Aspect: 320x200 shown at 4:3 (320x240 logical) unless --nocorrect; Alt+Enter fullscreen.
- Automation: HH_FRAMES, HH_SHOT (PPM screenshots), HH_KEYS ("frame:+sc", "@ms:+sc").

### 7.2 Sound (from unit 133D/13EE reading)
- Music .4MD = plain ProTracker "M.K." MOD (song name still "sewer1.mod" etc.); music names in the
  table at DS:000A + 13*i end in ".mod", 13ee_04af swaps the extension for "4md".  Only with SB
  (CFG device 2 = 16384 Hz mixing, 3 = 8192 Hz).
- Effects .4BT: 4-bit samples, two per byte, high nibble first, XOR 80h -> signed.  s133d_0436
  starts one on mixer channel 2 or 3 (the e_sound channel argument), so effects interrupt the
  music on those channels; pitch argument -12..+12 indexes the Amiga period table at DS:0FE4
  (C-2 = 428 at offset 0).  "Music off" (M) mutes channels 0 and 1 only.  DS:F610 = music volume
  (faded to 0 by the screen wipe).
- sbmix.c is a transcription of 133D/13EE (tests/t_sbmix.py: every song, random effects, mutes
  and volume changes, compared byte for byte with the original's DMA blocks).  Findings:
  - .4MD samples are 4-bit too (n & F0h, n << 4), optionally halved (HARRY5, HARRY9, HARRY14);
    periods become note numbers -12..23 by exact lookup (finetuned periods: no note).
  - Rate 1e6 / (1e6 / 16384) = 16393 Hz (CFG 2) or 8196 Hz (3); block Round(rate / 50) = 328 /
    164 samples, one replayer tick per block; 8.8 steps, the fraction restarting each block.
  - Effects implemented: 1, 2, 3 (a note with an instrument still retriggers), 5 (porta part +
    volume slide), A, B, C (no clamp), D (ignores the row), F (any value is the speed).
  - Mixing: (sample * (vol * F610 >> 8)) >> 8 per channel, 8-bit wrapping sum; F610 scales the
    effects too.  Muted channel 0 writes silence and drops its sample; a muted channel 1-3 is
    skipped but gets the previous channel's offset/end (BX/AX) stored: unmuted later, it plays
    its own sample from someone else's position (can read past it, even into the DMA buffer).
  - Effects (.4BT) play 16 bytes past their data (heap memory; the port: silence) and the last
    byte keeps its XOR-less value.
  - Original output: the 8-bit stream linearly resampled; Enhanced: same replayer, mixed at the
    device rate with interpolation (sb_hq).
- PC speaker (CFG 0): e_speaker_tick -> Crt Sound (1234DDh / Hz) -> a square wave in sbmix.c.
  The front-end programs' speaker sequencer and sound script (timer unit) are dead code: no
  module starts them (script count 0 in the data segment, no caller of the play routine).

## 8. Differential testing (port/tools/h5test.py, port/tests/) [V]
- Snapshot: HARRY5 run under pcemu to gameplay frame N (entry of s0000_230d), whole 1 MB saved.
- Orig.call(seg, off, args): TP-style far call from the snapshot, IF=0, stack anchored at snapshot SP.
- Port: libh5.so via ctypes, MEM/DSEG shared; compare all conventional memory except the stack.
- Loader tests compare only the loaders' outputs where the original's temp files, TP FileRec
  handles and freed scratch memory differ by design (actor_common: bank-unit privates and FileRec
  variables excluded; memory above HeapPtr and slack of paragraph allocations not compared).
- End to end (t_e2e.py): HARRY5 runs in demo mode in the emulator; at every pass of the session
  loop (0000:43E4) the whole memory is taken, and the port's loop body (testsupport.c
  ts_session_step) must turn frame k into frame k+1 given the same number of timer interrupts
  (placed before/after the tick reset as in the original).  All four demos run to their end
  bit-exact (655 + 780 + 1166 + 859 frames).  t_e2e_play.py does the same with random keyboard
  play (deaths, respawns, game over included); frames with more than 4 interrupts (fades, the
  level intro) are resynchronised instead of compared.  Long runs: run_e2e.sh.
- run_all.sh runs every test file.  Harness bugs found: stack drift between calls (fixed by anchoring),
  3DAh retrace must toggle per read inside a single call (fast_retrace).

## 9. Original quirks found (all reproduced in Original mode)
| Quirk | Where | Note |
|---|---|---|
| Word access at seg:FFFF writes byte at seg*16+10000h | tile blitters (negative y) | overruns 1 byte into the next heap block (DOSBox does the same) |
| Empty Pascal string drawn as 65536 chars | g_text (s10f8_21d2) | do-while on CX |
| Sprite width 1 draws 65536 words per row | g_sprite (s10f8_1983) | do-while on CX; 1x1 frames presumably never drawn |
| No horizontal sprite clipping | g_sprite | overflow lands in the 120-px right margin of the 408-wide buffer |
| Input mapping reads the previous poll's key snapshot | in_poll (s104b_000d) | one extra frame of input latency |
| Key table holds counters, not flags (typematic increments) | kb_isr | |
| Jetpack moves sideways 1 px per step for max(|dx|,|dy|) steps | m_state_jet | fast climb = fast drift |
| Frame logic at 27 Hz: 54 Hz PIT, wait for 2 ticks, no catch-up | s0000_3e7a | turbo = 2 logic ticks per render |
| Type 46h init clears an old companion only if it sits in the last slot (6Eh) | e_boss_46 | loop tests a fixed address |
| Several kill sequences re-read +2Ch after spawning the explosion into the freed slot | e3f_kill_ts | score bonus can come from the new record (0) |
| Type 3Bh/49h: a hit with health > 0 never sets the invulnerability timer | e_boss_spit/e_boss_throw | player can be hit every frame |
| Type 3Fh/40h-42h/44h/4Eh-52h contact damage ignores `dying`/invulnerability | various | |
| Camera adds DS:0002 to cam_y when cam_y+[2] > 0 (cam_y treated as unsigned) | m_camera | DS:0002 is 0 on all maps seen so far |
| SVGA builds double-buffer in two 64K banks (CFG F721 = 0 Tseng, 1 Trident); 2 = plain VGA | g_vga_bank/page | port presents one buffer |
| Radio message: an empty line in state 3 draws 65536 characters of whatever follows the string | m_hud_message | undefined (stack garbage), not compared |
| HSB descriptor words +09h/+0Bh are filled from an uninitialised local | g_load_frames | unused; port writes 0 |
| g_bigtext with x or y > 7FFFh: {$R+} range check -> runtime error 201 | g_bigtext | reproduced |
| Save menu: unused bytes after a slot name are stack garbage in slot.N | m_save_menu | port writes 0 |
| Help screen (F1) loads gover.pcx then helpscr.pcx (first one wasted) | m_help | reproduced |

## 10. Actor system (seg 0463) [R/V]
- Dispatcher s0463_b1aa = e_update_actors(): for actor_iter (DS:8156) = 1..110 call the handler
  by type (the switch in engine.c is the complete type table), then refresh +1Fh/+21h from the
  frame (skipped for 0Fh/31h/32h/38h; empty slots are refreshed too).  Second loop over shots
  1..25 for types 10h, 7, 8, 25h, 27h, 2Eh, 33h, 37h.
- Bosses: 3Ah (+3Bh spit), 3Dh (+3Eh bomb), 48h (+49h throw), 46h (+47h orbiting companion);
  each takes damage only on every 12th hit (5th for the first) and ends the level via DS:054D.
- Record fields: +0 type, +1 x, +3 y, +7 vx, +0Bh frame, +0Dh state, +10h mirror, +11h flash,
  +12h health (signed byte), +13h frame counter, +1Fh w, +21h h, +23h hidden, +24h timer,
  +26h flag, +28h init flag, +2Ah move divider / fall speed, +2Ch score value, +2Eh damage.
- Player: health 989Ch, invulnerability 9898h, score 98A6h (longint), fuel 98A4h, lives 0553h,
  difficulty 055Ch (signed: <0 easy, >0 hard).
- Collision: frame bbox bytes (+0Dh..+10h of the frame descriptor), unsigned comparisons.

## 13. Front-end programs (fe.c + harryN.c) [V]
Each program is booted from its own image (fe_boot, load segment 0114h) with a per-program
`fe_module` layout (DGROUP, System vars, unit variables, timer-ISR fields); the shared units are
the HARRY5 ports (g_*, vf_*, in_poll, m_load_cfg / m_save_cfg) driven through `U`, plus fe.c
helpers (fades, music, boxes, masked blit, BBK loader, Val, SFX hooks).  modules.c dispatches by
file name (FE_PROGS table); unported names fall back to stand-ins.

Test: tests/t_fe.py runs the original in the emulator and the port through mod_exec and compares
the sequence of distinct visible states (VRAM page 0 + DAC + text buffer).  Sample points: CRT
Delay entry, the heads of the key-polling busy loops (FE_WAIT_WHILE / FE_POINT in the port),
every retrace start (the emulator gives one retrace per frame) and every full-palette upload.
Keys are written straight into the key table / snapshot / keys-held / last-scan (or the BIOS
buffer) at a state index, n states after the previous key (rtap), or once the screen has been
still for 200 samples (taps / bk(-1,..)).  TS_DUMP=dir dumps every state; tools/fe_dump.py
compares two.  Exit code and HARRY.CFG / HARRY.TOP must match too.

| Program | Port | Notes |
|---|---|---|
| HARRY0 setup | harry0.c | BIOS keys; joystick always "not detected"; BLASTER from h0_blaster_hook (none) |
| HARRY1 start-up | harry1.c | text mode; INFO; SB via fe_sb_probe_hook; quirk: INFO with SB port 0 hangs in the original (port stops) |
| HARRY2 continue | harry2.c | |
| HARRY7 hi-score (old) | oldbank.c | old bank unit (separate FAT file): always "FAT missing", exit FFh; unreachable |
| HARRY9 menu | harry9.c | help (ORDER.-0 scripts), hi-scores, adverts, restore; ReadLn keeps the LF of LF-only lines |
| HARRY10 elevator | harry10.c | for-downto counters run count+1 times; score shown as its low 16 bits |
| HARRY11 new game | harry11.c | the 65535-pass busy count after a move is skipped (no visible effect) |
| HARRY13 logos | harry13.c | |
| HARRY99 tease (old) | oldbank.c | as HARRY7; never run by CARNAGE |
| HARRY3 briefings | harry3.c + dlg.c | dialogue player shared with HARRY14 (DS-address table `dlg_cfg`); 200 lines of 160 chars; RandSeed 1000 |
| HARRY4 mission end | harry4.c | ROB animation; random boom flash, CRTC start 0F0h shake (M1-3) — the CRTC start is part of the observed state |
| HARRY8 game over | harry8.c | name entry, table; zoomed blit with row skew |
| HARRY14 intro | harry14.c + dlg.c | INTRO.-0; 70 lines of 122 chars; 286 code; holding space skips the frame waits |
| HARRY15 credits | harry15.c | music file = ParamStr(1); credits unroll one buffer row per ms (loop bound is the width, sic) |

Dialogue script (HARRY3/14, dlg.c): first char = command (S picture, C pcx at x y, A ROB, -/* Diane,
+/ Harry, } king, = caption, Pn wait, In face, L talk, ' comment); every line loses its last char
(the ';'), lines longer than the block size lose a real character instead.  Mouth pictures per
letter from tables at DS:0002 / DS:001C; Random(30)==0 blinks (eye table DS:002D).  Waits are
ms/10 retraces; a held space skips them (fast-forward).
Emulator: a BIOS keyboard poll on an empty buffer ends the time slice (idle_stop) and is sampled
at most once per emulated ms — otherwise HARRY0's ReadKey loops took hours.

Quirks: HARRY9's advert "page shown" variable starts uninitialised and holds 1 in the reference runs, so
choosing Ordering Info leaves the menu on screen until a key (port: the same); menu box
timing depends on CPU speed vs retrace length (port: one step per frame).

## 11. Progress log
- Ported+tested: engine leaves (spawn, solid/tile, touches, walk, on-screen, draw passes, sound),
  gfx (tiles, layers, present, frame cache, sprite, icon, text, rects, palette, fade), input, heap,
  player states 0,7,0Ah,0Bh,0Ch,0Fh,10h,11h, conveyors, weapon cycling/fire, collision helpers,
  message box/line, generic enemies 10ec (walker), 1e45 (brute), 1999 (static), handlers 0Ah,
  17h, 18h, shot 07h, Bresenham helpers.
- Also ported: handlers 11h, 14h, 1Bh, 1Dh, 1Eh, 23h, 24h, 28h, 29h, 2Ah, 2Bh, 2Ch, 2Dh, 2Fh,
  31h, 32h, 4Bh; shots 10h, 2Eh, 33h, 37h.  Coverage: 9,240 / 35,315 HARRY5 instructions (26%,
  excluding TP System/Crt); 79 test groups, 18,534 differential cases, 0 failures.
- Original undefined behaviour: s0463_1cc3 reads two uninitialised locals (stack garbage from the
  previous handler at the same depth); modelled as persistent statics e_1cc3_prev_dx/dy.
- Quirk: type 31h shootable trigger subtracts the shot's slot number instead of its damage.
- Milestone 2 (2026-11-23): ALL actor/shot handlers and the dispatcher b1aa ported; player tick
  s0000_230d with camera, shop (15h), lift (16h) and death states 12h-14h; m_exit (s0000_0000,
  CFG/TOP save + halt hook).  Coverage 21,945 / 34,857 HARRY5 instructions (63%; tools/coverage.py),
  ~130 test groups, ~34,000 differential cases, 0 failures.  Dispatcher test drops random actors of
  every type into the gameplay snapshot and compares a whole logic pass.
- Milestone 3 (2026-11-27): HARRY5 complete and running natively.  Render frame, in-game keys,
  HUD (with TP Real rounding), radio messages, radar, level intro, map loader (all 20 maps),
  session, demo record/playback, pause/quit, save menu, help, timer ISR + palette cycling, all
  loaders on an in-memory bank layer, module start-up.  77% of HARRY5 instructions ported; the
  rest is the SB/music drivers, mouse, Crt and RTL internals that the platform replaces.
  End-to-end lockstep over all demos and random play: bit-exact.  SDL2 runner (sdl_main.c) with
  audio (MOD replayer + effects), keyboard and controller; CMake build.
- Milestone 4 (2026-11-28): CARNAGE and every front-end program ported (HARRY0-4, 7-11, 13-15,
  99; section 13).  One executable runs the whole chain: start-up, logos, intro, menu, help,
  high scores, restore, setup, difficulty / mission choice, briefings, the game, elevator tally,
  continue, game over / name entry, mission-end animations, credits.  tests/t_fe.py: 50 scenarios
  comparing every distinct screen state (VRAM + DAC + text + CRTC start) with the original under
  the emulator, plus exit codes and HARRY.CFG / HARRY.TOP: all identical.  HARRY5 suite unchanged.
- Phase 1 of Enhanced (2026-11-28): exact Sound Blaster driver (sbmix.c, t_sbmix.py 20/20) and
  PC speaker; snd.c glue for HARRY5 and the front end (fixes: .4MD 4-bit samples, halving, the
  in-game M (music on/off) key worked the wrong way round); harryport.ini settings (mode original /
  enhanced, audio, window) with --original / --enhanced; game folder = the executable's folder
  when the game is there; GitHub Actions (Windows via vcpkg, Linux with bundled libSDL2,
  releases on v* tags); README-PLAYERS.txt.
- 2026-11-28 fix (Paul): the mission screen was skipped (mission 1 always) in the real build:
  the Enter that chose the difficulty was still down when the instant MISSIONS.PCX load
  finished; HARRY11 now waits once for that key to be let go (the original relied on its disk
  load time).  Same class as the refusal-screen tick wait.  The automated key scripts
  (HH_KEYS "@ms") now also run during frame waits.  The port is called "Liberty".
- Phase 2a (2026-11-28): output stage in sdl_main.c output(): per-monitor DPI awareness
  (Windows hint permonitorv2), scale = auto picks the largest whole multiple within 85% of the
  desktop's usable area, picture fitted to the window's real pixels (4:3 or square), filters
  sharp (nearest to the next whole multiple in a render target, then bilinear fit) / nearest /
  smooth, integer = 1 for whole multiples, vsync setting; an older harryport.ini gets the new
  keys appended (with their comments).  HH_OUTSHOT=n writes the window image at frame n.
- Phase 2b (2026-11-28) interp.c: m_frame_render's scene part is now m_draw_scene() and
  m_interp_hook(phase) is called before it (0), before the tick wait (1) and after it (2).  At
  1 a keyframe (camera, type/x/y of SHOT(0..19h) and ACT(1..6Eh)) is captured; while waiting
  the platform redraws the scene with camera and records lerped from the previous keyframe
  (records lerp only if the same type and moved < 48 px; camera < 64), layer scroll derived as
  m_camera does (BG keeps its & FFFEh), every +13h counter taken back by one (the scene pass
  adds 1), sprites whose frame isn't loaded skipped (g_noload) so the heap is untouched;
  DS and screen_buf0's segment (+1 byte) saved and restored around it, and g_dac.  Do NOT
  restore a whole-MEM snapshot taken at phase 1: the timer ISR runs during the wait (it
  advanced 0EC4h and was lost -> endless wait).  HH_IPCHECK: alpha 1 == real frame and MEM
  unchanged, 0 differences over the demo.
- Phase 2c (2026-11-28) runahead.c: from the wait, m_spec_frame() (game.c) runs the rest of the
  wait (e_timer_tick until 0EC4h >= 2), the tail of m_frame_render, the m_session loop bottom
  and top and the next m_frame_render up to its phase-1 hook, which longjmps back with the
  predicted frame (VRAM view, DAC, keyframe, and RA_SUBS+1 in-between play areas from frame n
  to n+1); then whole MEM, g_dac, g_crtc_start and the engine's C globals (e_1cc3_prev_dx/dy,
  e_4965_cx) are restored.  All platform hooks are swapped for "stop" stand-ins (idle, delay,
  readkey, halt, kb_bios, ...), speaker hook off, snd_hold makes the snd_* glue do nothing.
  Re-predicted when a key changes (key_event -> ra_input_changed).  Off while recording a demo.
  HH_RACHECK: predicted == real frame n+1 for every frame of the demo and of a scripted play
  run (with re-predictions).  Demo outcome unchanged (playfield shots identical; HUD score
  digits differ between any two runs, pre-existing timing dependence).  m_spec_frame must be
  kept in step with m_frame_render/m_session.
- 2026-11-28 fix (Paul, Steam Deck): moving things juddered with framerate high.  Two causes,
  both in sdl_main.c: (1) frame_sync still presented the plain frame, which with run-ahead is
  one step BEHIND the in-between pictures just shown (every frame stepped back ~4 px, at 60 Hz
  every other refresh); now skipped when interpolation or run-ahead is on.  (2) alpha was timed
  from when the wait-ending tick was noticed, which a vsync-blocked present delays by up to a
  refresh; now from when that tick was due (t_tick_due), i.e. the even 27 Hz timeline.
  Test tools: HH_MOTION=1 logs the camera x actually shown per present; HH_FAKEVSYNC=hz makes
  presents block like vsync on the dummy driver.  After: 60 and 90 Hz traces move evenly
  (3-4.5 px / 2.5-3 px per refresh), no reversals except the demo's own turn.
- 2026-11-28 playtest fixes (Paul):
  * SB effects silent in Enhanced: hq_mix detected sample starts by comparing positions around
    tick(), but sb_sfx (game thread) sets pos = 0 between mixer calls, so every effect after the
    first on a channel looked finished.  Now c[].trig counts starts (sb_sfx and row_tick) and
    hq_mix restarts hpos when it changes.  (Original path unaffected.)
  * Set-up screen "BLASTER not set" on choosing S: the port's DOS environment had no BLASTER;
    h0_blaster_hook now gives "A220 I7 D1 T3" (as DOSBox).
  * QUIT this game (Y/N) - N reopened it forever.  The ORIGINAL HAS THIS BUG (checked in the
    asm: s0000_42c1 sets 054Ch so the timer stops polling keys; the ticks counted meanwhile let
    the next frame skip its wait, so the key snapshot still has Esc down).  Fixed in BOTH modes
    (Paul's call; m_fix_prompts = 1 in sdl_main, 0 in libh5 tests): ask_done takes the snapshot the next poll would take.  Same for F10.
  * Parallax backdrop in in-between pictures: the game steps it 2 px at a time
    ((cam >> 2) & FFFEh), so derived from the in-between camera it still jumped at ~27 Hz.
    Between pictures it now follows the exact in-between camera / 4, floored with a -0.5 centring
    (HH_IPCHECK uses the exact game value so alpha 1 is still compared exactly).
  * text_screens = skip (Enhanced default): HARRY1's text title (h1_skip_title) and CARNAGE's
    end screen are skipped.
  * fades = clean (Enhanced default): INT 10h 1201h/1200h BL=36h (g_screen) turns video refresh
    off/on; the logo screens load the picture and fade it out while off, then fade in.  Real VGA
    shows black meanwhile; DOSBox ignores the call (hence the flash-dip-fade-in).  The port now
    shows black while off (screen_hook), and with clean fades a fade-out while the screen is
    off is instant (fe_clean_fades) so the fade-in starts at once.
  * Test aids: scripted keys (HH_KEYS) also feed the BIOS queue (prompts); HH_SNDTRACE,
    HH_NOSFX.
- The executable is now `liberty` (CMake target, CI artifacts liberty-windows-x64 /
  liberty-linux-x64).  Window title still "Halloween Harry" until the branding switch (Phase 5).
- Phase 3 (2026-11-28) wide.c: widescreen and HUD off.  The canvas is ws_w x 200 (320..640,
  the game's 320x200 screen centred); its play area is tiled from 288x144 windows drawn by the
  game's own scene pass (ip_draw_view: ip_draw_between with the camera, both layer scrolls and
  cam_x/cam_y moved by the window offset -- screen-space, so the parallax layer moves by the same
  offset, not /4).  g_layer_bounds: signed scroll, tiles outside a layer black (back) or none
  (front) -- the levels' layers are exactly the map size (e.g. 60x150 both).  The boss bar
  (m_draw_scene, zone 5) is suppressed in the windows (m_scene_no_boss_bar) and drawn once at the
  game's view position (m_boss_bar_end).  Overlays: screen pixels in the view that differ from
  screen_buf0 (notices, prompts) are copied on top; > half differing = not a play screen -> plain
  4:3.  Used only while m_in_session (set around the m_session loop, cleared by mod_exec) and
  W(054Ah) == the last keyframe.  Run-ahead renders RA_WSUBS+1 = 9 wide canvases per prediction.
  Settings: widescreen = auto (Enhanced: fill) | off | fill | a:b; hud = on | off | overlay.
  fill = from the window's shape (ws_update_width each present); width = 200 x 1.2 (tall
  pixels) x shape.  Window opens at the desktop's shape.  Actors only act near the game's own
  view (e_on_screen), so in the extra margins they stand still until closer (known, accepted).
  Cost: ~0.08 ms per 288x144 window (debug build).  Demo unchanged; RACHECK/IPCHECK clean.
  HH_OUTSHOTMS=ms: window image at that wall time.
- 2026-11-28 widescreen fix (Paul: actors popping in at the old 4:3 edge, then staying):
  the redraws run with g_noload (never touch the game's heap), which skipped sprite frames not
  in the game's frame cache -- and a frame is only cached once the game itself drew it, i.e.
  once the actor had been in the 4:3 view.  g_sprite now draws such frames from the port's own
  copy (own_frame: read from HARRY.HSB once, keyed by frame and file offset; sprite_own is the
  same loop on a plain pointer).  HH_OWNFRAMES=1 forces that path: IPCHECK identical over the
  demo.  (Hidden-until-set-up actors -- +23h set, state 0 -- were checked too: none occur in
  the margins in practice, so nothing is done for them.)  e_update_actors is split into
  e_update_actor (one step) -- unused for now.
- tools/extract_art.py (Python + Pillow only, own DCL explode): banks, PCX/PCC/ADVERT, palettes,
  mission tile sets, each level whole (back / front / both / with actors), HSB frames, icons
  (ICO/BBK), fonts (FNT 8x8 from ' ', JFT), ROB animations frame by frame.  Front tiles: masked
  (the game's "opaque" table BA12h is just "no zero pixel"), FDh-FFh skipped.
- Paul's "dots" (M2Z1, red/white single pixels on the wall in rows, 16 px apart): not
  reproduced; not in the level art (BG 127 / FG tiles checked), not palette cycling (80..83
  greys), not the radar.  Waiting for details.
- HH_TELEPORT=frame,x,y moves the player (tests).
- 2026-11-28 New menus, first the main menu (menus.c; setting menus = auto/new/original):
  Liberty's own art is read from <game folder>/liberty/ (tools/liberty_assets.py makes it from
  Paul's PNGs; derived from game art, so never in the repo): menufont.jft (font levels 1..n,
  brightest first; colours chosen when drawing), mainmenu.pcx (wordless 320x200),
  mainmenw.pcx (widened, 428 wide, the 320 picture at x 54).  HARRY9 still loads INFOCOM.PCX
  (palette, fades unchanged), then mn_main_menu covers it and writes the items at x 120,
  cell top 43 + 15i (matched against the original: same rows as the selection box); white =
  FEh/FDh, "Ordering Info" yellow = 14h/09h (the original's body / mid edge shade); "Exit to
  DOS" is now "Exit Game".  Letter spacing is the font's 1 px; the painted original mixed 1 and
  2 px.  In widescreen present() puts the 320 screen over the widened picture while
  mn_wide_active (set by mn_main_menu, cleared when the menu opens another screen and by
  mod_exec).  Paul's first sheet had 1-4 in cells ' '..'#' and ! : in '+' '/'; moved.
- Menu font (Paul's idea): the main menu / set-up / ordering screens are flat pictures (text
  painted in; HARRY9 only draws the selection box, HARRY0 the option squares).  tools/font_rip.py
  cuts a montage of that painted text (Paul's, with transcript) into glyphs: 8-connected pieces,
  dots joined, touching pairs (Yo, fo, fi) split where widths agree best with each letter's
  usual width; baseline per line from letters without descenders; variants split into shape
  (letter pixels = brightness >= 60% of the glyph's brightest) / edge (dark edge pixels) /
  colour; all glyphs mapped by brightness rank onto 'e''s shades.  46 characters, 2 with a
  second shape (a: closed form in Play/Resume Game; f: before i).  Sheet (16x6 cells from ' ')
  + font.json in assets/menufont; `font_rip.py build <dir>` makes FONT.JFT (HARRY1.JFT format)
  from an edited sheet.
- Next: Phase 4 (input remap, controller menu navigation, multi-page in-game config).

## 12. Enhanced-port target (from Paul's "Lattice" feature list, 2026-11-27)
Parity list for the Enhanced mode once the decompilation is complete; every feature switchable
back to Original behaviour.  Harry-specific notes on what each needs:
- Foundation: native C/SDL2 (done for HARRY5), differential harness (done), GitHub Actions
  Windows+Linux builds with SDL2 bundled, find data next to the executable.
- High framerate + run-ahead: logic stays 27 Hz (s0000_3e7a waits 2 ticks of 54.6 Hz); draw
  between ticks interpolating actor/shot/player positions, camera (cam_x/cam_y, layer scroll incl.
  the 1/4-speed parallax).  Run-ahead = run the next logic tick early (whole-MEM snapshot/restore
  makes this cheap: the state is MEM + a few C statics).
- 16:9: buffers are 408 wide already (screen_buf0 stride 198h) with a 320-wide view; widening
  needs the view width constant, e_on_screen and the spawn/activation edges, camera centring
  (m_camera: player_x - 0x90 + 0x12), and the HUD strip art (new side strips only).
- HUD off: the HUD is drawn in VRAM rows 144-199 by icons/text; play area would grow to 200 rows
  (camera offset 0x34 assumes 144 visible rows).
- Display size, DPI awareness, Alt+Enter (partly done).
- Audio: the original has PC speaker (CFG 0) and Sound Blaster digital (MOD player + effects,
  CFG 2/3); no FM/MIDI music in this game, so the Music option is Off / Sound Blaster (and
  speaker effects).  Port the 133D mixer exactly for Original mode.
- Input: controller defaults (done, basic), full remap screens for keyboard and controller,
  fixed menu navigation, reset to defaults.
- Settings in the game's own menus (HARRY9 options / HARRY0 setup), new settings in a separate
  text file so HARRY.CFG keeps its DOS layout.

### Additions from Paul (2026-11-28)
- Quicksave / quickload (hotkeys; separate from the five SLOT.n saves).
- Branding switch: Halloween Harry vs Alien Carnage (supplied data is Alien Carnage).  Find
  which files carry the logos / title art / name strings (title, menu, intro, credits, CARNAGE
  text, end screens) and let the user choose; needs the Halloween Harry art from an original
  release (to be supplied).
- In-game configuration (HARRY0 setup / HARRY9 options) reformatted for controller-style
  navigation and multiple pages of options (the original has one page).
- Decaf Mode (most ambitious; optional, off in Original) — make play less twitchy:
  - finer minimum step: a quarter tile instead of the current half-tile step;
  - tunable (slower) running speed;
  - a brief tap moves Harry (today a direction must be held for a moment, then may overshoot
    by more than one step);
  - launching the jetpack keeps horizontal momentum (today it stops him dead, then a sluggish
    lift-off);
  - easing / coyote time when the jetpack is released instead of an instant max-speed fall.
  Likely touches the player tick (s0000_230d), walk/fall/jet states and the half-tile collision
  assumptions; demos and Original mode must stay bit-exact, so it needs its own code paths.

## Decaf Mode (Phase 6, first pass, 2026-11-28 night)
decaf.c + hooks in m_player_tick (game.c) + the tap latch and F12 in sdl_main.c.  Switch: F12
alone (Ctrl+Alt+RShift+F12 stays the game's debug key) or harryport.ini decaf = 1; an on-screen
note (menu font, top right) and the window title say which.  Off during demos (playing or
recording): demo shots identical with decaf = 1.  Run-ahead saves/restores decaf's C state
(decaf_save; RACHECK clean over a scripted run with walking, taps and jetpack).
What the DOS game does (measured with HH_PTRACE, which logs frame, ms, x, y, state):
  - walking = 8 px a frame (216 px/s); entering walk from stand costs a frame with no movement;
  - in_poll makes the inputs from the PREVIOUS poll's key snapshot, so a key must be down for two
    timer ticks and then a frame must start: taps under ~55-75 ms are lost, 60 ms gives 8 px,
    100 ms 16 px;
  - jetpack from running: drift reset to 0, lift from 0 (dy = lift / 3), so ~3 frames stalled
    then a slow ramp; NB the jet loop moves up 1 px per step for max(|dx|, |dy|) steps, so
    sideways drift also speeds the climb (kept as is);
  - letting go: jet state -> 0 (lift and drift zeroed), next tick 0 -> 7 before the state code,
    fall speed +1 px a frame up to 15.
Decaf (defaults; all in harryport.ini decaf_*):
  - walk: min_step 4, step_pause 1 frame of standing, min_step again, then run_speed 6; the
    first step happens in the same frame as stand -> walk.  Measured: taps of 5..60 ms = 4 px,
    100 ms = 8, 150 ms = 14, then 6 a frame;
  - tap latch (decaf_tap_latch): a released key whose down two polls and a frame start have not
    seen yet is held (tap_pending) and let go at the first frame start after they have;
  - into the jetpack: drift = walk direction x run_speed x 3 (or 3/2 of the fall drift), lift at
    least launch_lift 6: running into it keeps going and climbs at once;
  - out of it / off a ledge: decaf_fall: vertical speed in 1/16 px, starting at -(lift / 3) px
    (still climbing when let go), gravity 10/16 px per frame per frame, top speed 10 px a frame;
    the fall drift starts from the jet drift x 2/3 or the run speed x 2 and keeps going without
    a key (it decays by 1 a frame as in the DOS game), walls stop it.
Things to watch (not seen yet): x positions that are no longer multiples of 8 (walking 6 px) --
nothing in the code tests alignment (grepped), but lifts, doors and shops are worth trying;
the decaf fall has no "hold Down to drop faster"; the jet's own physics are unchanged apart
from the launch.

## Game Options, difficulty text and branding (Phase 4/5 part, 2026-11-29)
- Branding (harryport.ini branding = carnage | halloween; mn_brand): vf_override_hook (vf.c,
  first thing in vf_load) -> mn_file_override (menus.c) serves liberty/<brand>/ files for
  ALIEN-6.PCX (title, HARRY15 credits), ALIEN-8.PCX (logo, HARRY15), DL.PCX (HARRY11) and
  CONFIG2.PCX (HARRY0); Carnage = the game's own unless the new menus want the wordless
  versions (dl_blank / config_blank).  Missing file: the bank's.  Window title follows
  (mn_title).  CONFIG2 and DL palettes are the same in both brands; title/logo palettes differ
  (each PCX carries its own).  liberty_assets.py makes the files from Paul's PNGs.
- Game Options (options.c, HARRY0 when mn_enabled): replaces the hot-key loop after the SB probe
  and BLASTER parse.  Three pages (Game: Sound, Music, Turbo, Decaf, Branding, Controls;
  Display: Screen, Widescreen, HUD, Pixels, Filter, Scaling, Vsync; Extras: Framerate,
  Run-ahead, Fades, Text Screens, Audio).  Rows at cell top 72 + 12i, label x 82 (first letter
  orange 117/122, else 68/75; selected 112/119 + 96/102; unusable 72/77), values right-aligned
  to x 226 with < > on the chosen line, page line at 159, green footer (89/93) at 181.
  Input = BIOS keys (arrows, PgUp/PgDn, Enter, Esc); with mn_pad_menu the pad pushes those
  (d-pad/stick arrows, A/Y Enter, B/Start Esc, shoulders PgUp/PgDn).  Changes apply at once
  (mn_apply_hook = sdl_main apply_settings: fullscreen, vsync via SDL_RenderSetVSync, aspect,
  widescreen/HUD, interpolation/run-ahead flags, mixer quality, fades, text screens, title);
  HARRY.CFG fields as before (m_save_cfg), the port's settings that were changed go to
  harryport.ini via settings_set (replaces the key's line, keeps comments; appends if absent).
  Choosing Sound Blaster turns music back on (the DOS screen left it off).  Controls = the
  original redefine() for now (Phase 4 will replace it); joystick centring dropped.
- Difficulty (HARRY11, new menus): DL wordless picture + Easy/Medium/Hard at x 130, cell tops
  96/108/120 (the box is at 95 + 12 * choice), colours 68/75; footer words at the original's
  places (Move 85, Select 168, Exit 243; 67/72); the note line in the menu font at y 140.
- Original menus (menus = original) and Original mode: unchanged; t_fe harry0 5/5, harry11 6/6,
  suite 154 x "0 failed".
- (The 60 fps cap: done in Phase 9.)
- Revision (2026-11-29, Paul's notes): Pixels dropped from the menu (aspect stays an ini key);
  "Scaling Any/Whole" -> "Integer Scaling Off/On"; Screen -> Window: 1x..Nx / Fullscreen (N =
  the largest multiple of win_base() that fits 95% x 90% of the desktop's usable area; choosing
  one resizes and centres the window at once, saved as scale + fullscreen).  Widescreen keeps
  Off / 16:9 / 16:10 / 21:9 / Fill (a fixed shape in a differently shaped window letterboxes:
  useful for testing shapes without the monitor).
- Menu music through Game Options (Enhanced): HARRY9 leaves the song running (snd_volume_detach:
  the mixer's volume byte would otherwise point into the next program's data) and sets
  mn_music_kept; HARRY9 on return adopts it after its fade-in (fe_music_adopt: FE music vars set
  as if loaded/started, volume re-attached) instead of reloading INS.MOD.  Options stops it at
  once if Sound leaves Sound Blaster or Music goes off.  Checked with HH_WAV: the level curve is
  identical to a run that never left the menu.
- Game Options fades in and out like the other screens (fe_fade_out / g_screen / fe_fade_in;
  fe_fade_* now skip the cycling flag when a module has none: HARRY0's cyc_on is 0).
- Widescreen at 21:9 showed black left of the backdrop near a level's left end (the quarter-speed
  layer is narrower than such views reach): with g_layer_bounds the backdrop now repeats
  sideways (gfx.c).  Captured 16:9, 16:10, 21:9 x HUD classic/off/overlay in the demo.

## The game's font for the menus, widescreen pictures (2026-12-04)
- menufont.jft is now made from Paul's edit of the game's own HARRY1.JFT sheet (extract_art.py
  layout: 640 wide, 2-pixel gaps): liberty_assets.py game_font() takes each glyph's box from the
  game's HARRY1.JFT and adds lit pixels joined to it in the gaps (his larger < > grew to 6x12);
  colour numbers 214/6 (his editor's renumbering) and 254/253 -> shade levels 1/2, 244 (the
  one-pixel placeholders in unused slots) -> none.  All 256 codes (CP437 accents included).
  HARRY1's capitals start 4 rows down (menufont's old cut: 2), so menus.c draws glyph rows
  FONT_TOP = 2 higher and every text position stays.  HARRY1 and ORDER's CHAR12.JFT are near
  twins (~45 glyphs differ by edge pixels); the instruction pages still use CHAR12.
- Game Options rows widened for the wider font: labels at x 76, right arrow ending at 243
  (Paul's guide box was 79..239; "Sound < Sound Blaster >" needs 164 pixels).
- Widescreen pictures: liberty_assets.py package() converts Paul's <BANK>_<NAME>_wide*.png /
  _alpha.png / <brand>/<name>_wide.png to indexed PCX in the original's palette (the original's
  colour numbers kept where the pixel is unchanged; within 4 per channel = the same colour;
  otherwise the nearest: only SUB-0's (7,3,3), 2583 pixels).  Checked: every centre equals the
  original except Paul's deliberate edits.
- g_load_pcx now calls g_pcx_hook(name) (the name copied first: the Pascal string's buffer is
  reused while loading) -> mn_pcx_loaded: liberty/wide/<name>.pcx or <brand>/alien-6|8_wide.pcx
  becomes the backdrop present draws round the 320 screen (mn_wide_px/mn_wide_active, the main
  menu's mainmenw.pcx kept apart); no wide version: plain 4:3.  In play a full-screen picture
  (mission picture, F2 save, F1 help) records mn_pic_frame = W(054A) and present leaves the
  widened play view off until the next frame of play.
- g_draw_pcx_at calls g_pcx_at_hook first -> mn_pcx_at draws liberty/over/<name>.pcx with its
  see-through colour (PCX header byte 64): the instruction pages' GRAVIS, KEYBOARD, STATUS.
- Wide versions in use: APOGEE, SUB-0 (HARRY13), ALIEN-6 (both brands), ALIEN-8 (Carnage),
  TERMINAL (HARRY15, high scores), ADVERT.1-5, HELP (instructions), RESUME1 (HARRY9), SAVE1 (in
  play).  Converted but not shown by this release: HHP4, HHPREV4, PIRACY, PIRATE (no program or
  script loads them); RESUME1/SAVE1 _blank (for real text later); over/helpscr (F1 help replaces
  the whole screen, so see-through parts would look the same).  HH_PICDBG=1 prints each
  full-screen picture and whether a wide version was found.

## Liberty's art built in; Enhanced by default (2026-12-04)
- assets/liberty/ (the liberty_assets.py output: 39 files, ~950 KB) is built into the exe:
  embed.cmake (run by a CMake custom command, re-run when a file changes) writes
  build/liberty_embedded.c, a table of struct lib_file { name, data, size } (embedded.h); the
  platform sets mn_embedded = liberty_embedded and menus.c read_all() falls back to it when
  <game>/liberty/<name> is absent (names lower case, '/' separated).  The test library (no
  sdl_*.c) never references the table.  assets/art/ = Paul's source package.
- Paul (2026-11-29): the game is freeware (2008), so our modified art may ship with Liberty; the
  game's own data files still never go in the repo or bundles.
- New harryport.ini files say mode = enhanced, and with no ini the mode is Enhanced.

## Paul's controller / widescreen notes (2026-12-04)
- Pause stuck (pad Back, also a quick P with Decaf): the tap latch held the release back until a
  frame start, and m_pause waits (no frames) for the key to go up.  Now a held-back release is
  let go after 8 timer ticks however the game is waiting (run_timers).
- Pad, outside play: d-pad also sends the arrows, A also Enter, B / Back = Esc, X / Y / Start =
  Enter (X was Space: in the intro Space only skips frame waits, so X "flipped through" the
  screens instead of skipping).  In play: Back = Esc; Start = Game Options (new menus; original
  menus: P); A = fire + 'Y', B = thrust + 'N' as before.  HH_KEYS "1000+n" = pad button n.
  The Resume screen worked with the pad here (d-pad, A); Paul's case not reproduced.
- Game Options in play: m_keys -> m_ingame_options (pad Start: m_options_request, or F3 = 3Dh;
  only when m_options_hook is set = new menus): kept screen as F1 help, CONFIG2 (-> wordless),
  BIOS keyboard, mn_options(..., ingame = 1): no Sound / Music / Turbo / Controls, no fades.
  The request is cleared after g_screen(0) so a run-ahead prediction (which stops there) leaves
  it for the real frame.
- HUD off: the 200-row play area showed the game's 144 rows at the top (Harry high up); now
  they sit view_dy = 28 rows down (less near the map's top), overlays shifted with them.
- Wide pictures: with widescreen on, the wide picture's middle also replaces the game's own
  picture (Paul's touch-ups; RESUME1/SAVE1's old edge lines showed at the 4:3 boundary).

## Phase 4: key and controller bindings (2026-12-04)
- Game Options page 1 = Sound, Music, Turbo, Branding, Keyboard, Controller (in play: the last
  three); Decaf Mode moved to Extras (6 rows).  Keyboard / Controller open a plain black page
  (options.c remap): the actions and their keys / buttons, Enter = capture (mn_capture: the
  platform's key_event / pad_button hand the next key or button to mn_captured; Esc / Back /
  Start cancel), a key or button already in use swaps, "Reset to Defaults"; saved to
  harryport.ini (key_<action> = hex set-1 code, pad_<action> = a/b/x/y/lb/rb/lt/rt/...).
- controls.c: actions Move Left/Right, Up, Down, Fire, Thrust (HARRY.CFG's six: default from
  there), Next Weapon (Space), Look Up (PgUp), Look Down (PgDn).  Reserved keys: Esc, F1-F12,
  P, T, M, R, J, 1-7.  Controller: d-pad/stick move, Back = Esc, Start = Game Options (fixed);
  Fire..Look Down bindable to A B X Y LB RB LT RT and the stick clicks; triggers = pad buttons
  15/16 from the axes.
- How the game gets them (Enhanced, HARRY5 running: m_game_running): key_event translates
  each key (7-bit) to a logical code: the six -> 60h..65h (in_poll reads those when in_vkeys),
  the fixed actions -> their own codes; a key whose own code belongs to a moved action gives
  nothing; others pass.  So no two actions ever share a code.  Pad buttons send logical codes
  directly (pad_ev skips the translation).  Original mode: HARRY.CFG keys and the DOS layout.
  Y / N for the game's questions stay on A / B (BIOS pushes).

## Fixes after Paul's Phase 4 test (2026-12-04)
- Move Left stuck in play: the virtual codes started at 60h, and 60h's release (60h|80h = E0h) is
  the extended-key prefix, which kb_isr ignores.  Now CTL_VBASE = 70h (releases F0h..F5h).
- Episode select stuck on Mission 1: the front-end programs share in_poll, which read the
  virtual codes there too (and found HARRY11's data at KEYS+60h): in_poll uses them only while
  HARRY5 runs (m_game_running).
- Icon (Paul's 16x16): assets/icon/liberty.png -> liberty.ico (16..256, nearest) for the Windows
  exe (liberty.rc, WIN32 builds) and assets/liberty/icon32.rgba (embedded) for the title bar.

## To do for the next release (Paul, 2026-12-04)
- Stop requiring the original program files: mod_exec only checks that harryN.-0 exists before
  running Liberty's own version (carnage.c run / run_if_exists).  Drop the check for the
  programs Liberty implements; keep "run if exists" behaviour sensible for HARRY4 (decide: always
  run, as the freeware release has it).  The HARRY5.-0 probe in sdl_main (finding the game
  folder) must then look for a data file instead (HARRY.-0 or MAPS.-0).
- Add required_files.txt to the release package listing what Liberty needs from the freeware
  release: HARRY.-0, HARRY.HSB, ALIEN.ICO, MAPS.-0, SFX.-0, INTRO.-0, ORDER.-0, DT.1-DT.4,
  REGEND.SCR; not needed: CARNAGE.EXE, ac-help.exe, Alien Carnage.pdf, readme.txt, HARRY99.-0,
  HARRY0-15.-0 (once the above is done).  Liberty writes HARRY.CFG, HARRY.TOP, slot.1-5,
  harryport.ini there itself.  (Check SHWREND.SCR / the shareware layout's needs separately.)
- Then: quicksave (Phase 5), the 60 fps cap, live text for Save / Resume.

## Paul's Linux notes (2026-12-05)
- Ordering Info's first page: adverts() starts with shown = page = 1, so page 1 is never loaded
  until paged away and back (the DOS game does the same: t_fe "harry9 adverts" matches).
  Enhanced (mn_enabled): shown = 0, drawn at once.
- Flamethrower (any weapon) won't fire while Harry touches a closed door (actor type 23h, state
  1), whichever way he faces: the DOS game's rule (m_player_tick: e_player_touches(0x23)).
- "Fires nonstop after starting a new game": not reproduced (keyboard or pad, Enhanced / Original,
  fresh folder).  Hardened the paths where a press and its release could go different ways: a
  key's release is now sent as whatever its press was sent as (sent_as[], so a binding or the
  program changing while held can't leave a code down), and a pad button's release lets go of
  exactly the keys its press sent (pad_sent[], e.g. A pressed on the level intro = fire + Enter,
  released in play, used to release only fire).

## Paul's list for the next session (2026-12-08)
1. Sound effects cutting each other off when they overlap: investigate (channel allocation in
   the HQ mixer vs the original SB driver's single-channel behaviour).
2. "F2 to Save" on the pre-level screen: a controller button / combo for the save menu.
3. Fullscreen: hide the mouse pointer after 3 seconds without movement.
4. Default window shape 16:9 (now follows the primary monitor's shape).
5. Controller text entry (high scores, save names): up/down cycle the character, left/right
   move between slots; the active slot starts at A and flashes yellow, with up/down arrows
   above/below it if there is room.  Keyboard behaviour unchanged.
6. "QUIT this game? Y/N" box: with a controller in use, an extra line naming the buttons for
   Y and N.
Also still open: no-program-files requirement + required_files.txt; quicksave; 60 fps cap;
live text for Save / Resume.  Door-touch firing rule stays as the original (Paul, 2026-12-08).

## Plan of the remaining work (agreed 2026-12-08)
Controller text entry details (Paul): A-Z, 0-9, space (wrapping; no punctuation); A / Start
confirm, B deletes back, Left / Right move; no arrows above/below: the olive line under the save
slots becomes a line explaining the pad controls when a pad is in use; the last device used
decides pad / keyboard entry.  Window: 16:9 by default whatever the monitor (Fill stays an option).

Phase 7 (done 2026-12-11), quick polish: pointer hidden in fullscreen after 3 s; 16:9 default window; pad hint
  line in the QUIT Y/N box; pad button for "F2 to Save" on the pre-level screen; first run
  without HARRY.CFG uses defaults instead of opening Game Options; a message in the window when
  a needed file is missing; intro (HARRY14 / dlg.c) and similar screens: Space skips the frame
  waits for as long as it is held (DOS behaviour), so even a short press skips several -
  Enhanced: one press = one step (act on the press, not the held state); check the other
  front-end screens for the same held-key pattern.
Phase 8 (done 2026-12-11), saving and text entry: Save / Resume screens in live text (blanked art, titles kept);
  controller text entry (save names, high-score names) with the pad hint line; quicksave.
Phase 9, sound and timing: overlapping sound effects cutting each other off; the 60 fps cap.
Phase 10, release: drop the need for the HARRYn.-0 program files; required_files.txt in the
  package; README / BUILDING review; full test pass on Windows, Linux, Steam Deck; release.
Later / optional: Instructions pages in live text; F1 keyboard chart over the paused game
  (Paul's see-through HELPSCR); M2Z1 "dots" (needs a screenshot / spot from Paul).

## Phase 7 done (2026-12-11)
- Pointer: shown while windowed; in fullscreen hidden 3 s after the mouse last moved
  (pointer_update in pump).
- widescreen = auto is now 16:9 in Enhanced (was fill = the monitor's shape); Fill stays a choice.
- First run (no HARRY.CFG) in Enhanced: no set-up screen; Sound Blaster with music (carnage.c,
  carnage_enhanced).  /C still opens it.
- m_pad_active (Enhanced; a pad press sets it, a key press clears it): the QUIT box gets a
  second line "A = Yes    B = No"; the pre-level screen shows "<Y> Save" and the pad's Y opens
  the save menu there (m_prelevel_wait / m_pad_save).
- Intro (dlg.c wait_ms, Enhanced: dlg_space_steps): a press of Space fast-forwards to the end of
  the next 'P' pause, then normal pace until the next press (DOS: skipped waits while held).  The
  other front-end screens checked: their keys end the screen (one action), no held-key repeat.
- A missing program file now says which file and folder (mod_missing_hook) instead of quitting
  silently; missing data files already had a message (vf_fatal_hook).

## Phase 8 (2026-12-11)
- Save / Resume in live text (new menus): mn_pcx_loaded serves wide/save1_blank /
  resume1_blank (Paul's wordless art, titles kept); widescreen: the whole middle, 4:3: only the
  word areas put back over the game's picture (its edge lines stay); footer words at the
  original places (Resume x 90/173/248, Save 88/171/246, cell top 180, colours 95/105); the Save
  note (olive 29/31) centred at cell tops 136/148 (HARRY1 is wider than the original's font).
  mn_save_note(entering): with a controller while a name is written, it explains the buttons.
- Controller text entry: the game's own entries (game.c input_line for save names, harry8 for
  high scores) set mn_text_buf / max / set; with m_pad_active the name starts as "A" and the
  letter being chosen flashes.  sdl_main pad_text turns the pad into the keys those entries
  read: Up / Down = Backspace + the next / previous letter (save: A-Z 0-9 space, high score:
  A-Z space), Right = a new letter (A), Left / B = Backspace, A / Start = Enter, Back = Esc;
  Up / Down held repeat after 0.4 s every 90 ms.  HH_MODARGS (tests) passes a program its
  arguments ("CHEAT 999999" for HARRY8).
- Quicksave (quicksave.c): all of MEM + DAC + CRTC start + the run-ahead C values + Decaf state,
  in quick.sav (1.1 MB), taken and loaded in m_keys (the same point of the frame), only in
  real frames (ra_predicting()).  Loads only into the same mission and zone (the port's own
  copies of the zone's graphics / sounds / music are not in it).  Actions A_QSAVE / A_QLOAD
  (F5 / F9; pad LB / RB, look up / down moved to LT / RT) are taken by the platform, never sent to the game; F4-F9
  and F11 are now bindable.  Keyboard remap page: 11 rows at an 11-pixel pitch.

## Name entry polish (Paul, 2026-12-12)
- The controller now changes the name in place (pad_text edits mn_text_buf and sets
  mn_text_dirty) instead of sending Backspace + letter: no '*' cursor flash between letters and
  the letter before no longer blinks.  input_line (Enhanced) redraws at once on a change; harry8
  too.
- The letter being chosen blinks between the font's colour and yellow (the palette's nearest to
  63,58,0; name_lit recolours the glyph's pixels).  Keyboard typing keeps the '*' cursor.
- g_text_gap: Enhanced draws save names (Save, Resume and the entry) with a pixel between the
  8-pixel cells; the font's C and B etc. touched (the DOS game's look).  20 letters still end
  well before the zone numbers at x 250.

## Phase 9 (2026-12-13)
- Framerate: Original / 60 / Display (Paul).  The game's own rate: PIT 54.6 Hz, s0000_3e7a waits
  2 ticks -> 27.3 logic steps a second, always.  60 and Display draw in-between pictures
  (interp.c); 60 presents on an even schedule (t_cap_next, restarting after a stall) instead of
  "16.7 ms since the last" (1 ms sleeps would make that ~55/s).  ini: framerate = original / 60 /
  high / auto (hh_cfg.framerate 0 / 2 / 1 / -1; settings_fps_cap 60 or 300).  Measured on the
  dummy driver: 16.66 ms average between pictures.  30 was left out: barely above 27.
- Effects no longer cut each other off (Enhanced audio, sb_hq): sb_sfx starts a voice of its own
  (8 voices, the oldest gives way; at most 2 of one effect, oldest of those gives way) instead of
  taking over song channel 2/3, so neither a new effect nor the song's next note on that channel
  stops it, and the song keeps its notes.  A voice is heard only while its requested channel is
  unmuted (front-ends mute all four for music off).  Same level per voice as a channel; above
  24000 the sum is rounded off softly.  Original audio keeps the DOS behaviour (t_sbmix).

## Release prep (2026-12-14)
- The program files stay required (Paul, 2026-12-14: fine; the built-in art stays too): the port loads each
  original image for its initialised data (DGROUP: 192 B..6 KB, ~48 KB in all; HARRY0 also
  reads a code-segment key table, MEM[FE_BASE*16+0x218]).  The freeware readme.txt (point 3)
  keeps all rights with John Passfield and rules out using the materials in other projects, so
  embedding that data was not done.
- required_files.txt: HARRY0-5, 8-11, 13-15 programs (HARRY4 runs at every mission end in the
  registered/freeware game), HARRY.-0, HARRY.HSB, MAPS/SFX/INTRO/ORDER.-0, ALIEN.ICO,
  REGEND.SCR, DT.1-4.  Not needed: CARNAGE.EXE, ac-help.exe, the PDF, readme.txt, HARRY7 (menu
  never exits 3) and HARRY99 (never run).  A folder with just these files starts and plays.
- CI: actions/upload-artifact@v7 with archive: false (one archive per download); packages carry
  required_files.txt and LICENSE (MIT).  README.md for GitHub.

## Paul's "dots" found (2026-12-14)
- Cause: g_tile_opaque writes words (movsw); a word at screen_buf0:FFFF puts its high byte at
  seg*16+10000h -- the start of the tile graphics (screen_buf1), i.e. tile 0's first pixel.  The
  game's own pictures always start words at even offsets (camera / backdrop positions even), so
  it never happens there; the Enhanced redraws (ip_draw_view: odd in-between camera, and the
  smooth backdrop position floor(cx/4 - 0.5), which is odd even at key frames) hit it.  The front
  layer then drew tile 0 (blank, masked) with that pixel set: a dot at the corner of every blank
  front tile, world-locked, over sprites, in the colours of whatever was being drawn.  Found with
  a staged redraw and a watched byte (M2Z1, map pixel 1120,1360: front tile 00, px odd).
- Fix: g_word_wrap (set only around ip_draw_view's m_draw_scene) drops that byte (it belongs to a
  pixel below the view).  The game's own drawing is unchanged (tests, IPCHECK, RACHECK clean).
- HUD off goes through ws_render for every frame, so with that option the dots could show even
  without interpolation: Paul's M3Z1 HUD-off dots are probably the same; to be confirmed.
