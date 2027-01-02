#define G6_REDUCED 1
#define G6_NATIVE_UI 1
#define G6_FSR4_F4 1
#define G6_FSR3 1
#include "../menu_draw.h"
#include "../native_ui_abi.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

alignas(16) static uint8_t memory[0xe840000];
#define GAME_BASE ((uint64_t)(uintptr_t)memory)
enum {MB_RIGHT=1u<<5,MB_LEFT=1u<<7,MB_CROSS=1u<<14};
static int g_ival[IT_COUNT],g_f4fg_last_on=1;
static int g_tr_wpick,g_tr_spick,g_tr_slot,g_tr_wanted_pick,g_tr_veh_pick,g_tr_wset_pick,g_tr_place_pick;
static int g_tr_freeze_want,g_tr_season_want,g_tr_clock_k;
static int g_tr_pick_n,g_tr_spick_n,g_tr_veh_pick_n,g_menu_change;
static uint8_t g_tr_hwant[TR_H_COUNT];
static uint32_t g_tr_req_hour,g_tr_req_weather,g_tr_req_clear,g_tr_req_wp,g_tr_req_goto,g_tr_req_save,g_tr_req_switch;
static uint32_t g_tr_req_heal,g_tr_req_wanted,g_tr_req_refill,g_tr_req_repair,g_tr_req_flip,g_tr_req_spawn,g_tr_req_wset,g_tr_req_place,g_tr_req_wash,g_tr_req_season;
static const char g_tr_clock_txt[2][8]={"12.00","12.00"};
static tr_page_state g_tr_ps;
static tr_shared g_tr_shared;
static uint64_t g_tr_ticks;
static bool g_tr_story=true,g_tr_latched=false,g_tr_running=true,g_tr_sw_launch=true;
static bool trainer_switch=true;
static bool flag_on(const char *) {return trainer_switch;}
static void flag_set(const char *,bool on) {trainer_switch=on;}
static int tc_row_val(void) {return 0;}
static int tc_row_view(void) {return 0;}
static void tc_row_press(void) {}
static unsigned switch_writes;
static void menu_write_switches(void) {switch_writes++;}
static void flog(const char *,const char *,...) {}
#define TR_LOG "test"
static bool tc_mapped(uint64_t address,size_t size,int) {
    return address>=GAME_BASE&&address-GAME_BASE<=sizeof memory&&size<=sizeof memory-(address-GAME_BASE);
}
static bool mgg_readable(uint64_t address,size_t size) {return tc_mapped(address,size,1);}
#include "../menu_tr.inc"
#include "../native_ui_bridge.inc"
static auto &channel=*(vfx_ui_shared *)(void *)(memory+VFX_UI_RVA);
/* Independently specified by the two native-menu shared.h layouts. Do not
 * derive the fixture addresses from the mapping under test. */
