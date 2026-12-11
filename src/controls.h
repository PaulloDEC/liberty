/* Enhanced: the player's key and controller bindings (Game Options > Keyboard / Controller).
 *
 * The DOS game reads its six movement / fire / thrust keys from HARRY.CFG and has the others
 * fixed (Space next weapon, PgUp / PgDn look).  In Enhanced the game's keyboard handler is fed
 * "logical" codes instead of the keys pressed: the six get codes no keyboard sends (70h..75h,
 * which in_poll reads when in_vkeys is set), the fixed ones their own codes; a key bound to an
 * action sends that action's code, a key whose own code belongs to a moved action sends nothing,
 * anything else passes through.  So any key can do anything without two actions sharing a code.
 * Original mode is untouched (HARRY.CFG's keys, the DOS layout). */
#ifndef CONTROLS_H
#define CONTROLS_H
#include <stdint.h>

/* the six's codes: 70h.. (not 60h: 60h's release, E0h, is the keyboard's extended-key prefix
   and was dropped, leaving Move Left held) */
#define CTL_VBASE 0x70
enum { A_LEFT, A_RIGHT, A_UP, A_DOWN, A_FIRE, A_THRUST, A_WEAPON, A_LOOKUP, A_LOOKDOWN, A_QSAVE, A_QLOAD, A_COUNT };
/* A_QSAVE / A_QLOAD are the port's own (quicksave.c): the platform takes them, the game never sees them */
#define A_FIRST_PAD A_FIRE                 /* the controller binds fire onwards (d-pad / stick move) */

/* controller buttons as SDL numbers them, plus the triggers */
enum { PB_A = 0, PB_B = 1, PB_X = 2, PB_Y = 3, PB_BACK = 4, PB_START = 6, PB_LSTICK = 7, PB_RSTICK = 8,
       PB_LB = 9, PB_RB = 10, PB_UP = 11, PB_DOWN = 12, PB_LEFT = 13, PB_RIGHT = 14, PB_LT = 15, PB_RT = 16,
       PB_COUNT = 17 };

extern int ctl_key[A_COUNT];   /* 7-bit set-1 scancodes; -1: not set (the six: HARRY.CFG's) */
extern int ctl_pad[A_COUNT];   /* buttons for A_FIRE..; -1: none */
extern int in_vkeys;           /* input.c: in_poll reads the six at 60h+ (Enhanced) */

const char *ctl_action_name(int a);
const char *ctl_key_name(int sc);
const char *ctl_pad_name(int b);
int ctl_key_of(int a, const uint8_t *cfg);   /* the key now doing action a */
int ctl_logical(int a);                       /* the code the game is given for action a */
int ctl_key_reserved(int sc);                 /* Esc, F-keys, P, 1-7 ...: not bindable */
int ctl_pad_bindable(int b);
/* a key / button pressed in play: the logical code to send (0: nothing); keys are 7-bit */
int ctl_translate_key(int sc, const uint8_t *cfg);
int ctl_pad_action(int b);                    /* the action on button b, or -1 */
int ctl_key_action(int sc, const uint8_t *cfg);   /* the action on key sc (7-bit), or -1 */
void ctl_bind_key(int a, int sc, const uint8_t *cfg);   /* (another action on that key swaps) */
void ctl_bind_pad(int a, int b);
void ctl_reset_keys(void);
void ctl_reset_pad(void);
void ctl_save(void);                          /* harryport.ini */
int ctl_parse(const char *k, const char *v);  /* settings.c: 1 if it was a binding */
#endif
