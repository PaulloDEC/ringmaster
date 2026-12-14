#ifndef SCREENFIX_H
#define SCREENFIX_H
/* Call once from DllMain (process attach). See screenfix.c. */
void screenfix_install(int fix_on, int force16);   /* force16: 0, 555 or 565 */
#endif
