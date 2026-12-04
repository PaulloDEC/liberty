/* HARRY5 keyboard ISR (unit 14b1) and input poll (unit 104b). */
#include "h5vars.h"
#include "input.h"
#include "units.h"
#include "controls.h"

#define KEYS     U.keys      /* 128 key counters, written by the ISR */
#define KEYSNAP  U.keysnap   /* copy of KEYS (plus 128 following bytes) used by the next poll */
#define keys_held B(U.keys_held)
#define last_scan B(U.last_scan)

void (*kb_emergency_exit_hook)(void);
int in_vkeys;               /* Enhanced: the six keys come as CTL_VBASE+ (controls.h), in the game
                               (HARRY5) only: the front-end programs share this poll */
extern int m_game_running;

/* s14b1_0021: INT 9 handler, fed one set-1 scancode at a time by the platform layer. */
void kb_isr(uint8_t sc)
{
    if (sc != 0xe0 && sc != 0xff) {
        last_scan = sc;
        uint16_t k = (uint16_t)(KEYS + (sc & 0x7f));
        if (sc & 0x80) {
            B(k) = 0;
            if (keys_held) keys_held--;
        } else {
            uint8_t old = B(k);
            uint8_t n = (uint8_t)(old + 1);
            B(k) = n ? n : 0x80;
            if (old == 0) keys_held++;
        }
    }
    if (B(KEYS + 0x38) && B(KEYS + 0x10) && kb_emergency_exit_hook) kb_emergency_exit_hook();  /* Alt+Q */
}

/* s104b_000d: build this frame's input flags (AC5A..AC61) from the key snapshot (previous poll)
 * and, in joystick mode, the joystick state at B988..B98F. */
void in_poll(void)
{
    if (B(U.demo) == 0) {
        for (int i = 0; i < 8; i++) B(U.inputs + i) = 0;
        if (B(U.cfg + 1) == 1)
            for (int i = 0; i < 8; i++) B(U.inputs + i) = B(U.joyin + i);
        for (int i = 0; i < 6; i++) {                  /* L R U D fire thrust */
            uint8_t code = in_vkeys && m_game_running ? (uint8_t)(CTL_VBASE + i) : B(U.cfg + 0x2a + i);
            B(U.inputs + i) = (B(U.inputs + i) != 0 || B(KEYSNAP + code) != 0) ? 1 : 0;
        }
        if (B(U.swap)) { uint8_t t = B(U.inputs + 4); B(U.inputs + 4) = B(U.inputs + 5); B(U.inputs + 5) = t; }
    }
    memmove(DSP(KEYSNAP), DSP(KEYS), 0x100);
}
