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
 *   scale       window size multiple (1-8)
 *   aspect      4:3 | square          the DOS 320x200 picture on a 4:3 screen, or square pixels
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "settings.h"
#include "files.h"

hh_settings hh_cfg = { HH_ORIGINAL, -1, 0, 3, 1 };

static const char *FILE_NAME = "harryport.ini";
static const char *DEFAULT_TEXT =
    "# Halloween Harry / Alien Carnage port settings (HARRY.CFG keeps the game's own setup)\n"
    "#\n"
    "# mode: original = the DOS game exactly; enhanced = the port's improvements\n"
    "mode = original\n"
    "# audio: original = the Sound Blaster's own 8-bit mixing; enhanced = mixed at full quality;\n"
    "#        auto = follow mode\n"
    "audio = auto\n"
    "# window: fullscreen 0/1, scale = window size multiple, aspect = 4:3 or square\n"
    "fullscreen = 0\n"
    "scale = 3\n"
    "aspect = 4:3\n";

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
    else if (!strcmp(k, "scale")) { int n = atoi(v); if (n >= 1 && n <= 8) hh_cfg.scale = n; }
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
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char *h = strchr(line, '#'); if (h) *h = 0;
        char *eq = strchr(line, '='); if (!eq) continue;
        *eq = 0;
        char *k = trim(line), *v = trim(eq + 1);
        for (char *p = k; *p; p++) *p = (char)tolower((unsigned char)*p);
        for (char *p = v; *p; p++) *p = (char)tolower((unsigned char)*p);
        apply(k, v);
    }
    fclose(f);
}

int settings_audio_hq(void) { return hh_cfg.audio_hq < 0 ? hh_cfg.mode == HH_ENHANCED : hh_cfg.audio_hq; }
