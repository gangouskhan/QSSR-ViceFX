/* Menu-only extraction from Leonida EE 3.4.0, commit
 * 385476fa1b106335c94c5f231cd32f56bde9db0c.
 * tab_base.h, apply_group, tab_area and tab_here retain their upstream bodies.
 * group_state omits only its custom-radio exception; no radio group is built.
 * The adapter below supplies ViceFX's value bridge, reporting and rollback. */
#include "tab_base.h"
static int native_menu_rw(uint64_t address,void *bytes,size_t length,int write) {
    int result=phys_rw(address,bytes,length,write);
    if(result)lg("Native menu: %s failed at RVA %#llx, %u bytes (rc %d, errno %d)",
                 write?"write":"read",(unsigned long long)(address-g_base),(unsigned)length,result,errno);
    return result;
}
#define phys_rw native_menu_rw
struct pgroup {const char *name;const struct pline *l;int n;};
enum {S_ORIG,S_DONE,S_MIXED,S_FAIL};
static uint32_t g_odd_rva;
static int group_state(uint64_t base, const struct pgroup *g) {
    int orig = 0, done = 0;
    g_odd_rva = 0;
    for (int i = 0; i < g->n; i++) {
        static uint8_t cur[2048], o[2048], nw[2048];
        const struct pline *l = &g->l[i];
        hexb(l->orig, o, sizeof o); line_new(base, l, nw, sizeof nw);
        if (phys_rw(base + l->rva, cur, l->n, 0)) return S_FAIL;
        if (!memcmp(cur, o, l->n)) orig++;
        else if (!memcmp(cur, nw, l->n) || (g->l == g_names && tab_obj_ours(base, l, cur, nw))) done++;
        else if (!g_odd_rva) g_odd_rva = l->rva;
    }
    return orig == g->n ? S_ORIG : done == g->n ? S_DONE : S_MIXED;
}

static int apply_group(uint64_t base, const struct pgroup *g) {
    for (int i = 0; i < g->n; i++) {           /* table order: caves first, then the jumps into them */
        static uint8_t nw[2048], chk[2048];
        const struct pline *l = &g->l[i];
        line_new(base, l, nw, sizeof nw);
        if (phys_rw(base + l->rva, nw, l->n, 1) || phys_rw(base + l->rva, chk, l->n, 0) || memcmp(chk, nw, l->n)) {
            lg("  %s: write at rva %x FAILED", g->name, l->rva);
            return -1;
        }
    }
    return 0;
}

static int tab_area(uint64_t base, uint32_t *at, uint8_t *byte) {
    static uint8_t want[TAB_HI - TAB_LO], cur[TAB_HI - TAB_LO];
    uint32_t lo = TAB_HI, hi = TAB_LO;
    memset(want, 0, sizeof want);
    for (size_t i = 0; i < sizeof g_names / sizeof g_names[0]; i++) {
        const struct pline *l = &g_names[i];
        if (l->rva < TAB_LO || l->rva + l->n > TAB_HI) continue;
        line_new(base, l, want + (l->rva - TAB_LO), (int)l->n);
        if (l->rva < lo) lo = l->rva;
        if (l->rva + l->n > hi) hi = l->rva + l->n;
    }
    if (lo >= hi) return 0;
    if (phys_rw(base + lo, cur + (lo - TAB_LO), hi - lo, 0)) return -1;
    for (uint32_t a = lo; a < hi; a++) {
        uint8_t c = cur[a - TAB_LO];
        if (c && c != want[a - TAB_LO]) { *at = a; *byte = c; return 1; }
    }
    return 0;
}

static void tab_here(void) {                            /* the tab's lines are in, now or since an earlier run */
    g_tab_ready = 1;
    if (g_base != TAB_BASE) lg("LEONIDA tabs: the game is at 0x%llx instead of 0x%x, so the %u pointers in the tab's tables were moved along",
                               (unsigned long long)g_base, TAB_BASE, (unsigned)N_TAB_PTRS);
}

/* The upstream group writer is used directly, in its table order. Keep the
 * ViceFX bridge inactive until it completes, and preserve a rollback copy. */
