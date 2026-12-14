/* The port's own settings, kept apart from HARRY.CFG (which keeps its DOS layout): a small text
 * file "harryport.ini" in the game folder, "key = value" lines, '#' comments.  Written with the
 * defaults (and comments) when it does not exist; keys it does not know are kept as they are.
 *
 *   mode        original | enhanced   Original = the DOS game exactly; Enhanced = the port's
 *                                     improvements (each one can also be switched by its own key)
 *   audio       original | enhanced   the Sound Blaster as it sounded (8-bit, 16 or 8 kHz) or the
 *                                     same music and effects mixed at the output rate (default:
 *                                     follows mode)
 *   fullscreen  0 | 1
 *   scale       auto | window size multiple (1-12)
 *   aspect      4:3 | square          the DOS 320x200 picture on a 4:3 screen, or square pixels
 *   filter      sharp | nearest | smooth   sharp = whole-pixel enlargement, then a smooth fit
 *   integer     0 | 1                 whole multiples of the picture only (black borders)
 *   vsync       0 | 1
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "settings.h"
#include "controls.h"
#include "decaf.h"
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
#include "files.h"

hh_settings hh_cfg = { HH_ENHANCED, -1, 0, 0, 1, HH_SHARP, 0, 1, -1, -1, -1, -1, -1, 1, -1, 0 };

static const char *FILE_NAME = "harryport.ini";
static const char *DEFAULT_TEXT =
    "# Halloween Harry / Alien Carnage port settings (HARRY.CFG keeps the game's own setup)\n"
    "#\n"
    "# mode: original = the DOS game exactly; enhanced = the port's improvements\n"
    "mode = enhanced\n"
    "# audio: original = the Sound Blaster's own 8-bit mixing; enhanced = mixed at full quality;\n"
    "#        auto = follow mode\n"
    "audio = auto\n"
    "# window: fullscreen 0/1, scale = auto or a window size multiple, aspect = 4:3 or square\n"
    "fullscreen = 0\n"
    "scale = auto\n"
    "aspect = 4:3\n"
    "# picture: filter = sharp (crisp pixels, smooth fit), nearest or smooth;\n"
    "#          integer = 1 keeps whole multiples only; vsync 0/1\n"
    "filter = sharp\n"
    "integer = 0\n"
    "vsync = 1\n"
    "# motion: framerate = high (smooth in-between pictures at the display's rate), 60 (the same,\n"
    "#         at most 60 a second) or original (the DOS game's 27); the game itself always runs\n"
    "#         at its 27 steps a second; auto = follow mode\n"
    "framerate = auto\n"
    "# runahead = 1 shows each step one frame early, taking back the delay the in-between\n"
    "#            pictures add (more CPU); 0 = off; auto = follow mode\n"
    "runahead = auto\n"
    "# text_screens = show: the DOS text title at start and the text end screen on quitting;\n"
    "#                skip: straight to the Apogee logo / back to the desktop; auto = follow mode\n"
    "text_screens = auto\n"
    "# fades = original (logos appear, dip and fade in again, as the DOS game does) or clean\n"
    "#         (logos fade up from black); auto = follow mode\n"
    "fades = auto\n"
    "# widescreen = off, fill (as wide as the window), or a shape: 16:9, 16:10, 21:9, ...\n"
    "#              (the play area grows to the sides); auto = 16:9 in enhanced mode, else off\n"
    "widescreen = auto\n"
    "# hud = on, off (the play area fills the screen), or overlay (play area to the bottom,\n"
    "#       HUD drawn over it)\n"
    "hud = on\n"
    "# menus = new (menus written with real text, from the liberty folder when it is there) or\n"
    "#         original (the DOS pictures); auto = new in enhanced mode\n"
    "menus = auto\n"
    "# branding = carnage (Alien Carnage, as this release) or halloween (Halloween Harry's own title\n"
    "#            pictures, from the liberty folder)\n"
    "branding = carnage\n"
    "# Decaf Mode: gentler movement (F12 switches it on and off while playing; never in demos)\n"
    "decaf = 0\n"
    "#   running speed in pixels a frame (the DOS game: 8), the first steps of a walk (8),\n"
    "#   falling: gravity in 16ths of a pixel a frame a frame (16) and top speed (15),\n"
    "#   the jetpack's lift at take-off, 0..15 (0), and holding brief taps until seen (0)\n"
    "decaf_run_speed = 6\n"
    "decaf_min_step = 4\n"
    "decaf_gravity = 10\n"
    "decaf_fall_max = 10\n"
    "decaf_launch_lift = 1\n"
    "decaf_tap_latch = 1\n"
    "#   frames standing still after the first step of a walk, so a short tap is one step\n"
    "decaf_step_pause = 1\n";

static char *trim(char *s)
{
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

static void apply(const char *k, const char *v)
{
    if (!strcmp(k, "mode")) hh_cfg.mode = !strcmp(v, "enhanced") ? HH_ENHANCED : HH_ORIGINAL;
    else if (!strcmp(k, "audio")) hh_cfg.audio_hq = !strcmp(v, "enhanced") ? 1 : !strcmp(v, "original") ? 0 : -1;
    else if (!strcmp(k, "fullscreen")) hh_cfg.fullscreen = atoi(v) != 0;
    else if (!strcmp(k, "scale")) { int n = atoi(v); hh_cfg.scale = n >= 1 && n <= 12 ? n : 0; }
    else if (!strcmp(k, "filter")) hh_cfg.filter = !strcmp(v, "nearest") ? HH_NEAREST : !strcmp(v, "smooth") ? HH_SMOOTH : HH_SHARP;
    else if (!strcmp(k, "integer")) hh_cfg.integer = atoi(v) != 0;
    else if (!strcmp(k, "vsync")) hh_cfg.vsync = atoi(v) != 0;
    else if (!strcmp(k, "framerate")) hh_cfg.framerate = !strcmp(v, "high") ? 1 : !strcmp(v, "60") ? 2 : !strcmp(v, "original") ? 0 : -1;
    else if (!strcmp(k, "runahead")) hh_cfg.runahead = !strcmp(v, "auto") ? -1 : atoi(v) != 0;
    else if (!strcmp(k, "text_screens")) hh_cfg.text_screens = !strcmp(v, "show") ? 1 : !strcmp(v, "skip") ? 0 : -1;
    else if (!strcmp(k, "fades")) hh_cfg.fades = !strcmp(v, "clean") ? 1 : !strcmp(v, "original") ? 0 : -1;
    else if (!strcmp(k, "widescreen")) {
        int a, b;
        if (!strcmp(v, "off") || !strcmp(v, "0")) hh_cfg.widescreen = 0;
        else if (!strcmp(v, "fill") || !strcmp(v, "1")) hh_cfg.widescreen = -2;
        else if (sscanf(v, "%d:%d", &a, &b) == 2 && a > 0 && b > 0) hh_cfg.widescreen = (double)a / b;
        else hh_cfg.widescreen = -1;
    }
    else if (!strcmp(k, "hud")) hh_cfg.hud = !strcmp(v, "off") || !strcmp(v, "0") ? 0 : !strcmp(v, "overlay") ? 2 : 1;
    else if (!strcmp(k, "menus")) hh_cfg.menus = !strcmp(v, "new") ? 1 : !strcmp(v, "original") ? 0 : -1;
    else if (!strcmp(k, "branding")) hh_cfg.branding = !strcmp(v, "halloween");
    else if (ctl_parse(k, v)) ;
    else if (!strcmp(k, "decaf")) decaf_on = atoi(v) != 0 || !strcmp(v, "on");
    else if (!strcmp(k, "decaf_run_speed")) decaf_cfg.run_speed = clampi(atoi(v), 1, 16);
    else if (!strcmp(k, "decaf_min_step")) decaf_cfg.min_step = clampi(atoi(v), 1, 16);
    else if (!strcmp(k, "decaf_gravity")) decaf_cfg.gravity = clampi(atoi(v), 1, 64);
    else if (!strcmp(k, "decaf_fall_max")) decaf_cfg.fall_max = clampi(atoi(v), 1, 15);
    else if (!strcmp(k, "decaf_launch_lift")) decaf_cfg.launch_lift = clampi(atoi(v), 0, 15);
    else if (!strcmp(k, "decaf_step_pause")) decaf_cfg.step_pause = clampi(atoi(v), 0, 10);
    else if (!strcmp(k, "decaf_tap_latch")) decaf_cfg.tap_latch = atoi(v) != 0;
    else if (!strcmp(k, "aspect")) hh_cfg.aspect = strcmp(v, "square") != 0;
}

void settings_load(void)
{
    char path[1100]; snprintf(path, sizeof path, "%s/%s", g_datadir, FILE_NAME);
    FILE *f = fopen(path, "r");
    if (!f) {
        f = fopen(path, "w");
        if (f) { fputs(DEFAULT_TEXT, f); fclose(f); }
        return;
    }
    char line[512], seen[2048] = " ";
    while (fgets(line, sizeof line, f)) {
        char *h = strchr(line, '#'); if (h) *h = 0;
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0;
        char *k = trim(line), *v = trim(eq + 1);
        for (char *p = k; *p; p++) *p = (char)tolower((unsigned char)*p);
        for (char *p = v; *p; p++) *p = (char)tolower((unsigned char)*p);
        apply(k, v);
        if (strlen(seen) + strlen(k) + 2 < sizeof seen) { strcat(seen, k); strcat(seen, " "); }
    }
    fclose(f);
    /* a file from an older version: add the settings it lacks (with their comments) */
    FILE *a = NULL;
    const char *p = DEFAULT_TEXT, *cstart = p;
    while (*p) {
        const char *e = strchr(p, '\n'); if (!e) e = p + strlen(p);
        if (*p != '#') {
            char k[64]; size_t n = 0;
            while (p + n < e && p[n] != ' ' && p[n] != '=' && n < 63) { k[n] = p[n]; n++; }
            k[n] = 0;
            char pat[70]; snprintf(pat, sizeof pat, " %s ", k);
            if (n && !strstr(seen, pat)) {
                if (!a) a = fopen(path, "a");
                if (a) fwrite(cstart, 1, (size_t)(e - cstart) + (*e ? 1 : 0), a);
            }
            cstart = *e ? e + 1 : e;
        }
        p = *e ? e + 1 : e;
    }
    if (a) fclose(a);
}

