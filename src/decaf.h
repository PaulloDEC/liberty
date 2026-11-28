#ifndef DECAF_H
#define DECAF_H
#include <stdint.h>
/* Decaf Mode (decaf.c) */
typedef struct {
    int run_speed;      /* px per frame once running (DOS: 8) */
    int min_step;       /* px for the first two frames of a walk (DOS: 8) */
    int gravity;        /* fall acceleration, 1/16 px per frame per frame (DOS: 16) */
    int fall_max;       /* top fall speed, px per frame (DOS: 15) */
    int launch_lift;    /* the jetpack's lift at take-off, 0..15 (DOS: 0; climbs lift / 3 px) */
    int tap_latch;      /* hold brief key taps until a frame has seen them */
    int step_pause;     /* frames without movement after the first step of a walk */
} decaf_tune;
extern decaf_tune decaf_cfg;
extern int decaf_on;                /* the switch (F12 / harryport.ini decaf) */
int decaf_active(void);             /* on, and not in a demo */
void decaf_before(void);
void decaf_after(void);
int decaf_walk_now(void);
int decaf_fall_now(void);
void decaf_jet_pre(void);
void decaf_walk(int8_t dir, uint16_t animvar, uint8_t mirror, uint8_t held);
void decaf_fall(void);
void decaf_save(void *buf);
void decaf_restore(const void *buf);
int decaf_state_size(void);
#endif
