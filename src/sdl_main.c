/* SDL2 platform layer for the HARRY5 game module (stand-alone runner).
 *
 *   harry5 [-d gamedir] [--demo] [--mission M --zone Z] [--fullscreen] [--scale N] [--nocorrect]
 *
 * The original program runs unchanged on top of this: its busy-wait loops call tp_idle(), which
 * pumps SDL events (feeding PC set-1 scancodes to the game's keyboard ISR), runs the 54.6 Hz
 * timer interrupt as real time passes, presents VRAM through the shadow DAC, and sleeps.
 * Debug/test: HH_FRAMES=n quits after n rendered frames; HH_SHOT=k writes shot_NNNNN.ppm every
 * k frames; HH_KEYS="frame:+sc,frame:-sc,..." scripted key presses (set-1 scancodes, hex). */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "mem.h"
#include "h5vars.h"
#include "sys.h"
#include "files.h"
#include "gfx.h"
#include "input.h"
#include "engine.h"
#include "game.h"
#include "sbmix.h"
#include "settings.h"
#include "snd.h"
#include "h5boot.h"
#include "vf.h"
#include "carnage.h"
#include "modules.h"
#include "fe.h"
#include "units.h"

extern void (*m_kb_bios_hook)(int on);
extern void (*m_set_mode_hook)(void);
extern void (*m_frame_sync_hook)(void);
extern char g_datadir[1024];
extern void (*m_cfg_loaded_hook)(void);
static int opt_mission, opt_zone;

/* No HARRY.CFG (the launcher/setup was never run): CARNAGE's first-run defaults, with Sound
 * Blaster sound.  --mission/--zone override the stored position. */
static void cfg_loaded(void)
{
    uint16_t c = U.cfg;
    if (B(c + 0x35)) {
        memset(MEM + DSEG * 16 + c, 0, 0x35);
        B(c) = 2; B(c + 3) = 1; B(c + 9) = 2; B(c + 0xa) = 100; W(c + 0x10) = 20; B(c + 0x12) = 2;
        B(c + 0x13) = 1; B(c + 0x14) = 1; B(c + 0x1d) = 2; B(c + 0x28) = 1;
        static const uint8_t keys[6] = { 0x4b, 0x4d, 0x48, 0x50, 0x38, 0x1d };
        memcpy(MEM + DSEG * 16 + c + 0x2a, keys, 6);
        B(c + 0x35) = 0;
    }
    if (c != U_H5.cfg) return;            /* the overrides are for the game module only */
    if (opt_mission) B(c + 0x13) = (uint8_t)opt_mission;
    if (opt_zone) B(c + 0x14) = (uint8_t)opt_zone;
}

static SDL_Window *win; static SDL_Renderer *ren; static SDL_Texture *tex;
static SDL_AudioDeviceID adev;
static SDL_GameController *pad;
static jmp_buf halt_jb; static int halt_code;
static double t_next_tick, t_last_present;
#define TICK (mod_pit_divisor / 1193182.0)              /* HARRY5: 5555h, 54.6 Hz; front end 54 Hz */
static int bios_mode; static uint16_t bios_q[32]; static int bios_n;
static long frames, max_frames, shot_every;
static const char *keyscript;
static int aspect = 1;

static double now(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }

