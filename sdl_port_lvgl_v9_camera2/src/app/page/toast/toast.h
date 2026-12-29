#ifndef __TOAST__H__
#define __TOAST__H__
#include <stdint.h>

void toast_open(int32_t duration_ms, const char *text, ...);
void toast_force_close();

#endif