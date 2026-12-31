/* Version-specific VI.QSSR core. Compiled once per supported game build
 * with -Isrc/game/<version> -Isrc/obj/<version>. */
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <ps5/kernel.h>
#include "game_build.h"
#include "build.h"
#include "menu_build.h"
#include "phys_mem.h"
#include "proc_rw.h"
#include "qssr/qssr.h"
#include "paths.h"
#include "combined_host.h"

extern char g_gta_title[16];
extern void lg(const char *fmt, ...);
extern void lg_step(const char *what);
extern void notify(const char *fmt, ...);
extern int64_t now_ms(void);
extern int64_t gta_age_ms(void);
extern int le_running(void);

static uint64_t g_base;
static pid_t g_pid;
static int g_late, qs_available;

#include "platform.h"
#include "settings.h"

static int qs_read(uint64_t va,void *buf,size_t n) { return phys_rw(va,buf,n,0); }
static int qs_matches(uint64_t addr, const void *bytes, size_t n) {
    static uint8_t check[16384];
    return n<=sizeof check && !qs_read(addr,check,n) && !memcmp(check,bytes,n);
}
static int qs_put(uint64_t addr,const void *bytes,size_t n) {
    return !own_gone(g_pid) && !phys_rw(addr,(void *)bytes,n,1) && qs_matches(addr,bytes,n);
}
#include "qssr/verify.h"
#include "qssr/sdk_match.h"
#include "qssr/host.h"
#include "menu.h"
#include "controls.h"
#include "vicefx_menu.h"
#include "combined_menu_start.h"

static void run_core(pid_t pid, uint64_t base, uint64_t cr3) {
    (void)eboot_base;
    qs_begin_launch(g_gta_title);
    if (!qs_available) return;
    FILE *f=fopen(QS_SETTINGS_PATH,"r");
    int new_file=!f && errno==ENOENT;
    settings=read_settings(f);
    if (f) fclose(f);
    if (new_file && !save_settings()) lg("Cannot create settings.txt");
    g_cr3=proc_cr3(pid);
    if (!g_cr3 || g_cr3!=cr3) return;
    g_pid=pid;
    g_base=base;
    g_late=gta_age_ms()>=10000;
    g_own=g_own_gone=g_own_mapped=g_own_claimed=g_ol_taken=0;
    g_tab_ready=0;
    int64_t until=now_ms()+3000;
    while (!g_late && now_ms()<until && !own_gone(pid) && !qs_early()) {
        uint8_t selected=0;
        if (!qs_read(g_base+QS_SELECTED,&selected,1) && selected) break;
        usleep(5000);
    }
    if (own_gone(pid)) return;
    qs_start();
    if (!qs_available) return;
    if (!qs_installed) { notify("QSSR skipped. Start before GTA VI with stock resolution."); return; }
    struct qs_state reservation={.output_lines=settings.output};
    vfx_combined_publish(pid,qs_pool_mib(&reservation));
    lg("Combined: QSSR reserves %u MiB plus framegen %u MiB; game pool %u MiB, %u sites verified",
       settings.output==2160 ? 164u : 76u,VFX_FG_RESERVE_MIB,qs_pool_mib(&reservation),QS_POOL_COUNT);

    int menu=0,tries=0;
    uint16_t last=0;
    int64_t next=0,deadline=now_ms()+120000;
    while (!own_gone(pid)) {
        int64_t now=now_ms();
        qs_tick(now);
        if (g_own_gone) break;
        if (!menu && !qs_waiting && now>=next && vfx_combined_hooks_status(pid)!=0) {
            next=now+1000;
            uint16_t n=0;
            uint8_t paused=0;
            if (!qs_read(g_base+VFX_READY_COUNT,&n,2) && n && n==last &&
                !qs_read(g_base+UI_TIME_FLAGS+1,&paused,1) && !paused) {
                menu=open_display(&tries);
            }
            last=n;
            if(menu) {
                vfx_combined_menu_finished(pid,menu);
                if(menu<0&&!g_own_gone)qs_menu_unavailable(now);
            }
        }
        if(!menu&&now>=deadline) {
            lg("Combined: native Settings readiness timed out");
            menu=-1;vfx_combined_menu_finished(pid,-1);qs_menu_unavailable(now);
        }
        vicefx_menu_tick(now);
        if (menu==1 && !g_own_gone) {
            if (now>=next) {
                refresh_options();
                next=now+2000;
            }
            if (!g_own_gone) controls_tick(now);
        }
        usleep(qs_waiting ? 2000 : 50000);
    }
    if (menu==1) flush_settings();
}

static int ready(void) { return GAME_READY && NATIVE_BACKEND_SUPPORTED; }
const struct game_core GAME_CORE={GAME_VERSION,game_signatures,COUNT(game_signatures),ready,run_core};