/* SDL scancode -> PC set-1 scancode (0x100 flag = extended, sent with an E0 prefix) */
static int set1(SDL_Scancode s)
{
    static const uint8_t az[26] = { 0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                    0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c };
    if (s >= 4 && s <= 29) return az[s - 4];
    if (s >= 30 && s <= 39) return 2 + (s - 30);                 /* 1..9, 0 */
    if (s >= 58 && s <= 67) return 0x3b + (s - 58);              /* F1..F10 */
    switch (s) {
    case 40: return 0x1c; case 41: return 0x01; case 42: return 0x0e; case 43: return 0x0f; case 44: return 0x39;
    case 45: return 0x0c; case 46: return 0x0d; case 47: return 0x1a; case 48: return 0x1b; case 49: return 0x2b;
    case 51: return 0x27; case 52: return 0x28; case 53: return 0x29; case 54: return 0x33; case 55: return 0x34;
    case 56: return 0x35; case 57: return 0x3a; case 68: return 0x57; case 69: return 0x58;
    case 73: return 0x152; case 74: return 0x147; case 75: return 0x149; case 76: return 0x153; case 77: return 0x14f;
    case 78: return 0x151; case 79: return 0x14d; case 80: return 0x14b; case 81: return 0x150; case 82: return 0x148;
    case 88: return 0x11c; case 89: return 0x4f; case 90: return 0x50; case 91: return 0x51; case 92: return 0x4b;
    case 93: return 0x4c; case 94: return 0x4d; case 95: return 0x47; case 96: return 0x48; case 97: return 0x49;
    case 98: return 0x52; case 99: return 0x53; case 85: return 0x37; case 86: return 0x4a; case 87: return 0x4e;
    case 224: return 0x1d; case 225: return 0x2a; case 226: return 0x38; case 228: return 0x11d; case 229: return 0x36;
    case 230: return 0x138;
    }
    return 0;
}

static void key_event(int sc, int down)
{
    if (!sc) return;
    if (sc & 0x100) kb_isr(0xe0);
    kb_isr((uint8_t)((sc & 0x7f) | (down ? 0 : 0x80)));
}

static void bios_push(int ascii, int scan)
{
    if (bios_mode && bios_n < 32) bios_q[bios_n++] = (uint16_t)(scan << 8 | (ascii & 0xff));
}

/* game controller -> the keys configured in HARRY.CFG (DS:F742..: L R U D fire thrust) */
static void pad_button(int b, int down)
{
    int sc = 0;
    switch (b) {
    case 11: sc = B(U.cfg + 0x2c); break; case 12: sc = B(U.cfg + 0x2d); break;
    case 13: sc = B(U.cfg + 0x2a); break; case 14: sc = B(U.cfg + 0x2b); break;
    case 0: sc = B(U.cfg + 0x2e); if (down) bios_push('Y', 0x15); break;     /* A: fire (Y in prompts) */
    case 1: sc = B(U.cfg + 0x2f); if (down) bios_push('N', 0x31); break;     /* B: thrust (N) */
    case 2: sc = 0x39; break;                                          /* X: next weapon */
    case 3: sc = 0x1c; if (down) bios_push(13, 0x1c); break;           /* Y: Enter */
    case 6: sc = 0x01; if (down) bios_push(27, 0x01); break;           /* Start: Esc */
    case 4: sc = 0x19; break;                                          /* Back: pause */
    case 9: sc = 0x49; break; case 10: sc = 0x51; break;               /* shoulders: look up/down */
    }
    if (sc) key_event(sc > 0x80 ? sc : (sc == 0x48 || sc == 0x50 || sc == 0x4b || sc == 0x4d ? sc | 0x100 : sc), down);
}

static int axis_state[2];
static void pad_axis(int a, int v)
{
    if (a > 1) return;
    int st = v < -16000 ? -1 : v > 16000 ? 1 : 0;
    if (st == axis_state[a]) return;
    int lo = a == 0 ? 13 : 11, hi = a == 0 ? 14 : 12;
    if (axis_state[a] < 0) pad_button(lo, 0);
    if (axis_state[a] > 0) pad_button(hi, 0);
    if (st < 0) pad_button(lo, 1);
    if (st > 0) pad_button(hi, 1);
    axis_state[a] = st;
}

/* text mode: 80x25 cells of 8x16 (the 8x8 code page 437 glyphs doubled vertically), CGA colours,
 * blinking cursor from the BIOS data area */
