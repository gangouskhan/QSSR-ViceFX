/* Runs on ViceFX's existing switches worker. No overlay or pad-read hook. */
#include "native_ui_controls.h"
static vfx_ui_all g_native_controls;
static bool g_native_bound=false;
static uint32_t g_native_published[VFX_UI_MAX_ROWS];
static uint32_t g_native_desired[VFX_UI_MAX_ROWS];
static bool g_native_pending[VFX_UI_MAX_ROWS];
static uint8_t g_native_wait[VFX_UI_MAX_ROWS];
static uint32_t g_native_applied,g_native_rejected;
/* The native Settings menu pauses gameplay; ViceFX's overlay did not. Use
 * Leonida's known Settings pause byte, not PAUSE_CLOCK's unrelated flag. */
static bool native_settings_paused(void) {
    /* Map the structure first, then its pause byte. The map contains exact
     * game addresses, so asking it for an unmapped field returns GB_NONE. */
    const uint64_t address=GAME_BASE+GB(0xadb71acu)+1u;
    return !mgg_readable(address,1)||*(volatile uint8_t *)(uintptr_t)address!=0;
}
static bool native_trainer_command(const vfx_ui_control &c) {
    return c.kind==VX_HOLD||c.kind==VX_REQUEST;
}
static void native_disable_world(void) {
    g_tr_freeze_want=0;g_tr_spick=TR_SEASON_GAME;g_tr_season_want=TR_SEASON_GAME;
    __atomic_store_n(&g_tr_hwant[TR_H_TRAFFIC],0,__ATOMIC_RELEASE);
    __atomic_store_n(&g_tr_hwant[TR_H_PEDS],0,__ATOMIC_RELEASE);
    __atomic_store_n(&g_tr_hwant[TR_H_SLOWMO],0,__ATOMIC_RELEASE);
}
static uint32_t native_pick(int pick) {
    switch(pick) {
    case TR_PICK_WEATHER:return g_tr_wpick;
    case TR_PICK_SEASON:return g_tr_spick;
    case TR_PICK_SLOT:return g_tr_slot;
    case TR_PICK_WANTED:return g_tr_wanted_pick;
    case TR_PICK_VEH:return g_tr_veh_pick;
    case TR_PICK_WSET:return g_tr_wset_pick;
    case TR_PICK_PLACE:return g_tr_place_pick;
    default:return 0;
    }
}
static uint32_t native_value(const vfx_ui_control &c) {
    switch(c.kind) {
    case VX_ITEM:return vfx_item_to_ui(c.id,(uint32_t)g_ival[c.id]);
    case VX_FG_ON:return g_ival[IT_F4FG]>=1;
    case VX_GENERATOR:return g_ival[IT_GEN]==GEN_FSR3;
    case VX_LIGHT:return tc_row_val();
    case VX_TICK:return flag_on("trainer");
    case VX_HOLD:return __atomic_load_n(&g_tr_hwant[c.id],__ATOMIC_ACQUIRE);
    case VX_PICK:return native_pick(c.id);
    case VX_FREEZE:return g_tr_freeze_want;
    case VX_HOUR: {
        const char *s=g_tr_clock_txt[g_tr_clock_k];
        return s[0]>='0'&&s[0]<='2'&&s[1]>='0'&&s[1]<='9'?(uint32_t)((s[0]-'0')*10+s[1]-'0'):0;
    }
    default:return 0;
    }
}
static bool native_apply(const vfx_ui_control &c,uint32_t value) {
    if(value>(uint32_t)c.max)return false;
    switch(c.kind) {
    case VX_ITEM:g_ival[c.id]=(int)vfx_item_from_ui(c.id,value);menu_write_switches();break;
    case VX_FG_ON:
        g_ival[IT_F4FG]=value?(g_f4fg_last_on>=1?g_f4fg_last_on:1):0;
        menu_write_switches();break;
    case VX_GENERATOR:
        g_ival[IT_GEN]=value?GEN_FSR3:GEN_MOTION;
        g_ival[IT_F4FG]=md_f4fg_for_gen(g_ival[IT_F4FG],g_ival[IT_GEN],g_f4fg_last_on);
        menu_write_switches();break;
    case VX_LIGHT:if(value!=(uint32_t)tc_row_val())tc_row_press();break;
    case VX_TICK:flag_set("trainer",value!=0);break;
    case VX_HOLD:case VX_PICK: {
        /* Preserve the original Trainer's unavailable-row and Story Mode rules. */
        int n=0;const md_item *items=md_page_items(c.page,&n);
        if(c.row<0||c.row>=n||(c.kind==VX_HOLD&&items[c.row].greyed))return false;
        for(int tries=0;tries<=c.max && native_value(c)!=value;tries++) {
            uint32_t before=native_value(c);
            tr_pad(c.page,c.row,value<before?MB_LEFT:MB_RIGHT);
            if(native_value(c)==before)break;
        }
        return native_value(c)==value;
    }
    case VX_REQUEST: {
        int n=0;const md_item *items=md_page_items(c.page,&n);
        if(c.row<0||c.row>=n||items[c.row].greyed)return false;
        if(value)tr_pad(c.page,c.row,MB_CROSS);
        break;
    }
    case VX_HOUR: {
        int n=0;const md_item *items=md_page_items(MD_TRO,&n);
        if(TR_O_HOUR<n&&!items[TR_O_HOUR].greyed) {
            int delta=(int)value-(int)native_value(c);
            __atomic_add_fetch(&g_tr_req_hour,delta,__ATOMIC_ACQ_REL);
        }
        break;
    }
    case VX_FREEZE:if(value!=(uint32_t)g_tr_freeze_want)tr_pad(MD_TRO,TR_O_FREEZE,MB_CROSS);break;
    }
    return true;
}
static void native_description(const vfx_ui_control &c,uint32_t value,char text[160]) {
    const char *name=nullptr,*help=c.help;
    if(c.kind==VX_ITEM)name=vfx_item_value_name(c.id,value);
    else if(c.kind==VX_GENERATOR)name=value?"FSR3":"MOTION";
    else if(c.kind==VX_LIGHT)name=value?"WINDY NATURAL 1.0":"GAME";
    else if(c.kind==VX_HOLD||c.kind==VX_PICK||c.kind==VX_REQUEST||c.kind==VX_FREEZE||c.kind==VX_HOUR) {
        int n=0;const md_item *items=md_page_items(c.page,&n);
        if(c.row>=0&&c.row<n) {
            if(items[c.row].greyed)help=items[c.row].help;
            if(value<(uint32_t)items[c.row].nvals&&value<MD_MAX_VALS)name=items[c.row].vals[value];
        }
    }
    if(name)snprintf(text,160,"%u = %s. %s",value,name,help);
    else snprintf(text,160,"%s",help);
    for(char *p=text;*p;p++)if(*p=='\n')*p=' ';
}
static void native_ui_poll(void) {
    const uint64_t address=GAME_BASE+VFX_UI_RVA;
    if(!tc_mapped(address,sizeof(vfx_ui_shared),3))return;
    auto *s=(volatile vfx_ui_shared *)(uintptr_t)address;
    if(__atomic_load_n(&s->magic,__ATOMIC_ACQUIRE)!=VFX_UI_MAGIC||
       s->version!=VFX_UI_VERSION||s->count!=(uint32_t)g_native_controls.count||!s->host_ready)return;
    const bool text_writable=tc_mapped(GAME_BASE+0xe807c88u,0xe80a9c0u-0xe807c88u,3);
    const bool paused=native_settings_paused();
    const bool story=g_tr_story&&!g_tr_latched;
    const bool trainer_enabled=g_tr_sw_launch||g_tr_shared.anchor;
    unsigned pending_count=0;
    for(int i=0;i<g_native_controls.count;i++) {
        const vfx_ui_control &c=g_native_controls.rows[i];
        uint32_t requested=__atomic_load_n(&s->values[i],__ATOMIC_ACQUIRE);
        if(!g_native_bound)g_native_desired[i]=native_value(c);
        if(g_native_bound&&requested!=g_native_published[i]&&requested<=(uint32_t)c.max) {
            if(native_trainer_command(c)) {
                g_native_desired[i]=requested;g_native_pending[i]=true;g_native_wait[i]=0;
            } else (void)native_apply(c,requested);
        }
        if(native_trainer_command(c)) {
            if(!story||!trainer_enabled) {
                if(g_native_pending[i]) {
                    g_native_rejected++;
                    flog(TR_LOG,"native Settings: %s rejected (%s)\n",c.label,!story?"not Story Mode":"Trainer requires next launch");
                }
                g_native_pending[i]=false;g_native_desired[i]=0;g_native_wait[i]=0;
                /* Only clear the intent. Native cleanup/calls remain on the
                 * original script tick with its original mode checks. */
                if(c.kind==VX_HOLD)__atomic_store_n(&g_tr_hwant[c.id],0,__ATOMIC_RELEASE);
            } else {
                /* Keep active holds across Settings even if tr_poll clears
                 * them while its script tick is paused. Never run a gameplay
                 * request until an unpaused, healthy original tick is ready. */
                if(paused&&c.kind==VX_HOLD&&g_native_desired[i])g_native_pending[i]=true;
                if(g_native_pending[i]) {
                    if(paused)g_native_wait[i]=0;
                    else if(g_tr_ps.state==TR_ST_READY) {
                        bool ok=native_apply(c,g_native_desired[i]);
                        if(ok)g_native_applied++;else g_native_rejected++;
                        flog(TR_LOG,"native Settings: %s %u %s\n",c.label,g_native_desired[i],ok?"accepted":"unavailable");
                        g_native_pending[i]=false;g_native_wait[i]=0;
                    } else if(++g_native_wait[i]>=20u) {
                        g_native_rejected++;g_native_pending[i]=false;
                        flog(TR_LOG,"native Settings: %s timed out waiting for a healthy script tick\n",c.label);
                    }
                }
            }
        }
        uint32_t current=native_value(c);
        if(g_native_pending[i]) {current=g_native_desired[i];pending_count++;}
        else if(c.kind==VX_HOLD)g_native_desired[i]=current;
        if(current>(uint32_t)c.max)current=0;
        __atomic_store_n(&s->values[i],current,__ATOMIC_RELEASE);
        g_native_published[i]=current;
        uint32_t rva=s->description_rva[i];
        /* Descriptions are bounded inside the original, QSSR-validated text arena. */
        if(rva>=0xe807c88u&&rva+160u<=0xe80a9c0u&&text_writable) {
            char text[160]={};native_description(c,current,text);
            if(g_native_pending[i]) {
                char previous[160];memcpy(previous,text,sizeof previous);
                snprintf(text,sizeof text,"Queued until gameplay resumes. %.126s",previous);
            }
            memcpy((void *)(uintptr_t)(GAME_BASE+rva),text,sizeof text);
        }
    }
    g_native_bound=true;
    __atomic_store_n(&s->backend_ready,1,__ATOMIC_RELEASE);
    s->trainer_state=g_tr_ps.state;s->trainer_paused=paused;
    s->trainer_anchor=g_tr_shared.anchor;s->trainer_ticks=(uint32_t)g_tr_ticks;
    s->trainer_pending=pending_count;s->trainer_applied=g_native_applied;s->trainer_rejected=g_native_rejected;
    uint32_t holds=0;
    for(int h=0;h<TR_H_COUNT;h++)if(__atomic_load_n(&g_tr_hwant[h],__ATOMIC_ACQUIRE))holds|=1u<<h;
    s->trainer_holds=holds;
    __atomic_add_fetch(&s->backend_ticks,1,__ATOMIC_ACQ_REL);
}
