/* Enhanced: the Game Options screen (HARRY0 with the new menus), in place of the DOS set-up's
 * picture of hot-keys.  Pages of up to seven options on the wordless CONFIG2 picture:
 *
 *   Sound   < Sound Blaster >      Up / Down choose a line, Left / Right (or Enter) change it,
 *   Music        On                PgUp / PgDn (shoulder buttons) turn the page, as do Left /
 *   ...                            Right on the page line; Esc (B, Start) saves and leaves.
 *          < Game 1/3 >
 *     Enter Select   Esc Exit
 *
 * The game's own settings go to HARRY.CFG as before (sound device, music, turbo, keys); the
 * port's go to harryport.ini (only the ones changed here) and take effect at once through
 * mn_apply_hook.  Layout (Paul's guide): rows 11 high at a 12 pixel pitch from y = 73, x 79..239;
 * the page line at y 160, the footer at y 182. */
#include <stdio.h>
#include <string.h>
#include "mem.h"
#include "units.h"
#include "sys.h"
#include "menus.h"
#include "settings.h"
#include "decaf.h"
#include "gfx.h"
#include "fe.h"
#include "snd.h"
#include "controls.h"

enum { O_SOUND, O_MUSIC, O_TURBO, O_DECAF, O_BRAND, O_KEYS, O_PAD,
       O_SCREEN, O_WIDE, O_HUD, O_FILTER, O_SCALING, O_VSYNC,
       O_FRAMERATE, O_RUNAHEAD, O_FADES, O_TEXT, O_AUDIO, O_COUNT };

static const struct { const char *label; const char *values[6]; } opt[O_COUNT] = {
    [O_SOUND]     = { "Sound",        { "Sound Blaster", "PC Speaker", "No Sound" } },
    [O_MUSIC]     = { "Music",        { "On", "Off" } },
    [O_TURBO]     = { "Turbo Mode",   { "Off", "On" } },
    [O_DECAF]     = { "Decaf Mode",   { "Off", "On" } },
    [O_BRAND]     = { "Branding",     { "Carnage", "Halloween" } },
    [O_KEYS]      = { "Keyboard",     { "Change" } },
    [O_PAD]       = { "Controller",   { "Change" } },
    [O_SCREEN]    = { "Window",       { NULL } },            /* 1x .. Nx, Fullscreen (value_name) */
    [O_WIDE]      = { "Widescreen",   { "Off", "16:9", "16:10", "21:9", "Fill" } },
    [O_HUD]       = { "HUD",          { "Classic", "Off", "Overlay" } },
    [O_FILTER]    = { "Filter",       { "Sharp", "Nearest", "Smooth" } },
    [O_SCALING]   = { "Integer Scaling", { "Off", "On" } },
    [O_VSYNC]     = { "Vsync",        { "Off", "On" } },
    [O_FRAMERATE] = { "Framerate",    { "Original", "60", "Display" } },
    [O_RUNAHEAD]  = { "Run-ahead",    { "Off", "On" } },
    [O_FADES]     = { "Fades",        { "Original", "Clean" } },
    [O_TEXT]      = { "Text Screens", { "Show", "Skip" } },
    [O_AUDIO]     = { "Audio",        { "Original", "Enhanced" } },
};
static const struct { const char *name; int n; int ids[7]; } all_pages[] = {
    { "Game",    6, { O_SOUND, O_MUSIC, O_TURBO, O_BRAND, O_KEYS, O_PAD } },
    { "Display", 6, { O_SCREEN, O_WIDE, O_HUD, O_FILTER, O_SCALING, O_VSYNC } },
    { "Extras",  6, { O_DECAF, O_FRAMERATE, O_RUNAHEAD, O_FADES, O_TEXT, O_AUDIO } },
};
#define NPAGES (int)(sizeof all_pages / sizeof all_pages[0])
/* the pages shown: all of them from the main menu; during play the sound card, music, turbo
   and key settings are left out (the game took them up when it started) */
static struct { const char *name; int n; int ids[7]; } pages[NPAGES];

static uint8_t *cfg;            /* HARRY.CFG in the module's data */
static int sb_ok;
static int changed[O_COUNT];
static const double wide_r[5] = { 0, 16.0 / 9, 16.0 / 10, 21.0 / 9, -2 };

static int nvalues(int id)
{
    if (id == O_SCREEN) return mn_scale_max + 1;
    int n = 0; while (n < 6 && opt[id].values[n]) n++; return n;
}
static const char *value_name(int id, int v)
{
    static char t[16];
    if (id != O_SCREEN) return opt[id].values[v];
    if (v >= mn_scale_max) return "Fullscreen";
    snprintf(t, sizeof t, "%dx", v + 1); return t;
}

