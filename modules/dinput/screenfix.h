#ifndef SCREENFIX_H
#define SCREENFIX_H
/* Call once from DllMain (process attach). See screenfix.c. */
void screenfix_install(int force16);   /* 0, 555 or 565 */
#endif