static int install_menu(void) {
    enum {N=sizeof g_names/sizeof *g_names};
    const struct pgroup menu={"VICEFX native Settings",g_names,N};
    static uint8_t previous[65536],expected[2048],current[2048],planned[2048];
    static size_t at[N];
    struct vfx_ui_shared old_channel,channel={.magic=VFX_UI_MAGIC,.version=VFX_UI_VERSION,
        .count=sizeof vfx_description_rvas/sizeof *vfx_description_rvas},verify={0};
    int state=group_state(g_base,&menu);
    if(state!=S_ORIG&&state!=S_DONE) {
        lg("Native menu: Leonida group state %d at RVA %#x; installation refused",state,g_odd_rva);return 0;
    }
    if(state==S_ORIG) {
        uint32_t address=0;uint8_t byte=0;
        int occupied=tab_area(g_base,&address,&byte);
        if(occupied) {lg("Native menu: Leonida table-area check failed (%d) at RVA %#x, byte %02x",occupied,address,byte);return 0;}
    }
    size_t used=0;
    for(int i=0;i<N;i++) {
        const struct pline *l=&g_names[i];
        if(l->n>sizeof expected||l->n>sizeof previous-used||
           phys_rw(g_base+l->rva,previous+used,l->n,0)) {
            lg("Native menu: snapshot failed at RVA %#x",l->rva);return 0;
        }
        at[i]=used;used+=l->n;
    }
    if(phys_rw(g_base+VFX_UI_RVA,&old_channel,sizeof old_channel,0)) {
        lg("Native menu: bridge storage unreadable at RVA %#x",VFX_UI_RVA);return 0;
    }
    for(unsigned i=0;i<channel.count;i++)channel.description_rva[i]=vfx_description_rvas[i];
    int ok=!own_gone(g_pid)&&!phys_rw(g_base+VFX_UI_RVA,&channel,sizeof channel,1)&&
        !phys_rw(g_base+VFX_UI_RVA,&verify,sizeof verify,0)&&!memcmp(&channel,&verify,sizeof channel);
    if(!ok)lg("Native menu: bridge preparation FAILED at RVA %#x (errno %d)",VFX_UI_RVA,errno);
    if(ok&&state==S_ORIG)ok=apply_group(g_base,&menu)==0;
    if(ok) {
        const uint32_t ready=1;uint32_t readback=0;
        const uint64_t word=g_base+VFX_UI_RVA+offsetof(struct vfx_ui_shared,host_ready);
        ok=!phys_rw(word,(void *)&ready,4,1)&&!phys_rw(word,&readback,4,0)&&readback==ready;
        if(!ok)lg("Native menu: bridge activation FAILED at RVA %#x (errno %d)",
                  VFX_UI_RVA+(unsigned)offsetof(struct vfx_ui_shared,host_ready),errno);
    }
    if(ok) {
        tab_here();
        lg("Native menu: Leonida registration path installed %u lines and %u ViceFX controls",(unsigned)N,channel.count);
        return 1;
    }
    /* Failure cleanup does not change the successful upstream installation
     * sequence. Do not overwrite bytes another host changed meanwhile. */
    int stopped=kill(g_pid,SIGSTOP)==0,restored=stopped;
    if(stopped) {
        usleep(10000);
        for(int i=N-1;i>=0&&!own_gone(g_pid);i--) {
            const struct pline *l=&g_names[i];
            if(phys_rw(g_base+l->rva,current,l->n,0)) {restored=0;continue;}
            if(!memcmp(current,previous+at[i],l->n))continue;
            if(line_new(g_base,l,planned,sizeof planned)!=(int)l->n||memcmp(current,planned,l->n)) {
                lg("Native menu: changed bytes at RVA %#x left in place during rollback",l->rva);restored=0;continue;
            }
            if(phys_rw(g_base+l->rva,previous+at[i],l->n,1)||
               phys_rw(g_base+l->rva,current,l->n,0)||memcmp(current,previous+at[i],l->n))restored=0;
        }
        if(!own_gone(g_pid)&&
           (phys_rw(g_base+VFX_UI_RVA,&old_channel,sizeof old_channel,1)||
            phys_rw(g_base+VFX_UI_RVA,&verify,sizeof verify,0)||memcmp(&verify,&old_channel,sizeof verify)))restored=0;
        if(kill(g_pid,SIGCONT))lg("Native menu: game resume failed (errno %d)",errno);
    }
    lg("Native menu: failed installation rollback %s",restored?"verified":"could not be verified");
    return 0;
}
#undef phys_rw

