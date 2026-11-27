#ifndef INPUT_H
#define INPUT_H
#include <stdint.h>
void kb_isr(uint8_t sc);
void in_poll(void);
extern void (*kb_emergency_exit_hook)(void);
#endif
