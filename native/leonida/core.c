/* Native Settings objects and the established Leonida own-block loader only. */
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <ps5/kernel.h>
#include "native_host.h"
#include "native_log.h"
#include "game_build.h"
#include "build.h"
#include "shared.h"
#include "phys_mem.h"
#include "proc_rw.h"
#include "../m3b3/native_ui_abi.h"
#include "vfx_tab.h"
static uint64_t g_base;
static pid_t g_pid;
static int hexb(const char *s,uint8_t *b,int max) {
    unsigned v;int n=0;
    while(s[0]&&s[1]&&n<max&&sscanf(s,"%2x",&v)==1) {b[n++]=(uint8_t)v;s+=2;}
    return n;
}
#include "own_block.h"
#include "menu_framework.inc"
static void pending_descriptions(const struct vfx_ui_shared *s,int state) {
    const char *message=state<0?
        "ViceFX backend did not start at this launch. This control is inactive. See /data/viceFx/ps5-framegen-logs/ps5-fg-loader.txt.":
        "ViceFX backend is starting. This control is inactive until it connects. QSSR's own Upscaling controls are independent.";
    char text[160]={0};snprintf(text,sizeof text,"%s",message);
    for(unsigned i=0;i<s->count&&i<VFX_UI_MAX_ROWS;i++) {
        uint32_t rva=s->description_rva[i];
        if(rva>=0xe807c88u&&rva+sizeof text<=0xe80a9c0u)
            (void)phys_rw(g_base+rva,text,sizeof text,1);
    }
}
static void run_core(pid_t pid,uint64_t base,uint64_t cr3) {
    g_pid=pid;g_base=base;g_cr3=proc_cr3(pid);
    if(!g_cr3||g_cr3!=cr3)return;
    g_own=g_own_gone=g_own_mapped=g_own_claimed=g_ol_taken=0;
    /* Match Leonida's startup guard, rather than depending on a different
     * payload/backend to finish. QSSR needs this host's Settings records even
     * when framegen has refused startup. */
    lg("Native menu: waiting for the game's timecycle modifier count to settle (backend independent)");
    int settled=0;uint16_t previous_count=0;
    int64_t deadline=now_ms()+90000;
    while(!own_gone(pid)&&now_ms()<deadline) {
        uint16_t count=0;
        if(!phys_rw(base+VFX_READY_COUNT,&count,sizeof count,0)&&count&&count==previous_count) {settled=1;break;}
        previous_count=count;usleep(1000000);
    }
    if(own_gone(pid))return;
    if(!settled) {notify("Native Settings: the game did not finish timecycle setup in time. See payload.log.");return;}
    lg("Native menu: timecycle modifier count %u settled; creating the Settings block",(unsigned)previous_count);
    int ready=0;
    for(int n=0;n<6&&!own_gone(pid);n++) {
        int r=own_ensure(pid,base);
        if(r==1) {ready=1;break;}
        if(r==0)break;
        usleep((useconds_t)(1u<<n)*1000000u);
    }
    if(!ready||!install_menu()) {notify("Native menu could not be installed. See /data/viceFx/native/payload.log.");return;}
    notify("VICEFX and VICEFX TRAINER are in Settings. QSSR can now join this menu; ViceFX backend readiness is reported separately.");
    int reported=0,last_status=99;int64_t next_note=0,next_report=0;
    while(!own_gone(pid)) {
        struct vfx_ui_shared s;
        int status=vfx_native_backend_status(pid);
        if(!phys_rw(base+VFX_UI_RVA,&s,sizeof s,0)&&s.magic==VFX_UI_MAGIC&&s.count<=VFX_UI_MAX_ROWS) {
            if(s.backend_ready&&!reported) {
                reported=1;lg("ViceFX backend connected to %u native controls; film and Leonida feature handlers absent",s.count);
            }
            if(!s.backend_ready&&(last_status!=status||now_ms()>=next_note)) {
                pending_descriptions(&s,status);last_status=status;next_note=now_ms()+1000;
            }
            if(!s.backend_ready&&now_ms()>=next_report) {
                lg("Native Settings installed; ViceFX backend %s",status<0?"failed this launch":"not connected yet");
                next_report=now_ms()+10000;
            }
        }
        usleep(100000);
    }
}
#ifndef NATIVE_BACKEND_SUPPORTED
#define NATIVE_BACKEND_SUPPORTED 0
#endif
static int ready(void) {return GAME_READY && NATIVE_BACKEND_SUPPORTED;}
const struct game_core GAME_CORE={GAME_VERSION,game_signatures,sizeof game_signatures/sizeof *game_signatures,ready,run_core};