static int get(int id)
{
    switch (id) {
    case O_SOUND: return cfg[0] == 2 ? 0 : cfg[0] == 0 ? 1 : 2;
    case O_MUSIC: return cfg[0] != 2 || cfg[3] ? 1 : 0;
    case O_TURBO: return cfg[0x33] != 0;
    case O_DECAF: return decaf_on != 0;
    case O_BRAND: return hh_cfg.branding != 0;
    case O_SCREEN: return hh_cfg.fullscreen || mn_scale_cur > mn_scale_max ? mn_scale_max : (mn_scale_cur < 1 ? 1 : mn_scale_cur) - 1;
    case O_WIDE: {
        double r = settings_widescreen();
        if (r == 0) return 0;
        if (r < 0) return 4;
        int best = 1;
        for (int i = 2; i < 4; i++) if ((r - wide_r[i]) * (r - wide_r[i]) < (r - wide_r[best]) * (r - wide_r[best])) best = i;
        return best; }
    case O_HUD: return hh_cfg.hud == 1 ? 0 : hh_cfg.hud == 0 ? 1 : 2;
    case O_FILTER: return hh_cfg.filter;
    case O_SCALING: return hh_cfg.integer != 0;
    case O_VSYNC: return hh_cfg.vsync != 0;
    case O_FRAMERATE: return !settings_high_fps() ? 0 : settings_fps_cap() == 60 ? 1 : 2;
    case O_RUNAHEAD: return settings_runahead();
    case O_FADES: return settings_clean_fades();
    case O_TEXT: return !settings_text_screens();
    case O_AUDIO: return settings_audio_hq();
    }
    return 0;
}

static int usable(int id, int v)                /* may this value be chosen? */
{
    if (id == O_SOUND && v == 0) return sb_ok && !cfg[0x30];
    if (id == O_MUSIC) return cfg[0] == 2;
    return 1;
}

static void set(int id, int v)
{
    switch (id) {
    case O_SOUND:
        if (v == 0) { if (cfg[0] != 2) cfg[3] = 0; cfg[0] = 2; }     /* music back on with the card */
        else { cfg[0] = v == 1 ? 0 : 4; cfg[3] = 1; }
        break;
    case O_MUSIC: cfg[3] = (uint8_t)(v != 0); break;
    case O_TURBO: cfg[0x33] = (uint8_t)v; break;
    case O_DECAF: decaf_on = v; break;
    case O_BRAND: hh_cfg.branding = mn_brand = v; mn_blit_pic("config_blank.pcx", 0, 66); break;
    case O_SCREEN:
        hh_cfg.fullscreen = v >= mn_scale_max;
        if (!hh_cfg.fullscreen) hh_cfg.scale = mn_scale_cur = v + 1;
        break;
    case O_WIDE: hh_cfg.widescreen = wide_r[v]; break;
    case O_HUD: hh_cfg.hud = v == 0 ? 1 : v == 1 ? 0 : 2; break;
    case O_FILTER: hh_cfg.filter = v; break;
    case O_SCALING: hh_cfg.integer = v; break;
    case O_VSYNC: hh_cfg.vsync = v; break;
    case O_FRAMERATE: hh_cfg.framerate = v == 0 ? 0 : v == 1 ? 2 : 1; break;
    case O_RUNAHEAD: hh_cfg.runahead = v; break;
    case O_FADES: hh_cfg.fades = v; break;
    case O_TEXT: hh_cfg.text_screens = !v; break;
    case O_AUDIO: hh_cfg.audio_hq = v; break;
    }
    changed[id] = 1;
    /* the main menu's song, kept playing, stops when sound or music is switched off */
    if (mn_music_kept && (id == O_SOUND || id == O_MUSIC) && (cfg[0] != 2 || cfg[3])) { snd_stop(); mn_music_kept = 0; }
    if (mn_apply_hook) mn_apply_hook();
}

