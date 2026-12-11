/* Enhanced: key and controller bindings (see controls.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "controls.h"
#include "settings.h"

int ctl_key[A_COUNT] = { -1, -1, -1, -1, -1, -1, 0x39, 0x49, 0x51, 0x3f, 0x43 };
static const int pad_default[A_COUNT] = { -1, -1, -1, -1, PB_A, PB_B, PB_X, PB_LT, PB_RT, PB_LB, PB_RB };
int ctl_pad[A_COUNT] = { -1, -1, -1, -1, PB_A, PB_B, PB_X, PB_LT, PB_RT, PB_LB, PB_RB };
static const int fixed_code[A_COUNT] = { 0, 0, 0, 0, 0, 0, 0x39, 0x49, 0x51, 0, 0 };
static const char *const ini_name[A_COUNT] = { "left", "right", "up", "down", "fire", "thrust", "weapon", "lookup", "lookdown", "quicksave", "quickload" };
static const char *const act_name[A_COUNT] = { "Move Left", "Move Right", "Up", "Down", "Fire", "Thrust",
                                               "Next Weapon", "Look Up", "Look Down", "Quicksave", "Quickload" };

const char *ctl_action_name(int a) { return a >= 0 && a < A_COUNT ? act_name[a] : "?"; }

static const char *const key_names[0x60] = {
    [0x01] = "Esc", [0x02] = "1", [0x03] = "2", [0x04] = "3", [0x05] = "4", [0x06] = "5", [0x07] = "6",
    [0x08] = "7", [0x09] = "8", [0x0a] = "9", [0x0b] = "0", [0x0c] = "-", [0x0d] = "=", [0x0e] = "Backspace",
    [0x0f] = "Tab", [0x10] = "Q", [0x11] = "W", [0x12] = "E", [0x13] = "R", [0x14] = "T", [0x15] = "Y",
    [0x16] = "U", [0x17] = "I", [0x18] = "O", [0x19] = "P", [0x1a] = "[", [0x1b] = "]", [0x1c] = "Enter",
    [0x1d] = "Ctrl", [0x1e] = "A", [0x1f] = "S", [0x20] = "D", [0x21] = "F", [0x22] = "G", [0x23] = "H",
    [0x24] = "J", [0x25] = "K", [0x26] = "L", [0x27] = ";", [0x28] = "'", [0x29] = "`", [0x2a] = "Left Shift",
    [0x2b] = "\\", [0x2c] = "Z", [0x2d] = "X", [0x2e] = "C", [0x2f] = "V", [0x30] = "B", [0x31] = "N",
    [0x32] = "M", [0x33] = ",", [0x34] = ".", [0x35] = "/", [0x36] = "Right Shift", [0x37] = "Keypad *",
    [0x38] = "Alt", [0x39] = "Space", [0x3a] = "Caps Lock", [0x3b] = "F1", [0x3c] = "F2", [0x3d] = "F3",
    [0x3e] = "F4", [0x3f] = "F5", [0x40] = "F6", [0x41] = "F7", [0x42] = "F8", [0x43] = "F9", [0x44] = "F10",
    [0x45] = "Num Lock", [0x46] = "Scroll Lock", [0x47] = "Home", [0x48] = "Up", [0x49] = "PgUp",
    [0x4a] = "Keypad -", [0x4b] = "Left", [0x4c] = "Keypad 5", [0x4d] = "Right", [0x4e] = "Keypad +",
    [0x4f] = "End", [0x50] = "Down", [0x51] = "PgDn", [0x52] = "Insert", [0x53] = "Delete",
    [0x57] = "F11", [0x58] = "F12",
};
const char *ctl_key_name(int sc)
{
    static char t[16];
    if (sc > 0 && sc < 0x60 && key_names[sc]) return key_names[sc];
    if (sc < 0) return "None";
    snprintf(t, sizeof t, "Key %02X", sc); return t;
}

static const char *const pad_names[PB_COUNT] = {
    [PB_A] = "A", [PB_B] = "B", [PB_X] = "X", [PB_Y] = "Y", [PB_BACK] = "Back", [5] = "Guide",
    [PB_START] = "Start", [PB_LSTICK] = "Left Stick", [PB_RSTICK] = "Right Stick", [PB_LB] = "LB",
    [PB_RB] = "RB", [PB_UP] = "D-pad Up", [PB_DOWN] = "D-pad Down", [PB_LEFT] = "D-pad Left",
    [PB_RIGHT] = "D-pad Right", [PB_LT] = "LT", [PB_RT] = "RT",
};
const char *ctl_pad_name(int b) { return b >= 0 && b < PB_COUNT && pad_names[b] ? pad_names[b] : "None"; }

int ctl_key_reserved(int sc)
{
    /* Esc (quit), F1 / F2 / F3 / F10 / F12, P (pause), T (turbo), M (music), R (radar),
       J (joystick), 1-7 (weapons); F4-F9 and F11 are free */
    return sc <= 0x01 || (sc >= 0x02 && sc <= 0x08) || (sc >= 0x3b && sc <= 0x3d) || sc == 0x44 || sc == 0x58
        || sc == 0x19 || sc == 0x14 || sc == 0x32 || sc == 0x13 || sc == 0x24 || sc >= 0x60;
}
int ctl_pad_bindable(int b)
{
    return b == PB_A || b == PB_B || b == PB_X || b == PB_Y || b == PB_LB || b == PB_RB || b == PB_LT
        || b == PB_RT || b == PB_LSTICK || b == PB_RSTICK;
}

