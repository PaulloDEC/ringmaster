/* Just enough of the Windows API for settings.c to run natively in the unit tests.
 * Paths: backslashes become slashes. Profile functions: a small ini reader and writer that keeps
 * comments and order, like Windows' own. */
#ifndef WINSHIM_H
#define WINSHIM_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>

#define MAX_PATH 260
#define INVALID_FILE_ATTRIBUTES ((unsigned)-1)
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define MOVEFILE_REPLACE_EXISTING 1
#define ERROR_ALREADY_EXISTS 183
#define INVALID_HANDLE_VALUE ((HANDLE)(long)-1)
typedef void *HANDLE;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
typedef unsigned DWORD;
typedef struct { unsigned short wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct { DWORD dwFileAttributes; char cFileName[MAX_PATH]; } WIN32_FIND_DATAA;

#define _stricmp strcasecmp
#define _strdup strdup

static DWORD shim_err;
static const char *P(const char *p)
{
    static char b[4][1024]; static int k;
    char *o = b[k++ & 3];
    snprintf(o, 1024, "%s", p);
    for (char *c = o; *c; c++) if (*c == '\\') *c = '/';
    return o;
}
static inline FILE *shim_fopen(const char *p, const char *m) { return fopen(P(p), m); }
#define fopen shim_fopen

static inline DWORD GetLastError(void) { return shim_err; }
static inline DWORD GetFileAttributesA(const char *p)
{
    struct stat st;
    if (stat(P(p), &st) != 0) return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0x80;
}
static inline BOOL CreateDirectoryA(const char *p, void *sa)
{
    (void)sa;
    if (mkdir(P(p), 0777) == 0) return 1;
    shim_err = errno == EEXIST ? ERROR_ALREADY_EXISTS : 1;
    return 0;
}
static inline BOOL RemoveDirectoryA(const char *p) { return rmdir(P(p)) == 0; }
static inline BOOL DeleteFileA(const char *p) { return unlink(P(p)) == 0; }
static inline BOOL MoveFileExA(const char *a, const char *b, DWORD f) { (void)f; return rename(P(a), P(b)) == 0; }
static inline BOOL CopyFileA(const char *a, const char *b, BOOL fail_if_exists)
{
    if (fail_if_exists && GetFileAttributesA(b) != INVALID_FILE_ATTRIBUTES) return 0;
    FILE *i = fopen(a, "rb"), *o;
    if (!i) return 0;
    o = fopen(b, "wb");
    if (!o) { fclose(i); return 0; }
    char buf[4096]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, i)) > 0) fwrite(buf, 1, n, o);
    fclose(i); fclose(o);
    return 1;
}
static int shim_clock_offset;   /* tests step the clock to get distinct backup folders */
static inline void GetLocalTime(SYSTEMTIME *s)
{
    time_t t = time(NULL) + shim_clock_offset; struct tm *m = localtime(&t);
    s->wYear = m->tm_year + 1900; s->wMonth = m->tm_mon + 1; s->wDay = m->tm_mday;
    s->wHour = m->tm_hour; s->wMinute = m->tm_min; s->wSecond = m->tm_sec;
}

typedef struct { DIR *d; char dir[MAX_PATH]; } ShimFind;
static inline BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *fd)
{
    ShimFind *f = (ShimFind *)h; struct dirent *e;
    while ((e = readdir(f->d)) != NULL) {
        snprintf(fd->cFileName, MAX_PATH, "%s", e->d_name);
        char full[2048]; snprintf(full, sizeof full, "%s/%s", f->dir, e->d_name);
        struct stat st; stat(full, &st);
        fd->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0x80;
        return 1;
    }
    return 0;
}
static inline HANDLE FindFirstFileA(const char *pat, WIN32_FIND_DATAA *fd)
{
    ShimFind *f = calloc(1, sizeof *f);
    snprintf(f->dir, MAX_PATH, "%s", P(pat));
    char *star = strrchr(f->dir, '/'); if (star) *star = 0;
    f->d = opendir(f->dir);
    if (!f->d) { free(f); return INVALID_HANDLE_VALUE; }
    if (!FindNextFileA(f, fd)) { closedir(f->d); free(f); return INVALID_HANDLE_VALUE; }
    return f;
}
static inline BOOL FindClose(HANDLE h) { ShimFind *f = (ShimFind *)h; closedir(f->d); free(f); return 1; }

