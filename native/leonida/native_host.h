#pragma once
#include <stdint.h>
#include <sys/types.h>
pid_t vfx_native_find_game(void);
const char *vfx_native_title(void);
void vfx_native_backend_result(pid_t pid,int result);
int vfx_native_backend_status(pid_t pid);

int vfx_native_qssr_present(void);
int64_t vfx_native_game_age_ms(void);
