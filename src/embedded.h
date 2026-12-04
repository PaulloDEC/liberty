/* Liberty's own art built into the executable (made at build time by embed.cmake from
 * assets/liberty); the platform hands the table to menus.c (mn_embedded). */
#ifndef EMBEDDED_H
#define EMBEDDED_H
#include <stddef.h>
struct lib_file { const char *name; const unsigned char *data; size_t size; };
extern const struct lib_file liberty_embedded[];        /* ends with a NULL name */
#endif
