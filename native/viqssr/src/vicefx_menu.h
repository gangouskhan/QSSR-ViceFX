#pragma once
/* Data and registration helpers only. No Leonida graphics/gameplay handlers. */
#include "../../leonida/pline.h"
#include "../../m3b3/native_ui_abi.h"
#include "vfx_tab.h"
/* BSS bounds come from this core's game-specific menu_build.h. */
static int g_tab_ready;
#include "../../leonida/menu_framework.inc"

static void vicefx_menu_tick(int64_t now) {
    static pid_t prior_pid;
    static int connected;
    static int64_t next;
    if(prior_pid!=g_pid) {prior_pid=g_pid;connected=0;next=0;}
    if(!g_tab_ready||now<next)return;
    next=now+1000;
    struct vfx_ui_shared channel;
    if(qs_read(g_base+VFX_UI_RVA,&channel,sizeof channel)||
       channel.magic!=VFX_UI_MAGIC||channel.count>VFX_UI_MAX_ROWS)return;
    if(channel.backend_ready) {
        if(!connected)lg("Combined: ViceFX backend connected to %u native controls",channel.count);
        connected=1;
        static uint32_t previous[7];
        static int64_t next_trainer_report;
        const uint32_t current[]={channel.trainer_state,channel.trainer_paused,channel.trainer_anchor,
            channel.trainer_pending,channel.trainer_applied,channel.trainer_rejected,channel.trainer_holds};
        if(memcmp(previous,current,sizeof current)||now>=next_trainer_report) {
            static const char *const names[]={"READY","CLOCK ONLY","NOT STORY","OFF"};
            lg("Trainer: %s; Settings paused %u, anchor %u, ticks %u, queued %u, accepted %u, rejected %u, active holds %#x",
               channel.trainer_state<4?names[channel.trainer_state]:"UNKNOWN",channel.trainer_paused,
               channel.trainer_anchor,channel.trainer_ticks,channel.trainer_pending,channel.trainer_applied,
               channel.trainer_rejected,channel.trainer_holds);
            memcpy(previous,current,sizeof current);next_trainer_report=now+30000;
        }
        return;
    }
    char text[160]={0};
    snprintf(text,sizeof text,"%s",vfx_native_backend_status(g_pid)<0 ?
        "ViceFX backend did not start at this launch. This control is inactive. See /data/viceFx/ps5-framegen-logs/ps5-fg-loader.txt.":
        "ViceFX backend is starting. This control is inactive until it connects.");
    for(unsigned i=0;i<channel.count;i++) {
        uint32_t rva=channel.description_rva[i];
        if(rva>=0xe807c88u&&rva+sizeof text<=0xe80a9c0u)
            (void)qs_put(g_base+rva,text,sizeof text);
    }
}