/* ---- profile (ini) files */
static int shim_ini_lines(const char *path, char lines[][512], int max)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int n = 0;
    while (n < max && fgets(lines[n], 512, f)) {
        size_t l = strlen(lines[n]);
        while (l && (lines[n][l - 1] == '\n' || lines[n][l - 1] == '\r')) lines[n][--l] = 0;
        n++;
    }
    fclose(f);
    return n;
}
static void shim_trim(char *s) { char *p = s; while (*p == ' ') p++; memmove(s, p, strlen(p) + 1); size_t l = strlen(s); while (l && s[l - 1] == ' ') s[--l] = 0; }
/* line index of key in section, or -(insertion point)-2 when the section exists but not the key, or -1 */
static int shim_ini_find(char lines[][512], int n, const char *sec, const char *key)
{
    int in = 0, last = -1;
    for (int i = 0; i < n; i++) {
        char t[512]; snprintf(t, sizeof t, "%s", lines[i]); shim_trim(t);
        if (t[0] == '[') { char *e = strchr(t, ']'); if (e) *e = 0; in = strcasecmp(t + 1, sec) == 0; if (in) last = i; continue; }
        if (!in || t[0] == ';' || !t[0]) continue;
        last = i;
        char *eq = strchr(t, '='); if (!eq) continue;
        *eq = 0; shim_trim(t);
        if (strcasecmp(t, key) == 0) return i;
    }
    return last >= 0 ? -(last + 1) - 2 : -1;
}
static inline DWORD GetPrivateProfileStringA(const char *sec, const char *key, const char *def, char *out, DWORD len, const char *path)
{
    static char lines[2048][512];
    int n = shim_ini_lines(path, lines, 2048), i = shim_ini_find(lines, n, sec, key);
    if (i >= 0) { char *eq = strchr(lines[i], '='); snprintf(out, len, "%s", eq + 1); shim_trim(out); }
    else snprintf(out, len, "%s", def);
    return (DWORD)strlen(out);
}
static inline unsigned GetPrivateProfileIntA(const char *sec, const char *key, int def, const char *path)
{
    char b[64]; char d[16]; snprintf(d, sizeof d, "%d", def);
    GetPrivateProfileStringA(sec, key, d, b, sizeof b, path);
    return (unsigned)atoi(b);
}
static inline BOOL WritePrivateProfileStringA(const char *sec, const char *key, const char *val, const char *path)
{
    static char lines[2048][512];
    int crlf = 1;
    { FILE *t = fopen(path, "rb"); if (t) { char b[4096]; size_t k = fread(b, 1, sizeof b - 1, t); b[k] = 0; crlf = strstr(b, "\r\n") != NULL; fclose(t); } }
    int n = shim_ini_lines(path, lines, 2048), i = shim_ini_find(lines, n, sec, key);
    char nl[512]; snprintf(nl, sizeof nl, "%s=%s", key, val);
    if (i >= 0) snprintf(lines[i], 512, "%s", nl);
    else if (i < -1) { int at = -i - 2; memmove(lines[at + 1], lines[at], (size_t)(n - at) * 512); snprintf(lines[at], 512, "%s", nl); n++; }
    else { snprintf(lines[n++], 512, "[%s]", sec); snprintf(lines[n++], 512, "%s", nl); }
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    for (int k = 0; k < n; k++) fprintf(f, crlf ? "%s\r\n" : "%s\n", lines[k]);
    fclose(f);
    return 1;
}
#endif
