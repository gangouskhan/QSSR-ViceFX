#pragma once
#include <stdint.h>
void lg(const char *fmt,...);
void lg_step(const char *what);
void notify(const char *fmt,...);
int64_t now_ms(void);