static void save(void)                          /* the changed port settings into harryport.ini */
{
    static const char *const wide_s[5] = { "off", "16:9", "16:10", "21:9", "fill" };
    static const char *const hud_s[3] = { "on", "off", "overlay" };
    static const char *const filt_s[3] = { "sharp", "nearest", "smooth" };
    for (int id = 0; id < O_COUNT; id++) {
        if (!changed[id]) continue;
        int v = get(id);
        switch (id) {
        case O_DECAF: settings_set("decaf", v ? "1" : "0"); break;
        case O_BRAND: settings_set("branding", v ? "halloween" : "carnage"); break;
        case O_SCREEN: {
            settings_set("fullscreen", v >= mn_scale_max ? "1" : "0");
            char t[8]; snprintf(t, sizeof t, "%d", mn_scale_cur);
            if (v < mn_scale_max) settings_set("scale", t);
            break; }
        case O_WIDE: settings_set("widescreen", wide_s[v]); break;
        case O_HUD: settings_set("hud", hud_s[v]); break;
        case O_FILTER: settings_set("filter", filt_s[v]); break;
        case O_SCALING: settings_set("integer", v ? "1" : "0"); break;
        case O_VSYNC: settings_set("vsync", v ? "1" : "0"); break;
        case O_FRAMERATE: settings_set("framerate", v == 0 ? "original" : v == 1 ? "60" : "high"); break;
        case O_RUNAHEAD: settings_set("runahead", v ? "1" : "0"); break;
        case O_FADES: settings_set("fades", v ? "clean" : "original"); break;
        case O_TEXT: settings_set("text_screens", v ? "skip" : "show"); break;
        case O_AUDIO: settings_set("audio", v ? "enhanced" : "original"); break;
        }
    }
}

/* ---- drawing ---- */
#define ROW_Y(i)  (72 + 12 * (i))               /* the font's cell top (capitals from +2) */
#define LABEL_X   76
#define RIGHT     243                           /* the right arrow's right edge */
#define VAL_R     (RIGHT - mn_text_width(">") - 4)   /* the values' right edge */
static const uint8_t c_val[] = { 68, 75 }, c_sel[] = { 96, 102 }, c_dim[] = { 72, 77 }, c_foot[] = { 89, 93 };

static void draw(int page, int row)
{
    for (int y = 66; y < 200; y++) memset(MEM + 0xa0000 + y * 320, 0, 320);
    for (int i = 0; i < pages[page].n; i++) {
        int id = pages[page].ids[i], sel = i == row, v = get(id);
        int dim = !usable(id, v);
        mn_label(LABEL_X, ROW_Y(i), opt[id].label, sel, dim);
        const char *s = value_name(id, v);
        int x = VAL_R - mn_text_width(s);
        mn_text(x, ROW_Y(i), s, dim ? c_dim : sel ? c_sel : c_val, 2);
        if (sel && !dim && nvalues(id) > 1) {
            mn_text(x - 4 - mn_text_width("<"), ROW_Y(i), "<", c_sel, 2);
            mn_text(RIGHT - mn_text_width(">"), ROW_Y(i), ">", c_sel, 2);
        }
    }
    char t[40]; snprintf(t, sizeof t, "<  %s %d/%d  >", pages[page].name, page + 1, NPAGES);
    mn_text(159 - mn_text_width(t) / 2, 159, t, row == pages[page].n ? c_sel : c_val, 2);
    const char *f = "Enter Select   Esc Exit";
    mn_text(159 - mn_text_width(f) / 2, 181, f, c_foot, 2);
}

/* the next value of an option that may be chosen (d = +1 / -1), wrapping round */
static void step(int id, int d)
{
    int n = nvalues(id), v = get(id);
    if (n < 2) return;
    for (int k = 0; k < n; k++) {
        v = (v + d + n) % n;
        if (usable(id, v)) { set(id, v); return; }
    }
}

static void options(uint8_t *cfg_, int sb_ok_, int ingame);

/* ---- Keyboard / Controller: the bindings, on a plain black page ---- */
static const uint8_t c_title[] = { 112, 119 };
static void remap_draw(int pad, int row, int capture, const char *note)
{
    int first = pad ? A_FIRST_PAD : 0, n = A_COUNT - first;
    for (int y = 0; y < 200; y++) memset(MEM + 0xa0000 + y * 320, 0, 320);
    const char *t = pad ? "Controller" : "Keyboard";
    mn_text(159 - mn_text_width(t) / 2, 18, t, c_title, 2);
    int y0 = pad ? 36 : 30, pitch = pad ? 12 : 11;   /* (the keyboard's 12 rows at the guide's 11) */
    for (int i = 0; i <= n; i++) {
        int sel = i == row, y = y0 + pitch * i;
        if (i == n) { mn_label(LABEL_X, y + 3, "Reset to Defaults", sel, 0); break; }
        int a = first + i;
        mn_label(LABEL_X, y, ctl_action_name(a), sel, 0);
        const char *v = sel && capture ? "?"
                      : pad ? ctl_pad_name(ctl_pad[a]) : ctl_key_name(ctl_key_of(a, cfg));
        mn_text(VAL_R - mn_text_width(v), y, v, sel ? c_sel : c_val, 2);
    }
    if (pad) {                                  /* the fixed ones, for reference */
        static const char *const fixed[3][2] = { { "Move", "D-pad / Stick" }, { "Game Options", "Start" }, { "Quit", "Back" } };
        for (int i = 0; i < 3; i++) {
            int y = 136 + 10 * i;
            mn_text(LABEL_X, y, fixed[i][0], c_dim, 2);
            mn_text(VAL_R - mn_text_width(fixed[i][1]), y, fixed[i][1], c_dim, 2);
        }
    }
    if (capture) note = pad ? "Press a button" : "Press a key";
    if (note) mn_text(159 - mn_text_width(note) / 2, 167, note, c_sel, 2);
    const char *f = capture ? (pad ? "Back Cancel" : "Esc Cancel") : "Enter Change   Esc Back";
    mn_text(159 - mn_text_width(f) / 2, 181, f, c_foot, 2);
}

