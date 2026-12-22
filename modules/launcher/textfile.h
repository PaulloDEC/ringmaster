/* A config file held as lines (settings.c). */
#ifndef RM_TEXTFILE_H
#define RM_TEXTFILE_H
typedef struct { char **line; int n, cap, crlf, exists; } TextFile;
void tf_insert(TextFile *t, int at, const char *s);
void tf_replace(TextFile *t, int at, const char *s);
#endif
