#include "native_budget.h"
#if G6_COMBINED_UI
/* QSSR's publisher has already checked and committed the combined budget.
 * This worker never subtracts memory or rewrites the pool sites again. */
static int native_qssr_budget(pid_t pid,uintptr_t base) {
    (void)base;
    unsigned pool=vfx_combined_pool(pid);
    if(pool!=5136u&&pool!=5048u) {
        out("combined memory: no committed reservation; framegen refused\n");
        return -1;
    }
    out("combined memory: using the main controller's verified %u MiB pool; no second reservation\n",pool);
    return 1;
}
#else
/* QSSR publishes its startup activation call after every pool immediate.
 * Wait for that publication, then change all ten accounting sites together
 * while the game is stopped. Refuse late/unknown states rather than replacing
 * QSSR's checked startup bytes or guessing a reservation. */
static int nb_read_renderer(pid_t pid,uintptr_t base,struct nb_renderer *s) {
    memset(s,0,sizeof *s);
    return rd(pid,base+NB_MODEL_KNOWN,&s->model_known,1)||
        rd(pid,base+NB_IS_PRO,&s->is_pro,1)||rd(pid,base+NB_SELECTED,&s->selected,1)||
        rd(pid,base+NB_CAPS,&s->caps,4)||rd(pid,base+NB_PROVIDER,&s->provider,8);
}
static int native_qssr_budget(pid_t pid,uintptr_t base) {
    static pid_t last_pid;
    static int done,peer,said;
    if(last_pid!=pid) {last_pid=pid;done=said=0;peer=vfx_native_qssr_present();}
    if(peer==0)return 2; /* ordinary standalone ViceFX gpumem patch */
    if(done)return 1;
    if(peer<0||g_gb!=GB_0102)return -1;
    /* Check before process I/O: an unreadable/absent QSSR state must not
     * bypass the deadline and keep the launch watcher waiting forever. */
    int64_t age=vfx_native_game_age_ms();
    if(age<0||age>1000) {
        out("native memory: QSSR startup reservation was not ready before the deadline (age %lld ms); backend refused\n",(long long)age);
        notify("ViceFX Native: framegen memory reservation timed out. Native Settings remain available; see the loader log.");
        vfx_native_backend_result(pid,4);return -1;
    }
    uint64_t current[10],next=0;
    uint8_t state[496],call[5];struct nb_renderer renderer;
    if(rd(pid,base+NB_QS_STATE,state,sizeof state)||rd(pid,base+NB_QS_STARTUP,call,sizeof call)||
       nb_read_renderer(pid,base,&renderer))return 0;
    uint32_t output;memcpy(&output,state+396,4);
    int32_t displacement=0;memcpy(&displacement,call+1,4);
    int64_t target=(int64_t)NB_QS_STARTUP+5+displacement;
    const int activated=call[0]==0xe8&&target>=0x8f6abc0&&target<0x8f6b700;
    for(unsigned i=0;i<10;i++)
        if(rd(pid,base+gp_l3[i].addr-GP_BASE,&current[i],8))return 0;
    int signed_state=!memcmp(state+480,"MainCTX",8);
    int result=nb_plan(current,signed_state?output:0,signed_state?state[1]:0,activated,
                       vfx_native_game_age_ms(),&next);
    if(result==NB_READY&&!nb_renderer_early(&renderer))result=NB_LATE;
    if(result==NB_WAIT) {
        if(!said) {out("native memory: waiting for QSSR's startup reservation before applying framegen's\n");said=1;}
        return 0;
    }
    if(result<0) {
        out("native memory: QSSR state is late or its reservation is unrecognized; framegen startup refused\n");
        notify("ViceFX Native: framegen could not reserve memory before graphics startup. QSSR is left running. See the loader log.");
        vfx_native_backend_result(pid,4);return -1;
    }
    if(kill(pid,SIGSTOP))return 0;
    sleep_ms(5);
    uint8_t checked[496]={0},again[5]={0};uint64_t verify[10]={0},checked_next=0;
    struct nb_renderer checked_renderer;
    int valid=proc_stopped(pid)==1 && !rd(pid,base+NB_QS_STATE,checked,sizeof checked) &&
        !rd(pid,base+NB_QS_STARTUP,again,sizeof again) && !memcmp(call,again,sizeof call) &&
        !memcmp(checked+480,"MainCTX",8)&&!nb_read_renderer(pid,base,&checked_renderer)&&
        nb_renderer_early(&checked_renderer);
    uint32_t checked_output=0;memcpy(&checked_output,checked+396,4);
    for(unsigned i=0;i<10&&valid;i++)valid=!rd(pid,base+gp_l3[i].addr-GP_BASE,&verify[i],8);
    valid=valid&&nb_plan(verify,checked_output,checked[1],1,vfx_native_game_age_ms(),&checked_next)==NB_READY&&checked_next==next;
    unsigned attempted=0;int ok=valid;
    for(unsigned i=0;i<10&&ok;i++) {
        uint64_t readback=0;attempted=i+1;
        uintptr_t at=base+gp_l3[i].addr-GP_BASE;
        ok=!wr(pid,at,&next,8)&&!rd(pid,at,&readback,8)&&readback==next;
    }
    int restored=1;
    if(!ok)while(attempted) {
        unsigned i=--attempted;uint64_t restored_value=0;
        uintptr_t at=base+gp_l3[i].addr-GP_BASE;
        if(wr(pid,at,&current[i],8)||rd(pid,at,&restored_value,8)||restored_value!=current[i])restored=0;
    }
    if(kill(pid,SIGCONT))out("native memory: could not resume the game after its stopped transaction\n");
    if(!ok) {
        out("native memory: combined reservation not applied; rollback %s\n",restored?"verified":"FAILED");
        if(!restored)notify("ViceFX Native: memory reservation rollback could not be verified. Close GTA VI and keep the loader log.");
        vfx_native_backend_result(pid,4);return -1;
    }
    done=1;
    out("native memory: QSSR %u MiB + framegen 1024 MiB; game pool %u MiB; all ten sites verified\n",
        (unsigned)((NB_POOL_BYTES-current[0])>>20),(unsigned)(next>>20));
    return 1;
}
#endif