int ctl_key_of(int a, const uint8_t *cfg)
{
    if (ctl_key[a] >= 0) return ctl_key[a];
    if (a < 6 && cfg) return cfg[0x2a + a] & 0x7f;
    return -1;
}
int ctl_logical(int a) { return a < 6 ? CTL_VBASE + a : fixed_code[a]; }
int ctl_key_action(int sc, const uint8_t *cfg)
{
    sc &= 0x7f;
    for (int a = 0; a < A_COUNT; a++) if (ctl_key_of(a, cfg) == sc) return a;
    return -1;
}

int ctl_translate_key(int sc, const uint8_t *cfg)
{
    sc &= 0x7f;
    for (int a = 0; a < A_COUNT; a++)
        if (ctl_key_of(a, cfg) == sc) return ctl_logical(a);
    for (int a = 0; a < A_COUNT; a++)
        if (fixed_code[a] == sc) return 0;            /* that action has moved to another key */
    return sc;
}

int ctl_pad_action(int b)
{
    for (int a = A_FIRST_PAD; a < A_COUNT; a++) if (ctl_pad[a] == b && b >= 0) return a;
    return -1;
}

void ctl_bind_key(int a, int sc, const uint8_t *cfg)
{
    int old = ctl_key_of(a, cfg);
    for (int o = 0; o < A_COUNT; o++)
        if (o != a && ctl_key_of(o, cfg) == sc) ctl_key[o] = old;       /* swap */
    ctl_key[a] = sc;
    for (int o = 0; o < A_COUNT; o++) if (ctl_key[o] < 0) ctl_key[o] = ctl_key_of(o, cfg);   /* fix them all */
}
void ctl_bind_pad(int a, int b)
{
    int old = ctl_pad[a];
    for (int o = A_FIRST_PAD; o < A_COUNT; o++) if (o != a && ctl_pad[o] == b) ctl_pad[o] = old;
    ctl_pad[a] = b;
}

void ctl_reset_keys(void)
{
    static const int def[A_COUNT] = { 0x4b, 0x4d, 0x48, 0x50, 0x1d, 0x38, 0x39, 0x49, 0x51, 0x3f, 0x43 };
    for (int a = 0; a < A_COUNT; a++) ctl_key[a] = def[a];
}
void ctl_reset_pad(void) { memcpy(ctl_pad, pad_default, sizeof ctl_pad); }

void ctl_save(void)
{
    char k[24], v[16];
    for (int a = 0; a < A_COUNT; a++) {
        if (ctl_key[a] >= 0) {
            snprintf(k, sizeof k, "key_%s", ini_name[a]); snprintf(v, sizeof v, "%02x", ctl_key[a]);
            settings_set(k, v);
        }
        if (a >= A_FIRST_PAD) {
            snprintf(k, sizeof k, "pad_%s", ini_name[a]);
            const char *n = ctl_pad[a] < 0 ? "none" : ctl_pad_name(ctl_pad[a]);
            char low[16]; int i = 0;
            for (; n[i] && i < 15; i++) low[i] = (char)(n[i] == ' ' ? '_' : n[i] >= 'A' && n[i] <= 'Z' ? n[i] + 32 : n[i]);
            low[i] = 0;
            settings_set(k, low);
        }
    }
}

int ctl_parse(const char *k, const char *v)
{
    for (int a = 0; a < A_COUNT; a++) {
        if (!strncmp(k, "key_", 4) && !strcmp(k + 4, ini_name[a])) {
            char *e; long sc = strtol(v, &e, 16);
            ctl_key[a] = (e != v && sc > 0 && sc < 0x60 && !ctl_key_reserved((int)sc)) ? (int)sc : (a < 6 ? -1 : fixed_code[a]);
            return 1;
        }
        if (!strncmp(k, "pad_", 4) && !strcmp(k + 4, ini_name[a]) && a >= A_FIRST_PAD) {
            ctl_pad[a] = -1;
            for (int b = 0; b < PB_COUNT; b++) {
                const char *n = pad_names[b]; if (!n) continue;
                char low[16]; int i = 0;
                for (; n[i] && i < 15; i++) low[i] = (char)(n[i] == ' ' ? '_' : n[i] >= 'A' && n[i] <= 'Z' ? n[i] + 32 : n[i]);
                low[i] = 0;
                if (!strcmp(v, low) && ctl_pad_bindable(b)) ctl_pad[a] = b;
            }
            return 1;
        }
    }
    return 0;
}