static void remap(int pad)
{
    int first = pad ? A_FIRST_PAD : 0, n = A_COUNT - first, row = 0;
    const char *note = NULL;
    remap_draw(pad, row, 0, NULL);
    for (;;) {
        int k = tp_readkey(), ext = 0;
        if (k == 0) ext = tp_readkey();
        if (k == 27) break;
        note = NULL;
        if (ext == 0x48) row = row > 0 ? row - 1 : n;
        else if (ext == 0x50) row = row < n ? row + 1 : 0;
        else if (k == 13 || ext == 0x4d) {
            if (row == n) { if (pad) ctl_reset_pad(); else ctl_reset_keys(); note = "Defaults restored"; }
            else {
                int a = first + row;
                remap_draw(pad, row, 1, NULL);
                mn_captured = -1; mn_capture = pad ? 2 : 1;
                while (mn_captured == -1) tp_idle();
                mn_capture = 0;
                int c = mn_captured;
                while (tp_keypressed()) tp_readkey();       /* (the key's own BIOS code) */
                if (c == -2) note = NULL;                    /* cancelled */
                else if (pad && !ctl_pad_bindable(c)) note = "That button is fixed";
                else if (!pad && ctl_key_reserved(c)) note = "That key is reserved";
                else if (pad) ctl_bind_pad(a, c);
                else ctl_bind_key(a, c, cfg);
            }
        }
        else continue;
        remap_draw(pad, row, 0, note);
    }
    ctl_save();
}

void mn_options(uint8_t *cfg_, int sb_ok_, void (*controls)(void), int ingame)
{
    (void)controls;
    options(cfg_, sb_ok_, ingame);
}

static void options(uint8_t *cfg_, int sb_ok_, int ingame)
{
    cfg = cfg_; sb_ok = sb_ok_;
    for (int p = 0; p < NPAGES; p++) {
        pages[p].name = all_pages[p].name; pages[p].n = 0;
        for (int i = 0; i < all_pages[p].n; i++) {
            int id = all_pages[p].ids[i];
            if (ingame && (id == O_SOUND || id == O_MUSIC || id == O_TURBO)) continue;
            pages[p].ids[pages[p].n++] = id;
        }
    }
    memset(changed, 0, sizeof changed);
    int page = 0, row = 0;
    mn_pad_menu = 1;
    draw(page, row);                    /* (the caller has loaded the picture with the screen off) */
    if (ingame) g_screen(1);
    else { fe_fade_out(); g_screen(1); fe_fade_in(); }
    for (;;) {
        int k = tp_readkey(), ext = 0;
        if (k == 0) ext = tp_readkey();
        int n = pages[page].n, on_page = row == n, id = on_page ? -1 : pages[page].ids[row];
        if (k == 27) break;
        if (ext == 0x48) row = row > 0 ? row - 1 : n;
        else if (ext == 0x50) row = row < n ? row + 1 : 0;
        else if (ext == 0x49 || ext == 0x51 || (on_page && (ext == 0x4b || ext == 0x4d || k == 13))) {
            page = (page + (ext == 0x49 || ext == 0x4b ? NPAGES - 1 : 1)) % NPAGES;
            if (row > pages[page].n || on_page) row = pages[page].n;
        }
        else if ((id == O_KEYS || id == O_PAD) && (k == 13 || ext == 0x4d)) {
            remap(id == O_PAD);
            for (int y = 0; y < 200; y++) memset(MEM + 0xa0000 + y * 320, 0, 320);
            mn_blit_pic("config_blank.pcx", 0, 66);
        }
        else if (id >= 0 && (ext == 0x4d || k == 13)) step(id, 1);
        else if (id >= 0 && ext == 0x4b) step(id, -1);
        else continue;
        draw(page, row);
    }
    mn_pad_menu = 0;
    save();
    if (!ingame) fe_fade_out();
}

/* during play (m_ingame_options has the picture loaded, the screen off, the BIOS keyboard) */
void mn_options_ingame(void)
{
    mn_options(LP(DSEG, U.cfg), 0, NULL, 1);
}
