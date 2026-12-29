/* Players post their logs in public. A path below C:\Users says who they are, so the name in it is left out:
 * "C:\Users\...\Games\KISS". Shared by the renderer's and the input proxy's logs. */
#ifndef LOGNAME_H
#define LOGNAME_H
#include <string.h>
static void log_hide_user(char *s)
{
    static const char dir[] = "\\users\\"; const size_t n = sizeof dir - 1;
    for (; *s; s++) {
        size_t i = 0;
        while (i < n && (s[i] >= 'A' && s[i] <= 'Z' ? s[i] + 32 : s[i] == '/' ? '\\' : s[i]) == dir[i]) i++;
        if (i < n) continue;
        char *a = s + n, *e = a + strcspn(a, "\\/\r\n");
        if (e - a > 3) { memcpy(a, "...", 3); memmove(a + 3, e, strlen(e) + 1); }
        else if (e > a) memset(a, '.', (size_t)(e - a));
        s = a;
        if (!*s) return;
    }
}
#endif