static const uint32_t pause_rva[]={0xadb71ad,0xad0e3dd};
static int control(int kind,int id) {
    for(int i=0;i<g_native_controls.count;i++)if(g_native_controls.rows[i].kind==kind&&g_native_controls.rows[i].id==id)return i;
    assert(false);return 0;
}
static void state(int value,bool paused) {
    memory[pause_rva[g_gb]]=paused;
    memory[pause_rva[g_gb^1]]=!paused;
    g_tr_ps={};g_tr_ps.state=value;g_tr_ps.bound=TR_ALL_BOUND;
    g_tr_ps.spawn_ok=1;g_tr_ps.in_veh=1;
    g_tr_ps.clock=g_tr_clock_txt[0];
    for(int i=0;i<TR_H_COUNT;i++)g_tr_ps.hold[i]=g_tr_hwant[i];
    md_build_tr_page(g_tr_ps);
}
static void poll(void) {native_ui_poll();}
static void check_protection_switches(void) {
    const int ids[]={IT_UIMASK,IT_GUARD};
    const uint32_t selections[]={0u,1u,0u,1u};
    for(int id:ids) {
        int row=control(VX_ITEM,id);
        for(uint32_t selected:selections) {
            const bool changed=channel.values[row]!=selected;
            const unsigned before=switch_writes;
            channel.values[row]=selected;poll();
            assert(channel.values[row]==selected);
            const int expected=id==IT_UIMASK ? int(selected?UIM_ON:UIM_OFF) : int(selected?GUARD_ON:GUARD_OFF);
            assert(g_ival[id]==expected);
            assert(switch_writes==before+(changed?1u:0u));
            const char *description=(char *)memory+channel.description_rva[row];
            assert(!strncmp(description,selected?"1 = ON.":"0 = OFF.",selected?7:8));
            poll();assert(switch_writes==before+(changed?1u:0u));
        }
    }
    /* Existing file-backed backend choices survive binding a fresh menu. */
    g_ival[IT_UIMASK]=UIM_ON;g_ival[IT_GUARD]=GUARD_OFF;
    g_native_bound=false;const unsigned before=switch_writes;poll();
    assert(channel.values[control(VX_ITEM,IT_UIMASK)]==1);
    assert(channel.values[control(VX_ITEM,IT_GUARD)]==0&&switch_writes==before);
    /* The diagnostic mask mode still has masks enabled; it is not a third
     * native toggle choice and cannot be requested through this switch. */
    g_ival[IT_UIMASK]=UIM_SHOW;poll();
    assert(channel.values[control(VX_ITEM,IT_UIMASK)]==1&&switch_writes==before);
    channel.values[control(VX_ITEM,IT_UIMASK)]=2;poll();
    assert(channel.values[control(VX_ITEM,IT_UIMASK)]==1&&g_ival[IT_UIMASK]==UIM_SHOW);
    printf("%s UI Mask/Character Guard: displayed states, both directions, descriptions and saved backend choices agree.\n",gb_version());
}
int main(int argc,char **argv) {
    assert(argc==2);g_gb=atoi(argv[1]);assert(g_gb>=0&&g_gb<GB_COUNT);
    channel={};channel.magic=VFX_UI_MAGIC;channel.version=VFX_UI_VERSION;
    channel.count=g_native_controls.count;channel.host_ready=1;
    const int mask=control(VX_ITEM,IT_UIMASK),guard=control(VX_ITEM,IT_GUARD);
    channel.description_rva[mask]=0xe807c88;channel.description_rva[guard]=0xe807d28;
    g_ival[IT_UIMASK]=UIM_ON;g_ival[IT_GUARD]=GUARD_OFF;
    g_tr_shared.anchor=1;g_tr_shared.bound=TR_ALL_BOUND;g_tr_ticks=100;
    state(TR_ST_READY,false);poll();assert(channel.backend_ready&&!channel.trainer_paused);
    assert(channel.values[mask]==1&&channel.values[guard]==0);
    check_protection_switches();
    const int holds[]={TR_H_NOWANTED,TR_H_STAMINA,TR_H_VEHGOD};
    /* Native Settings stops the script tick. The old adapter rejects these
     * grey rows and immediately publishes zero back to each switch. */
    state(TR_ST_CLOCK,true);
    for(int id:holds)channel.values[control(VX_HOLD,id)]=1;
    for(int i=0;i<15;i++) {
        memset(g_tr_hwant,0,sizeof g_tr_hwant);poll();
        for(int id:holds)assert(channel.values[control(VX_HOLD,id)]==1&&g_tr_hwant[id]==0);
    }
    state(TR_ST_CLOCK,false);poll(); /* first moment after closing Settings */
    for(int id:holds)assert(channel.values[control(VX_HOLD,id)]==1);
    state(TR_ST_READY,false);g_tr_ticks++;poll();
    for(int id:holds)assert(g_tr_hwant[id]==1&&channel.values[control(VX_HOLD,id)]==1);
    /* Reopening Settings and the original guard clearing wants must not lose
     * the user's active holds. They are restored only after a healthy tick. */
    state(TR_ST_CLOCK,true);memset(g_tr_hwant,0,sizeof g_tr_hwant);poll();
    for(int id:holds)assert(channel.values[control(VX_HOLD,id)]==1);
    state(TR_ST_READY,false);poll();
    for(int id:holds)assert(g_tr_hwant[id]==1);
    /* Multi-value holds must go down as well as up. */
    int speed=control(VX_HOLD,TR_H_RUN);
    channel.values[speed]=3;poll();assert(g_tr_hwant[TR_H_RUN]==3);
    channel.values[speed]=1;poll();assert(g_tr_hwant[TR_H_RUN]==1);
    channel.values[speed]=0;poll();assert(g_tr_hwant[TR_H_RUN]==0);
    /* One-shot actions wait through a long pause, execute once on resume,
     * then return Off. Picks can still be edited while their action is grey. */
    int heal=control(VX_REQUEST,TR_REQ_HEAL);
    int pick=control(VX_PICK,TR_PICK_VEH);
    state(TR_ST_CLOCK,true);channel.values[heal]=1;channel.values[pick]=4;
    for(int i=0;i<15;i++)poll();
    assert(g_tr_req_heal==0&&channel.values[heal]==1&&g_tr_veh_pick==4);
    state(TR_ST_READY,false);poll();assert(g_tr_req_heal==1&&!channel.values[heal]);
    poll();assert(g_tr_req_heal==1);
    /* A second edit cancels a queued On before it reaches the tick. */
    state(TR_ST_CLOCK,true);int wanted=control(VX_HOLD,TR_H_NOWANTED);
    channel.values[wanted]=0;poll();
    state(TR_ST_READY,false);poll();assert(!g_tr_hwant[TR_H_NOWANTED]);
    /* Do not force a grey row through missing natives or another mode. */
    state(TR_ST_READY,false);g_tr_ps.bound=0;md_build_tr_page(g_tr_ps);
    channel.values[wanted]=1;poll();assert(!g_tr_hwant[TR_H_NOWANTED]);
    state(TR_ST_CLOCK,true);channel.values[heal]=1;poll();
    g_tr_latched=true;g_tr_story=false;state(TR_ST_OFF,false);poll();
    assert(!channel.values[heal]&&g_tr_req_heal==1);
    for(int id:holds)assert(channel.values[control(VX_HOLD,id)]==0);
    assert(!g_gb_miss);
    printf("%s actual native Trainer bridge: real game mappings, paused holds survive, apply on resume, step down correctly, actions execute once, picks stay editable, cancellation and original availability/mode guards pass.\n",gb_version());
}
