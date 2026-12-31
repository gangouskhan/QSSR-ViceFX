#define G6_REDUCED 1
#define G6_FSR4_F4 1
#define G6_FSR3 1
#include "../menu_draw.h"
#include "../../one/cave_layout.h"
#include <assert.h>
#include <initializer_list>
#include <stdio.h>

int main() {
    const char *allowed[]={"f4-fg","f4-x3","f4-x4","fsr3","gens0","f5-pin4","patch-120hz",
        "tclight","trainer","tr-anchor-b","menukey-hold"};
    const char *removed[]={"fsr4","fsr4-full","lsfg","upscaler-taa","render-720","output-4k","lodbias-auto",
        "patch-gfxtab","patch-gamegfx","patch-seriess","patch-weather","patch-fov-120","vp-gore","xml-gore",
        "stab","look","rcas-high","color-cinema","film-grain","film-hal","film-bloom","film-ei","film-con",
        "film-hdr","film-id","film-str","film-ver","lens-id","dof-test","fan-50","testpad","stats","dcbdump","f4q-focus-insert"};
    char path[160];
    for (auto id:allowed) { snprintf(path,sizeof(path),"/data/viceFx/ps5-fg-%s",id); assert(reduced_switch_allowed(path)); }
    for (auto id:removed) { snprintf(path,sizeof(path),"/data/viceFx/ps5-fg-%s",id); assert(!reduced_switch_allowed(path)); }
    assert(!reduced_switch_allowed("/data/VI-QSSR/anything"));
    assert(!reduced_patch_allowed("noblur"));
    assert(!reduced_patch_allowed("pssr-off"));
    assert(!reduced_patch_allowed("fx-lifetime"));
    for (int model=0;model<3;model++) for (int hdr=0;hdr<2;hdr++) for (int gen=0;gen<3;gen++) {
        md_state s={};s.pro=model==2;s.hdr=hdr;s.v[IT_GEN]=gen;
        md_build_pages(s);
        int n=0;md_page_items(0,&n);assert(n==6);
        const int main[]={IT_MODE,IT_F4FG,IT_FGMULT,IT_GEN,IT_TUNING,IT_MENUKEY};
        for(int i=0;i<n;i++) assert(g_md_rowid[0][i]==main[i]);
        md_page_items(1,&n);assert(n==4);
        for(int pg: {2,3,4,MD_GG,MD_LK,MD_VP,MD_WA,MD_WL,MD_WX,MD_WC}) {
            md_page_items(pg,&n);assert(n==0);
        }
    }
    assert(g_wf_caps==0);
    assert(WF_PAGE_IDS[0][0]==WF_R_LIGHT && WF_PAGE_IDS[0][1]==-1);
    for(int i=1;i<WF_NPG;i++) assert(WF_PAGE_IDS[i][0]==-1);
    static wf_page g={};
    g.n=1;g.e[0].id=59;
    wf_set(g,59,100,0,50,100);
    assert(wf_id(g)==59); /* A valid saved ON pick, not an empty test fixture. */
    g.grain=g.hal=g.bloom=g.streak=g.mist=g.input=g.grainhl=3;g.ei=7;g.con=g.hdr=0;g.dfile=5;g.cgask=99;
    wf_publish(g);
    assert(!g_wf_live_id);
    assert(!g_wf_live_grain && !g_wf_live_hal && !g_wf_live_bloom && !g_wf_live_streak);
    assert(!g_wf_live_mist && !g_wf_live_input && !g_wf_live_grainhl && !g_wf_live_ei);
    assert(g_wf_live_con==WF_CON_PCT_DEF && g_wf_live_hdr==100);
    assert(!g_wf_live_lens && !g_wf_live_dof && !g_wf_live_xca && !g_wf_live_xvig && !g_wf_live_xradial);
    assert(!g_wf_live_ev && !g_wf_live_cgask);
    assert(!wf_press(g,WF_R_FILM,1,false));
    assert(!wf_press(g,WF_R_STR,1,false));
    assert(!wf_press(g,WF_R_GRAIN,1,false));
    assert(!wf_press(g,WF_R_HAL,1,false));
    static uint8_t padding[CL_HI-CL_LO]={};
    cl_range external[]={{0x8f6a600u,0x1100u},{0x8f69380u,0x80u}};
    cl_piece pieces[]={
        {"launch",0x8f6a000u,4096,0},
        {"loader",0x8f6b000u,2176,0},
        {"counters",0x8f6af80u,64,0}
    };
    assert(cl_place(padding,0,external,2,pieces,3)<0);
    for(auto &piece:pieces) for(auto &reserved:external)
        assert(piece.va+piece.len<=reserved.va || piece.va>=reserved.va+reserved.len);
    puts("Reduced policy: removed settings blocked; only retained pages reachable; film selection and stale effects stay disabled.");
    puts("Code layout: ViceFX launch, loader and counter blobs fit clear of the standalone QSSR reservation.");
}
