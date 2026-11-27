/* Real-mode memory model shared by all ported HARRY5 code.
 * DGROUP (DS) and the Turbo Pascal heap live in MEM exactly as in the DOS program, so far pointers,
 * the resume file (raw DS dump) and differential tests against the original all work unchanged. */
#ifndef MEM_H
#define MEM_H
#include <stdint.h>
#include <string.h>

#define MEM_SIZE (0x100000 + 0x10000)   /* 1 MB + 64 KB guard for seg:off wrap past FFFF:xxxx */
extern uint8_t MEM[MEM_SIZE];
extern uint16_t DSEG;                    /* DGROUP segment */

static inline uint8_t *LP(uint16_t seg, uint16_t off) { return MEM + ((uint32_t)seg << 4) + off; }
static inline uint8_t *FP(uint32_t farptr) { return LP((uint16_t)(farptr >> 16), (uint16_t)farptr); }
#define DSP(off) LP(DSEG, (uint16_t)(off))
#define B(off)   (*(uint8_t  *)DSP(off))
#define SB(off)  (*(int8_t   *)DSP(off))
#define W(off)   (*(uint16_t *)DSP(off))
#define I(off)   (*(int16_t  *)DSP(off))
#define L(off)   (*(int32_t  *)DSP(off))
#define DW(off)  (*(uint32_t *)DSP(off))

/* Scratch segment for C-side temporaries that must be addressable as far pointers (the original
 * kept them on its stack).  Lies outside conventional memory, so it never aliases game state. */
#define SCRATCH_SEG 0xe000u
#define SCRATCH(off) (((uint32_t)SCRATCH_SEG << 16) | (uint16_t)(off))

/* Turbo Pascal semantics helpers */
static inline int16_t tp_div(int16_t a, int16_t b) { return (int16_t)(a / b); }   /* idiv truncates */
static inline int16_t tp_mod(int16_t a, int16_t b) { return (int16_t)(a % b); }
#endif