int settings_audio_hq(void) { return hh_cfg.audio_hq < 0 ? hh_cfg.mode == HH_ENHANCED : hh_cfg.audio_hq; }
int settings_high_fps(void) { return hh_cfg.framerate < 0 ? hh_cfg.mode == HH_ENHANCED : hh_cfg.framerate != 0; }
/* the most in-between pictures a second: 60 for framerate = 60, else as many as the display takes */
int settings_fps_cap(void) { return hh_cfg.framerate == 2 ? 60 : 300; }
int settings_runahead(void) { return hh_cfg.runahead < 0 ? hh_cfg.mode == HH_ENHANCED : hh_cfg.runahead; }
int settings_text_screens(void) { return hh_cfg.text_screens < 0 ? hh_cfg.mode != HH_ENHANCED : hh_cfg.text_screens; }
int settings_clean_fades(void) { return hh_cfg.fades < 0 ? hh_cfg.mode == HH_ENHANCED : hh_cfg.fades; }
double settings_widescreen(void) { return hh_cfg.widescreen == -1 ? (hh_cfg.mode == HH_ENHANCED ? 16.0 / 9 : 0) : hh_cfg.widescreen; }   /* (auto: 16:9 whatever the monitor) */
int settings_new_menus(void) { return hh_cfg.menus < 0 ? hh_cfg.mode == HH_ENHANCED : hh_cfg.menus; }

