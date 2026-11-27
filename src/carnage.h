#ifndef CARNAGE_H
#define CARNAGE_H
#include <stdint.h>
int carnage_main(int argc, char **argv);
extern int (*carnage_exec)(const char *prog, const char *args);
extern void (*carnage_halt)(int code);
extern void (*carnage_text_screen)(const uint8_t *cells);
#endif
