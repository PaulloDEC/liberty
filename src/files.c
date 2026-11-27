#include <sys/stat.h>
#include <time.h>
/* Game data file access for the port (case-insensitive lookup in the data directory). */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#ifndef _WIN32
#include <dirent.h>
#include <strings.h>
#endif
#include "files.h"

char g_datadir[1024] = ".";

/* resolve `name` in the data directory (case-insensitively on POSIX) */
static void fs_path(const char *name, char *path, size_t n)
{
#ifndef _WIN32
    DIR *d = opendir(g_datadir);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d))) {
            if (strcasecmp(e->d_name, name) == 0) {
                snprintf(path, n, "%s/%s", g_datadir, e->d_name); closedir(d); return;
            }
        }
        closedir(d);
    }
#endif
    snprintf(path, n, "%s/%s", g_datadir, name);
}

int fs_dostime(const char *name, unsigned long *packed)
{
    char path[1600]; struct stat st;
    fs_path(name, path, sizeof path);
    if (stat(path, &st)) return 0;
    time_t t = st.st_mtime; struct tm *tm = localtime(&t);
    if (!tm) return 0;
    unsigned long date = ((unsigned long)(tm->tm_year - 80) << 9) | ((unsigned long)(tm->tm_mon + 1) << 5) | (unsigned long)tm->tm_mday;
    unsigned long tim = ((unsigned long)tm->tm_hour << 11) | ((unsigned long)tm->tm_min << 5) | (unsigned long)(tm->tm_sec / 2);
    *packed = date << 16 | tim;
    return 1;
}

FILE *fs_open(const char *name, const char *mode)
{
    char path[1600];
#ifndef _WIN32      /* Windows file names are case-insensitive already */
    DIR *d = opendir(g_datadir);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d))) {
            if (strcasecmp(e->d_name, name) == 0) {
                snprintf(path, sizeof path, "%s/%s", g_datadir, e->d_name);
                closedir(d);
                return fopen(path, mode);
            }
        }
        closedir(d);
    }
#endif
    snprintf(path, sizeof path, "%s/%s", g_datadir, name);
    return fopen(path, mode);
}

long fs_read_at(const char *name, long off, void *dst, long n)
{
    FILE *f = fs_open(name, "rb");
    if (!f) return -1;
    fseek(f, off, SEEK_SET);
    long r = (long)fread(dst, 1, (size_t)n, f);
    fclose(f);
    return r;
}

long fs_write(const char *name, const void *src, long n)
{
    FILE *f = fs_open(name, "wb");
    if (!f) return -1;
    long r = (long)fwrite(src, 1, (size_t)n, f);
    fclose(f);
    return r;
}
