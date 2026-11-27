/* HARRY5 DGROUP variables (offsets as in the original; see port/tools/ds_h5.txt). */
#ifndef H5VARS_H
#define H5VARS_H
#include "mem.h"

/* --- actors: 110 slots of 128 bytes at DS:3BCE (slot 0 unused; GMF actors load into 1..n) */
#define ACTORS_OFF   0x3bce
#define ACTOR_MAX    0x6e
/* --- projectiles / player: 26 slots of 128 bytes at DS:734E; slot 0 is the player */
#define SHOTS_OFF    0x734e
#define SHOT_MAX     0x19
#define REC_SIZE     0x80
#define ACT(i)       (ACTORS_OFF + (uint16_t)(i) * REC_SIZE)
#define SHOT(i)      (SHOTS_OFF + (uint16_t)(i) * REC_SIZE)
/* record fields (byte offsets) */
#define R_TYPE  0x00   /* byte */
#define R_X     0x01   /* int16 */
#define R_Y     0x03   /* int16 */
#define R_0B    0x0b   /* word  sprite frame index */
#define R_0D    0x0d   /* byte  (spawn arg) */
#define R_0E    0x0e   /* word  (spawn arg) */
#define R_1F    0x1f   /* word  trigger width  (type 32h zones) */
#define R_21    0x21   /* word  trigger height (type 32h zones) */
#define R_10    0x10   /* byte  mirror (draw flipped) */
#define R_11    0x11   /* byte  hit-flash colour (0 = normal); cleared every other frame */
#define R_13    0x13   /* word  per-record frame counter; drawn only when > 1 */
#define R_23    0x23   /* byte  hidden / ignored by player overlap test */
#define R_2E    0x2e   /* byte  (shot spawn arg) */

/* sprite frame descriptors: 21-byte records at DS:C396 (512 entries) */
#define FRAME(f)      (0xc396 + (uint16_t)(f) * 21)
#define FRAME_LOADED(f) B(FRAME(f) + 0)
#define FRAME_PTR(f)  DW(FRAME(f) + 1)     /* far ptr to (w, h, pixels) in the heap */
#define FRAME_FOFS(f) DW(FRAME(f) + 0x11)  /* offset of the sprite in HARRY.HSB */
#define frame_count   W(0xf2ca)
#define frame_hits    DW(0x0eb8)
#define FRAME_W(f)    W(FRAME(f) + 5)
#define FRAME_H(f)    W(FRAME(f) + 7)
#define FRAME_BX2(f)  B(FRAME(f) + 0x0d)   /* bbox right  */
#define FRAME_BX1(f)  B(FRAME(f) + 0x0e)   /* bbox left   */
#define FRAME_BY2(f)  B(FRAME(f) + 0x0f)   /* bbox bottom */
#define FRAME_BY1(f)  B(FRAME(f) + 0x10)   /* bbox top    */
#define player_frame  W(0x7359)
#define touched_actor W(0x054e)            /* slot found by e_player_touches() */

#define actor_iter      W(0x8156)    /* global loop index used by actor passes */
#define last_spawn      B(0x99ba)
/* player record (slot 0 of the shot table) */
#define PL       SHOTS_OFF
#define PL_B(o)  B(PL + (o))
#define PL_W(o)  W(PL + (o))
#define PL_I(o)  I(PL + (o))
/* input flags built by in_poll() */
#define in_left   B(0xac5a)
#define in_right  B(0xac5b)
#define in_up     B(0xac5c)
#define in_down   B(0xac5d)
#define in_fire   B(0xac5e)
#define in_thrust B(0xac5f)
#define idle_timer W(0x18ec)    /* slot index of last spawned actor/shot */
#define player_x        I(0x734f)
#define player_y        I(0x7351)
#define cam_x           I(0x055e)
#define cam_y           I(0x0560)
#define cam_ylimit      I(0x0002)    /* max camera y (set at map load) */
#define map_bgmode      B(0x0112)
#define tileflags(t)    B(0x8050 + (t))
#define player_state    B(0x98ac)
#define weapon          B(0x989e)

/* layer records {w, h, scrollx, scrolly, seg}: background (parallax) and foreground */
#define BGL_W   W(0xf2ea)
#define BGL_H   W(0xf2ec)
#define BGL_SX  W(0xf2ee)
#define BGL_SY  W(0xf2f0)
#define BGL_SEG W(0xf2f2)
#define FGL_W   W(0xf2f4)
#define FGL_H   W(0xf2f6)
#define FGL_SX  W(0xf2f8)
#define FGL_SY  W(0xf2fa)
#define FGL_SEG W(0xf2fc)
#define screen_buf0 DW(0xf2e2)       /* far ptr, 64K */
#define screen_buf1 DW(0xf2e6)       /* far ptr, 64K: holds MISSIONn.CHR tile graphics during play */
#endif
#ifndef H5VARS_EXTRA
#define H5VARS_EXTRA
#define difficulty  SB(0x055c)   /* <0 easy, 0 normal, >0 hard (scales damage) */
#define score       L(0x98a6)
#define health      I(0x989c)
#define invuln      W(0x9898)
#define fuel_       B(0x98a4)
#define lives       B(0x0553)
#endif