extern const uint8_t font_cp437[256][8];
static SDL_Texture *tex_text;
static uint32_t text_px[640 * 400];
static void present_text(void)
{
    uint32_t *px = text_px;
    static const uint32_t cga[16] = { 0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
                                      0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff };
    int blink = ((int)(now() * 1000) / 266) & 1;
    for (int r = 0; r < 25; r++) for (int c = 0; c < 80; c++) {
        uint8_t ch = MEM[0xb8000 + (r * 80 + c) * 2], at = MEM[0xb8000 + (r * 80 + c) * 2 + 1];
        uint32_t fg = 0xff000000u | cga[at & 15], bg = 0xff000000u | cga[(at >> 4) & 7];
        if ((at & 0x80) && blink) fg = bg;
        int cur = blink && c == MEM[0x450] && r == MEM[0x451];
        for (int y = 0; y < 16; y++) {
            uint8_t bits = font_cp437[ch][y >> 1];
            if (cur && y >= 14) bits = 0xff;
            uint32_t *o = px + (r * 16 + y) * 640 + c * 8;
            for (int x = 0; x < 8; x++) o[x] = (bits >> x & 1) ? (cur && y >= 14 ? 0xff000000u | cga[at & 15] : fg) : bg;
        }
    }
    if (!ren) return;
    if (!tex_text) tex_text = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 640, 400);
    SDL_UpdateTexture(tex_text, NULL, px, 640 * 4);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex_text, NULL, NULL);
    SDL_RenderPresent(ren);
}

static double t_start;
static double shot_ms, next_shot_ms; static int shot_seq;
/* HH_SHOTMS=n: a screenshot every n ms of wall time (text or graphics mode) */
static void shot_now(void)
{
    char nm[64]; snprintf(nm, sizeof nm, "shotms_%04d.ppm", shot_seq++);
    FILE *f = fopen(nm, "wb"); if (!f) return;
    if (g_video_mode == 3) {
        present_text();
        fprintf(f, "P6 640 400 255\n");
        for (int i = 0; i < 640 * 400; i++) { uint8_t o[3] = { (uint8_t)(text_px[i] >> 16), (uint8_t)(text_px[i] >> 8), (uint8_t)text_px[i] }; fwrite(o, 1, 3, f); }
    } else {
        fprintf(f, "P6 320 200 255\n");
        for (int i = 0; i < 320 * 200; i++) {
            const uint8_t *c = g_dac + MEM[0xa0000 + i] * 3;
            uint8_t o[3] = { (uint8_t)(c[0] << 2 | c[0] >> 4), (uint8_t)(c[1] << 2 | c[1] >> 4), (uint8_t)(c[2] << 2 | c[2] >> 4) };
            fwrite(o, 1, 3, f);
        }
    }
    fclose(f);
}

static void present(void)
{
    if (shot_ms > 0 && (now() - t_start) * 1000 >= next_shot_ms) { next_shot_ms += shot_ms; shot_now(); }
    if (g_video_mode == 3) { present_text(); t_last_present = now(); return; }
    static uint32_t px[320 * 200];
    const uint8_t *v = MEM + 0xa0000;
    uint32_t pal[256];
    for (int i = 0; i < 256; i++) {
        uint8_t r = g_dac[i * 3], g = g_dac[i * 3 + 1], b = g_dac[i * 3 + 2];
        pal[i] = 0xff000000u | (uint32_t)((r << 2 | r >> 4) << 16) | (uint32_t)((g << 2 | g >> 4) << 8) | (uint32_t)(b << 2 | b >> 4);
    }
    uint16_t st = (uint16_t)(g_crtc_start * 4);  /* CRTC display start (chain-4: in 4-byte units) */
    for (int i = 0; i < 320 * 200; i++) px[i] = pal[v[(uint16_t)(st + i)]];
    if (ren) {
        SDL_UpdateTexture(tex, NULL, px, 320 * 4);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
    }
    t_last_present = now();
}

