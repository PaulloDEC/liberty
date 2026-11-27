#ifndef SYS_H
#define SYS_H
#include <stdint.h>
uint16_t tp_random(uint16_t range);
uint32_t tp_getmem(uint16_t size);
void tp_freemem(uint32_t p, uint16_t size);
uint32_t tp_maxavail(void);
void tp_mark(uint16_t var); void tp_release(uint16_t var);   /* pointer variables in DS */
void tp_runerror(int code);
extern void (*tp_runerror_hook)(int code);
void tp_strstore(uint16_t dst, const char *s, uint8_t max);
void tp_str_long(int32_t v, uint32_t dst, uint8_t max);
void tp_pstr_store(uint32_t dst, const uint8_t *src, uint8_t max);
void tp_halt(int code); extern void (*tp_halt_hook)(int code);
extern void (*tp_idle_hook)(void); extern int (*tp_readkey_hook)(void); extern int (*tp_keypressed_hook)(void);
extern void (*tp_delay_hook)(uint16_t ms);
void tp_idle(void); uint8_t tp_readkey(void); uint8_t tp_keypressed(void); void tp_delay(uint16_t ms);
extern int tp_argc; extern char **tp_argv; int tp_has_param(const char *word);
uint32_t tp_memavail(void);
typedef struct { uint16_t heap, rand, tmp; } sys_layout;   /* HeapOrg, RandSeed, GetMem temp */
extern sys_layout g_sys;
#endif
