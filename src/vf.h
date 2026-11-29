#ifndef VF_H
#define VF_H
#include <stdint.h>
uint8_t *vf_load(const char *bank, const char *name, uint32_t *size);
void vf_open(uint32_t pname);
uint16_t vf_read(uint32_t dst, uint16_t n);
void vf_seek(uint32_t pos);
void vf_skip(int16_t d);
void vf_close(void);
#include <stddef.h>
size_t vf_readln(char *out);
uint32_t vf_pos(void);
extern void (*vf_fatal_hook)(const char *msg);
/* the port's own files in place of a bank entry (branding, the new menus' pictures): a malloc'ed
   copy, or NULL for the bank's */
extern uint8_t *(*vf_override_hook)(const char *name, uint32_t *size);
#endif
