/* Exercise the actual loader transaction with fault-injected process I/O. */
#include <assert.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include "../../one/native_budget.h"
#define GP_BASE 0x400000u
#define GB_0102 1
static int g_gb=GB_0102;
static const struct {uint32_t addr;} gp_l3[10]={
    {GP_BASE+0x100},{GP_BASE+0x108},{GP_BASE+0x110},{GP_BASE+0x118},{GP_BASE+0x120},
    {GP_BASE+0x128},{GP_BASE+0x130},{GP_BASE+0x138},{GP_BASE+0x140},{GP_BASE+0x148}};
static const uintptr_t test_base=0x5305c000u;
static uint8_t state[496],call[5];
static struct nb_renderer renderer;
static uint64_t pools[10];
static int peer=1,stopped,stops,continues,writes,backend,fail_write,fail_readback,change_on_stop,unreadable,reads;
static int64_t age=50;
static int vfx_native_qssr_present(void) {return peer;}
static int64_t vfx_native_game_age_ms(void) {return age;}
static void vfx_native_backend_result(pid_t pid,int r) {(void)pid;backend=r;}
static void out(const char *fmt,...) {(void)fmt;}
static void notify(const char *text) {(void)text;}
static void sleep_ms(int n) {(void)n;}
static int proc_stopped(pid_t pid) {(void)pid;return stopped;}
static int test_kill(pid_t pid,int sig) {
    (void)pid;
    if(sig==SIGSTOP) {stopped=1;stops++;if(change_on_stop)renderer.provider=1;}
    if(sig==SIGCONT) {stopped=0;continues++;}
    return 0;
}
static void *location(uintptr_t at,size_t n) {
    uintptr_t rva=at-test_base;
    if(rva==NB_QS_STATE&&n==sizeof state)return state;
    if(rva==NB_QS_STARTUP&&n==sizeof call)return call;
    if(rva==NB_MODEL_KNOWN&&n==1)return &renderer.model_known;
    if(rva==NB_IS_PRO&&n==1)return &renderer.is_pro;
    if(rva==NB_SELECTED&&n==1)return &renderer.selected;
    if(rva==NB_CAPS&&n==4)return &renderer.caps;
    if(rva==NB_PROVIDER&&n==8)return &renderer.provider;
    for(unsigned i=0;i<10;i++)if(rva==gp_l3[i].addr-GP_BASE&&n==8)return &pools[i];
    assert(!"Unexpected process I/O");return NULL;
}
static int rd(pid_t pid,uintptr_t at,void *to,size_t n) {
    (void)pid;reads++;
    if(unreadable)return -1;
    if(fail_readback&&writes==fail_readback&&n==8&&at-test_base<0x200) {fail_readback=0;return -1;}
    memcpy(to,location(at,n),n);return 0;
}
static int wr(pid_t pid,uintptr_t at,const void *from,size_t n) {
    (void)pid;assert(stopped);writes++;
    /* A failed write may still have modified memory; rollback must include it. */
    memcpy(location(at,n),from,n);
    return writes==fail_write?-1:0;
}
#define kill test_kill
#include "../../one/native_budget.inc"
#undef kill
static void reset(unsigned output) {
    peer=1;stopped=stops=continues=writes=backend=fail_write=fail_readback=change_on_stop=unreadable=reads=0;
    age=50;memset(state,0,sizeof state);memcpy(state+396,&output,4);memcpy(state+480,"MainCTX",8);
    call[0]=0xe8;int32_t d=0x8f6abc0-(NB_QS_STARTUP+5);memcpy(call+1,&d,4);
    renderer=(struct nb_renderer){.model_known=1};
    for(unsigned i=0;i<10;i++)pools[i]=NB_POOL_BYTES-((uint64_t)(output==2160?164:76)<<20);
}
int main(void) {
    pid_t pid=100;
    for(unsigned mode=0;mode<2;mode++) {
        reset(mode?2160:1440);uint64_t before=pools[0];
        assert(native_qssr_budget(pid++,test_base)==1);
        assert(stops==1&&continues==1&&!stopped&&writes==10);
        for(unsigned i=0;i<10;i++)assert(pools[i]==before-NB_FG_BYTES);
        int old_writes=writes;assert(native_qssr_budget(pid-1,test_base)==1&&writes==old_writes);
    }
    reset(1440);peer=0;assert(native_qssr_budget(pid++,test_base)==2&&writes==0&&stops==0);
    reset(1440);call[0]=0;assert(native_qssr_budget(pid++,test_base)==0&&writes==0&&stops==0);
    reset(1440);age=1001;assert(native_qssr_budget(pid++,test_base)==-1&&writes==0&&stops==0&&backend==4);
    reset(1440);unreadable=1;
    assert(native_qssr_budget(pid,test_base)==0&&reads>0);
    int previous_reads=reads;age=1001;
    assert(native_qssr_budget(pid++,test_base)==-1&&backend==4&&reads==previous_reads);
    reset(1440);renderer.selected=1;assert(native_qssr_budget(pid++,test_base)==-1&&writes==0&&stops==0);
    reset(1440);change_on_stop=1;
    assert(native_qssr_budget(pid++,test_base)==-1&&writes==0&&stops==1&&continues==1&&!stopped);
    for(int failure=1;failure<=10;failure++)for(int readback=0;readback<2;readback++) {
        reset(1440);uint64_t before=pools[0];
        if(readback)fail_readback=failure;else fail_write=failure;
        assert(native_qssr_budget(pid++,test_base)==-1&&backend==4);
        assert(stops==1&&continues==1&&!stopped&&writes==2*failure);
        for(unsigned i=0;i<10;i++)assert(pools[i]==before);
    }
    puts("Actual memory transaction: both outputs, cached success, pending/late states, and every write/readback failure pass; rollback verified.");
}