void settings_set(const char *key, const char *value)
{
    char path[1100]; snprintf(path, sizeof path, "%s/%s", g_datadir, FILE_NAME);
    FILE *f = fopen(path, "rb");
    char *old = NULL; long n = 0;
    if (f) {
        fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
        old = malloc((size_t)(n > 0 ? n : 0) + 1);
        if (old) { n = (long)fread(old, 1, (size_t)(n > 0 ? n : 0), f); old[n] = 0; }
        fclose(f);
    }
    if (!old) { old = malloc(1); if (!old) return; old[0] = 0; n = 0; }
    size_t cap = (size_t)n + strlen(key) + strlen(value) + 16;
    char *out = malloc(cap); if (!out) { free(old); return; }
    size_t o = 0; int done = 0;
    for (char *p = old; *p; ) {
        char *e = strchr(p, '\n'); size_t len = e ? (size_t)(e - p) + 1 : strlen(p);
        const char *q = p; while (*q == ' ' || *q == '\t') q++;
        size_t kl = strlen(key);
        int match = !done && *q != '#' && !strncmp(q, key, kl);
        if (match) { const char *r = q + kl; while (*r == ' ' || *r == '\t') r++; match = *r == '='; }
        if (match) {
            int crlf = len >= 2 && p[len - 2] == '\r';
            o += (size_t)sprintf(out + o, "%s = %s%s", key, value, crlf ? "\r\n" : "\n"); done = 1;
        } else { memcpy(out + o, p, len); o += len; }
        p += len;
    }
    if (!done) {
        if (o && out[o - 1] != '\n') out[o++] = '\n';
        o += (size_t)sprintf(out + o, "%s = %s\n", key, value);
    }
    f = fopen(path, "wb");
    if (f) { fwrite(out, 1, o, f); fclose(f); }
    free(old); free(out);
}
