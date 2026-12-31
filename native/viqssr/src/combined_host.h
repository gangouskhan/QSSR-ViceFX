#pragma once
#include <stdint.h>
#include <sys/types.h>
#include "../../leonida/native_host.h"

/* The QSSR main thread alone owns game identification, renderer publication,
 * memory accounting and both native menus. The FG worker is released after
 * that publication, and yields its next write phase to the menu owner. */
int vfx_combined_start(void);
int vfx_combined_arm(void);
void vfx_combined_publish(pid_t pid,unsigned pool_mib); /* main.c supplies its validated identity */
void vfx_combined_accept(pid_t pid,const char *title,int64_t start_us,int64_t launch_ms,unsigned pool_mib);
void vfx_combined_end(pid_t pid);
unsigned vfx_combined_pool(pid_t pid);
void vfx_combined_armed(void);
void vfx_combined_hooks_ready(pid_t pid);
int vfx_combined_hooks_status(pid_t pid);
void vfx_combined_menu_finished(pid_t pid,int result);
int vfx_combined_wait_menu(pid_t pid);

#define VFX_FG_RESERVE_MIB 1024u
