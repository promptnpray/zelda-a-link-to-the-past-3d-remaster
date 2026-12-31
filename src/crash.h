#ifndef ZELDA3_CRASH_H_
#define ZELDA3_CRASH_H_

#include <stddef.h>

void CrashReport_Init(void);
// Where the game is, in words. Apart from crash.c, because windows.h and types.h do not go together.
void CrashReport_State(char *text, size_t size);

#endif
