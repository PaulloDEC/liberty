#ifndef MODULES_H
#define MODULES_H
#include <stdint.h>
int mod_exec(const char *prog, const char *args);
extern void (*mod_missing_hook)(const char *file);   /* a program's file is not in the game folder */
extern void (*mod_timer_tick)(void);
extern uint16_t mod_pit_divisor;          /* the running program's timer rate (1193182 Hz / n) */
extern void (*mod_unported_hook)(const char *prog);
#endif
