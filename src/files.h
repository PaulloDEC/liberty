#ifndef FILES_H
#define FILES_H
#include <stdio.h>
extern char g_datadir[1024];
FILE *fs_open(const char *name, const char *mode);
long fs_read_at(const char *name, long off, void *dst, long n);
long fs_write(const char *name, const void *src, long n);
int fs_dostime(const char *name, unsigned long *packed);   /* GetFTime: DOS packed date:time */
#endif