static void shot(void)
{
    char nm[64]; snprintf(nm, sizeof nm, "shot_%05ld.ppm", frames);
    FILE *f = fopen(nm, "wb"); if (!f) return;
    fprintf(f, "P6 320 200 255\n");
    for (int i = 0; i < 320 * 200; i++) {
        const uint8_t *c = g_dac + MEM[0xa0000 + i] * 3;
        uint8_t o[3] = { (uint8_t)(c[0] << 2 | c[0] >> 4), (uint8_t)(c[1] << 2 | c[1] >> 4), (uint8_t)(c[2] << 2 | c[2] >> 4) };
        fwrite(o, 1, 3, f);
    }
    fclose(f);
}

static void do_halt(int code) { halt_code = code; longjmp(halt_jb, 1); }
static int carnage_halt_flag;

static void quit_all(void) { carnage_halt_flag = 1; longjmp(halt_jb, 2); }
static void pump(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (getenv("HH_EVDEBUG")) fprintf(stderr, "event %x\n", e.type);
        switch (e.type) {
        case SDL_QUIT: quit_all();
        case SDL_KEYDOWN: case SDL_KEYUP: {
            int down = e.type == SDL_KEYDOWN;
            if (down && e.key.keysym.scancode == 40 && (e.key.keysym.mod & KMOD_ALT)) {     /* Alt+Enter */
                if (!e.key.repeat) SDL_SetWindowFullscreen(win, (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                break;
            }
            int sc = set1(e.key.keysym.scancode);
            key_event(sc, down);                     /* repeats arrive as typematic make codes */
            if (down) {
                int sym = e.key.keysym.sym, a = 0;
                if (sym >= 32 && sym < 127) a = sym; else if (sym == 13 || sym == 27 || sym == 8) a = sym;
                bios_push(a, sc & 0x7f);
            }
            break; }
        case SDL_CONTROLLERDEVICEADDED: if (!pad) pad = SDL_GameControllerOpen(e.cdevice.which); break;
        case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP:
            pad_button(e.cbutton.button, e.type == SDL_CONTROLLERBUTTONDOWN); break;
        case SDL_CONTROLLERAXISMOTION: pad_axis(e.caxis.axis, e.caxis.value); break;
        }
    }
}

/* scripted keys for automated runs: "frame:+sc" / "frame:-sc" (rendered frames), or
 * "@ms:+sc" (milliseconds since start, for screens that are not game frames) */
static long last_ms_done = -1;
static void script_keys_ex(int timed)
{
    if (!keyscript) return;
    const char *p = keyscript;
    long ms = (long)((now() - t_start) * 1000);
    while (*p) {
        int at = *p == '@'; if (at) p++;
        long f = strtol(p, (char **)&p, 10);
        if (*p != ':') break;
        p++;
        int down = *p == '+'; p++;
        int sc = (int)strtol(p, (char **)&p, 16);
        if (timed && at && f > last_ms_done && f <= ms) key_event(sc, down);
        if (!timed && !at && f == frames) key_event(sc, down);
        if (*p == ',') p++;
    }
    if (timed) last_ms_done = ms;
}
static void script_keys(void) { script_keys_ex(0); }

static void run_timers(void)
{
    double t = now();
    int n = 0;
    while (t >= t_next_tick && n < 8) { mod_timer_tick(); t_next_tick += TICK; n++; }
    if (t > t_next_tick + 1.0) t_next_tick = t;           /* after a stall, don't race */
}

static void idle(void)
{
    script_keys_ex(1);
    pump();
    run_timers();
    if (now() - t_last_present >= 1.0 / 70) present();
    SDL_Delay(1);
}

/* called at the 27 Hz frame sync of the original's render routine */
static void frame_sync(void)
{
    present();
    frames++;
    if (shot_every && frames % shot_every == 0) shot();
    script_keys();
    if (max_frames && frames >= max_frames) { fprintf(stderr, "frame limit\n"); quit_all(); }
}

static void vsync(void)
{
    double t = now(), target = t_last_present + 1.0 / 70;
    if (target < t) target = t;
    while (now() < target) { script_keys_ex(1); pump(); run_timers(); SDL_Delay(1); }
    present();
}

static void delay(uint16_t ms)
{
    double end = now() + ms / 1000.0;
    do { script_keys_ex(1); pump(); run_timers(); if (now() - t_last_present >= 1.0 / 70) present(); SDL_Delay(1); } while (now() < end);
}

static int bios_ext = -1;
static int keypressed(void) { pump(); run_timers(); return bios_n > 0 || bios_ext >= 0; }
/* Crt.ReadKey: an extended key (ASCII 0) gives 0, then its scan code on the next call */
static int readkey(void)
{
    if (bios_ext >= 0) { int k = bios_ext; bios_ext = -1; return k; }
    while (!bios_n) idle();
    int k = bios_q[0] & 0xff, sc = bios_q[0] >> 8; memmove(bios_q, bios_q + 1, (size_t)--bios_n * 2);
    if (k == 0) bios_ext = sc;
    return k;
}
static void kb_bios(int on) { bios_mode = on; bios_n = 0; bios_ext = -1; }

static void fatal(const char *msg)
{
    fprintf(stderr, "Fatal: %s\n", msg);
    SDL_ShowSimpleMessageBox(0x10, "Halloween Harry", msg, win);
    do_halt(0xff);
}
static void runerror(int code) { char m[64]; snprintf(m, sizeof m, "Runtime error %d", code); fatal(m); }

/* ---- audio ---- */
static FILE *wav_out;                               /* HH_WAV: raw 16-bit stereo dump of the output */
static void audio_cb(void *u, Uint8 *stream, int len)
{
    (void)u; sb_render((int16_t *)stream, len / 4);
    if (wav_out) fwrite(stream, 1, (size_t)len, wav_out);
}
static void audio_lock(int on) { if (!adev) return; if (on) SDL_LockAudioDevice(adev); else SDL_UnlockAudioDevice(adev); }
static void no_joystick(void) { W(0xb984) = 0xffff; W(0xb986) = 0xffff; }
static void no_tick(void) {}
/* CARNAGE's end screen: shown until a key (or the window is closed) */
static void text_screen(const uint8_t *cells)
{
    mod_timer_tick = no_tick;
    g_text_mode();
    memcpy(MEM + 0xb8000, cells, 4000);
    MEM[0x450] = 0; MEM[0x451] = 23;               /* DOS prompt line below the screen */
    bios_n = 0; bios_mode = 1;
    present();
    if (max_frames || keyscript) return;            /* automated runs */
    while (!bios_n) idle();
}
static int sb_present(void) { return adev != 0; }
static void unported(const char *p) { fprintf(stderr, "(%s is not ported yet: stand-in used)\n", p); }
static void carnage_halt_cb(int code) { halt_code = code; longjmp(halt_jb, 3); }

int main(int argc, char **argv)
{
    const char *dir = NULL;
    int fullscreen = -1, scale = -1, demo = 0, opt_aspect = -1, opt_mode = -1;
    const char *single = NULL; char *cargs[17]; int nargs = 0; cargs[nargs++] = "carnage";
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-d") && i + 1 < argc) dir = argv[++i];
        else if (!strcmp(argv[i], "--demo")) demo = 1;
        else if (!strcmp(argv[i], "--fullscreen")) fullscreen = 1;
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--nocorrect")) opt_aspect = 0;
        else if (!strcmp(argv[i], "--original")) opt_mode = HH_ORIGINAL;
        else if (!strcmp(argv[i], "--enhanced")) opt_mode = HH_ENHANCED;
        else if (!strcmp(argv[i], "--mission") && i + 1 < argc) opt_mission = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--zone") && i + 1 < argc) opt_zone = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--module") && i + 1 < argc) single = argv[++i];
        else if (nargs < 16) cargs[nargs++] = argv[i];          /* passed to CARNAGE (SKIP, /C ...) */
    }
    /* the game folder: -d, else the executable's own folder if the game is there, else the
       current folder */
    if (!dir) {
        char *base = SDL_GetBasePath(); static char bdir[1024];
        dir = ".";
        if (base) {
            char probe[1100]; snprintf(probe, sizeof probe, "%sHARRY5.-0", base);
            FILE *f = fopen(probe, "rb");
            if (!f) { snprintf(probe, sizeof probe, "%sharry5.-0", base); f = fopen(probe, "rb"); }
            if (f) { fclose(f); snprintf(bdir, sizeof bdir, "%s", base); dir = bdir; }
            SDL_free(base);
        }
    }
    snprintf(g_datadir, sizeof g_datadir, "%s", dir);
    settings_load();                                    /* harryport.ini; the options override it */
    if (opt_mode >= 0) hh_cfg.mode = opt_mode;
    if (fullscreen < 0) fullscreen = hh_cfg.fullscreen;
    if (scale < 1) scale = hh_cfg.scale;
    aspect = opt_aspect >= 0 ? opt_aspect : hh_cfg.aspect;
    sb_set_hq(settings_audio_hq());
    if (getenv("HH_FRAMES")) max_frames = atol(getenv("HH_FRAMES"));
    if (getenv("HH_SHOT")) shot_every = atol(getenv("HH_SHOT"));
    if (getenv("HH_WAV")) wav_out = fopen(getenv("HH_WAV"), "wb");
    keyscript = getenv("HH_KEYS");
    if (getenv("HH_SHOTMS")) { shot_ms = atof(getenv("HH_SHOTMS")); next_shot_ms = shot_ms; }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1;
    }
    win = SDL_CreateWindow("Halloween Harry", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 320 * scale,
                           (aspect ? 240 : 200) * scale, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : NULL;
    if (!ren && win) ren = SDL_CreateRenderer(win, -1, 0);
    if (ren) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
        SDL_RenderSetLogicalSize(ren, 320, aspect ? 240 : 200);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 320, 200);
    }
    SDL_ShowCursor(0);
    SDL_AudioSpec want = { 0 }, have;
    want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024; want.callback = audio_cb;
    adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    sb_output_rate(adev ? have.freq : 44100); snd_lock_hook = audio_lock;
    if (adev) SDL_PauseAudioDevice(adev, 0);
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); break; }

    tp_idle_hook = idle; tp_delay_hook = delay; tp_readkey_hook = readkey; tp_keypressed_hook = keypressed;
    tp_runerror_hook = runerror; g_vsync_hook = vsync;
    g_fatal_hook = fatal; vf_fatal_hook = fatal; m_kb_bios_hook = kb_bios;
    e_joy_read_hook = no_joystick; e_speaker_hook = sb_speaker;
    m_frame_sync_hook = frame_sync; m_cfg_loaded_hook = cfg_loaded;

    carnage_exec = mod_exec; carnage_halt = carnage_halt_cb; carnage_text_screen = text_screen;
    mod_unported_hook = unported; fe_sb_probe_hook = sb_present;
    { FILE *t = fs_open("HARRY5.-0", "rb");
      if (!t) { const char *m = "HARRY5.-0 not found: use -d <Alien Carnage folder>";
                fprintf(stderr, "%s\n", m); SDL_ShowSimpleMessageBox(0x10, "Halloween Harry", m, win); return 1; }
      fclose(t); }
    t_next_tick = t_start = now();
    int j = setjmp(halt_jb);
    if (!j) {
        if (single || demo || opt_mission) {
            char a[64]; snprintf(a, sizeof a, "%s-RUN", demo ? "*DEMOMODE* " : "");
            halt_code = mod_exec(single ? single : "harry5.-0", a);
        } else carnage_main(nargs, cargs);
    }
    fprintf(stderr, "exit code %d (0x%02x)\n", halt_code, halt_code);
    SDL_Quit();
    return halt_code;
}
