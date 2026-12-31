/* Test the generated renderer table on mock memory. No PS5 connection. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#ifdef _MSC_VER
typedef int pid_t;
#endif
#include "data_qssr.h"
#include "qssr/qssr.h"
#include "qssr/exports.h"
#include "settings.h"
#ifndef G6_COMBINED_UI
#define G6_COMBINED_UI 0
#endif
#define POOL_DELTA (G6_COMBINED_UI ? 1024u : 0u)
static int g_late,g_own_gone,g_pid,stopped,writes,fail,model,live,bad_symbol,pro;
static int checked,preloaded,qs_available,reads,lookups,stops,notice_count;
static enum qs_module_result file_result,alt_result;
static char notice[256];
static int moved;
static int sdk_matched,sdk_fail,sdk_calls;
static const char *qs_sdk_select(const char *title,const char *source,struct qs_module_info *file) {
    assert(!strcmp(title,"PPSA01547") || !strcmp(title,"PPSA38500"));
    ++sdk_calls;
    if (sdk_fail) return NULL;
    if (!sdk_matched) return source;
    memset(file->sha256,0xcd,sizeof file->sha256);
    return QS_SDK_MODULE_PATH;
}
static enum qs_module_result qs_verify_module(const char *path,size_t n,const uint8_t digest[32],struct qs_module_info *out) {
    assert(n==927818 && digest[0]==0x3e && digest[31]==0x18);
    ++checked;
    int primary=!strcmp(path,"/data/VI-QSSR/libScePsmlMfsr2b.prx");
    assert(primary || !strcmp(path,"/data/QSSR/libScePsmlMfsr2b.prx"));
    enum qs_module_result result=primary ? file_result : alt_result;
    out->offsets=qs_reference;
    memset(out->sha256,primary ? 0xab : 0x04,sizeof out->sha256);
    if (result==QS_FILE_UNTESTED) out->offsets.rva[QS_IDX_dispatch]+=primary ? 0x220 : 0x440;
    return result;
}
static uint64_t g_base;
static unsigned char packets[QS_PM4_END-QS_PM4], arena[QS_LIMIT-QS_CODE], state[QS_END-QS_STATE], bytes[42][19];
static uint8_t refresh[3],render_ready;
static uint32_t current,caps;
static uint64_t provider;
static int refused;
static int qs_read(uint64_t addr,void *data,size_t n) {
    ++reads;
    memset(data,0,n);
    if (addr==QS_MODEL_KNOWN) *(unsigned char *)data=model;
    if (addr==QS_IS_PRO) *(unsigned char *)data=pro;
    if (addr==QS_SELECTED) *(unsigned char *)data=live;
    if (addr>=QS_STATE && addr+n<=QS_END) memcpy(data,state+(addr-QS_STATE),n);
    if (addr==QS_REFRESH) memcpy(data,refresh,n);
    if (addr==QS_RENDER_READY) *(uint8_t *)data=render_ready;
    if (addr==QS_CURRENT) memcpy(data,&current,n);
    if (addr==QS_CAPS) memcpy(data,&caps,n);
    if (addr==QS_PROVIDER) memcpy(data,&provider,n);
    return 0;
}
static int game_stop(void) { assert(!stopped); ++stops; stopped=1; return 0; }
static void game_cont(void) { assert(stopped); stopped=0; }
static unsigned char *at(uint64_t addr,size_t n);
static int qs_matches(uint64_t addr,const void *value,size_t n) { return !memcmp(at(addr,n),value,n); }
static int qs_put(uint64_t addr,const void *value,size_t n) {
    if (addr==QS_REFRESH) {
        assert(n==1 && !stopped);
        if (refused) return 0;
        memcpy(refresh,value,n);
        return 1;
    }
    memcpy(at(addr,n),value,n);
    if (addr>=QS_PM4) return 1;
    assert(stopped);
    return ++writes!=fail;
}
static char selection[256];
static int selections;
static void lg(const char *s,...) {
    if (strncmp(s,"Selected ",9)) return;
    ++selections;
    va_list args;
    va_start(args,s);
    vsnprintf(selection,sizeof selection,s,args);
    va_end(args);
}
static void notify(const char *s,...) {
    ++notice_count;
    va_list args;
    va_start(args,s);
    vsnprintf(notice,sizeof notice,s,args);
    va_end(args);
}
static int kernel_dynlib_handle(int p,const char *s,uint32_t *m) {
    (void)p;
    ++lookups;
    if (!strcmp(s,QS_MODULE)) {
        if (!preloaded) return -1;
        *m=3;
    } else *m=1;
    return 0;
}
static intptr_t kernel_dynlib_mapbase_addr(int p,int m) { (void)p;(void)m;return 0x10000; }
static intptr_t kernel_dynlib_dlsym(int p,int h,const char *name) {
    (void)p;(void)h;assert(!strcmp(name,"sceKernelLoadStartModule") || !strcmp(name,"sceKernelUsleep") || !strcmp(name,"sceKernelAvailableDirectMemorySize"));return 1;
}
static intptr_t kernel_dynlib_resolve(int p,int h,const char *name) {
    (void)p;assert(h==3);
    static const char *const symbols[]={"qK6Ll0jePDs","P8Nv6GNg6Ik","xzuzGRZyEtc","gSu+8EdfrVI",
                                         "+f2lu7RLR8w","TYJO30eBgDU","SRRwSchoJ8Q","PZazHznDmRk"};
    for (int i=0;i<8;i++) if (!strcmp(symbols[i],name))
        return 0x100d0+16*i+(i==7 ? moved+bad_symbol : 0);
    return 0;
}
#ifdef VI_QSSR_LIVE_INPUT
static int restored=-1;
static void qs_restore_choice(int index) { restored=index; }
#endif
#include "qssr/host.h"
#define NR (sizeof qs_routes/sizeof *qs_routes)
_Static_assert(NR==17 && QS_POOL_COUNT==10 && QS_POOL_MIB==6160 && QS_POOL_4K_MIB==6072,"review renderer changes");
static unsigned char *at(uint64_t addr,size_t n) {
    if (addr>=QS_STATE && addr+n<=QS_END) return state+(addr-QS_STATE);
    if (addr>=QS_PM4 && addr+n<=QS_PM4_END) return packets+(addr-QS_PM4);
    if (addr>=QS_CODE && addr+n<=QS_LIMIT) return arena+(addr-QS_CODE);
    for (unsigned i=0;i<NR;i++) if (addr==qs_routes[i].site && n==qs_routes[i].size) return bytes[i];
    assert(0);return NULL;
}
static void reset(void) {
    sdk_matched=sdk_fail=sdk_calls=0;
    file_result=QS_FILE_OK;
    alt_result=QS_FILE_MISSING;
    notice[0]=0;
    notice_count=checked=preloaded=reads=lookups=stops=0;
    qs_begin_launch("PPSA01547");
    assert(!notice_count && checked==1 && !strcmp(qs_module_path,QS_MODULE_PATH));
    provider=current=caps=render_ready=0;
    memset(refresh,0,sizeof refresh);
    writes=stopped=qs_installed=live=pro=bad_symbol=fail=moved=0;
    model=1;
    memset(packets,0,sizeof packets);
    memset(arena,0,sizeof arena); memset(state,0,sizeof state); qs_last_phase=-1; qs_waiting=qs_next_check=0;
    for (unsigned i=0;i<NR;i++) memcpy(bytes[i],qs_routes[i].before,qs_routes[i].size);
}
static void menu_fallback(void) {
    reset();
    FILE *f=tmpfile();
    assert(f);
    fputs("QSSR=On\nInput=1112p\nOutput=1440p\nSharpness=15\n",f);
    rewind(f);
    settings=read_settings(f);
    fclose(f);
    preloaded=1;
    qs_start();
    assert(qs_installed && !qs_waiting);
    struct qs_report r={.enabled=1,.active=1,.phase=QS_BOUND};
    memcpy(state,&r,sizeof r);
    qs_tick(1);
    assert(!notice_count);
    qs_menu_unavailable(2);
    qs_tick(3);
    assert(!notice_count); /* Selected, but no frame yet. */
    r.phase=QS_DRAWING;
    r.frames=1;
    memcpy(state,&r,sizeof r);
    qs_tick(1003);
    assert(notice_count==1 && !strcmp(notice,
        "Active. No QSSR menu in Settings.\nsettings.txt | On | 1112p to 1440p | Sharpness 15"));
    qs_tick(15000);
    assert(notice_count==1 && !memcmp(state,&r,sizeof r) && !refresh[0]);

    reset();
    settings=(struct preferences){0,960,2160,0};
    preloaded=1;
    qs_start();
    r=(struct qs_report){.enabled=1,.phase=QS_STANDBY};
    memcpy(state,&r,sizeof r);
    qs_tick(1);
    assert(!notice_count); /* Working menu stays quiet. */
    qs_menu_unavailable(2);
    qs_tick(3); /* Same phase as the last poll. */
    assert(notice_count==1 && !strcmp(notice,
        "Inactive. No QSSR menu in Settings.\nsettings.txt | Off | 960p to 2160p | Sharpness 0"));

    reset();
    settings.enabled=1;
    preloaded=1;
    qs_start();
    r=(struct qs_report){.phase=QS_UNAVAILABLE,.error=-1};
    memcpy(state,&r,sizeof r);
    qs_tick(1);
    int prior=notice_count;
    qs_menu_unavailable(2);
    qs_tick(3);
    assert(notice_count==prior+1 && strstr(notice,"Inactive.") && strstr(notice,"settings.txt | On"));
    assert(settings.enabled && !refresh[0]);

    qs_menu_unavailable(4);
    qs_menu_notice(NULL,5);
    assert(notice_count==prior+1);
    qs_menu_notice(NULL,10004);
    assert(notice_count==prior+2 && strstr(notice,"Status unconfirmed"));
    qs_menu_unavailable(10005);
    reset();
    assert(!qs_menu_notice_until);
}
int main(void) {
    menu_fallback();
    static const unsigned choices[]={1440,1112,1080,960,900,846,720,480};
    static const unsigned widths[]={2560,1976,1920,1706,1600,1504,1280,853};
    _Static_assert(QS_INPUT_COUNT==8,"review resolution presets");
    for (unsigned i=0;i<QS_INPUT_COUNT;i++) for (unsigned k=0;k<2;k++) {
        reset();
        settings=(struct preferences){0,choices[i],k?2160:1440,0};
        qs_start();
        struct qs_state preset;
        memcpy(&preset,state,sizeof preset);
        float multiplier;
        memcpy(&multiplier,&preset.input_scale,sizeof multiplier);
        assert(qs_installed && preset.input_lines==choices[i] && preset.output_lines==(k?2160u:1440u));
        assert((unsigned)(3840*multiplier)==widths[i] && (unsigned)(2160*multiplier)==choices[i]);
        assert(qs_pool_mib(&preset)==((k?6072u:6160u)-POOL_DELTA));
    }
    settings=(struct preferences){0,1080,1440,0};
    reset();
    sdk_matched=1;
    qs_begin_launch("PPSA38500");
    assert(qs_available && !strcmp(qs_module_path,QS_SDK_MODULE_PATH));
    assert(strstr(selection,QS_SDK_MODULE_PATH " (untested)") && qs_selected_offsets.rva[QS_IDX_dispatch]==0x140);
    qs_start();
    struct qs_state sdk_initial;
    memcpy(&sdk_initial,state,sizeof sdk_initial);
    assert(qs_installed && !strcmp(sdk_initial.module,QS_SDK_MODULE_PATH));
    reset();
    sdk_fail=1;
    qs_begin_launch("PPSA38500");
    qs_start();
    assert(!qs_available && !qs_installed && !writes);
    puts("SDK copy selection, unchanged export RVAs and changed-source rejection passed");
#ifdef VI_QSSR_DEBUG
    /* Descriptor words from the first 1080p -> 1440p console trace. */
    const uint32_t scene[]={0,0xc4700000,0x10dc1df}, output[]={0,0xc4700000,0x167c27f};
    assert(qs_surface_width(scene)==1920 && qs_surface_height(scene)==1080);
    assert(qs_surface_width(output)==2560 && qs_surface_height(output)==1440);
#endif
    struct qs_state higher={.output_lines=2160};
    reset(); assert(!qs_publish(&(struct qs_state){.output_lines=1800}) && !writes);
    reset(); assert(qs_publish(&higher) && writes==NR);
    for (unsigned i=QS_POOL_START;i<QS_POOL_START+QS_POOL_COUNT;i++) {
        uint64_t original, adjusted, applied;
        assert(qs_routes[i].size==8);
        memcpy(&applied,bytes[i],8);
        assert(applied==((6072ull-POOL_DELTA)<<20));
        memcpy(&original,qs_routes[i].before,8); memcpy(&adjusted,qs_routes[i].after,8);
        assert(original==(6236ull<<20) && adjusted==(6160ull<<20));
    }
    const char *const titles[]={"PPSA01547","PPSA38500"};
    for (unsigned t=0;t<sizeof titles/sizeof *titles;t++) {
        reset(); qs_begin_launch(titles[t]); qs_start();
        assert(qs_available && qs_installed && writes==NR);
        for (unsigned i=0;i<NR;i++) {
            reset(); qs_begin_launch(titles[t]); bytes[i][0]^=1;
            assert(!qs_publish(&higher) && !writes);
            qs_start(); assert(!writes && !qs_installed);
        }
    }
    assert(!game_title_known("PPSA385001") && !game_title_known("PPSA29660"));
    puts("PPSA01547 and PPSA38500 accept the shared renderer and reject changes at every site");
    reset(); model=0; qs_start(); assert(!writes);
    reset(); pro=1; qs_start(); assert(!writes);
    reset(); live=1; qs_start(); assert(!writes);
    static const char *const errors[]={NULL,"Missing ","Cannot read ","Incompatible "};
    for (int loaded=0;loaded<=1;loaded++)
    for (int primary=QS_FILE_OK;primary<=QS_FILE_UNTESTED;primary++)
    for (int alt=QS_FILE_OK;alt<=QS_FILE_UNTESTED;alt++) {
        reset();
        preloaded=loaded;
        qs_installed=qs_waiting=1;    /* the previous game had a valid module */
        file_result=(enum qs_module_result)primary;
        alt_result=(enum qs_module_result)alt;
        selections=0;
        qs_begin_launch("PPSA01547");
        assert(checked==(primary==QS_FILE_OK ? 2 : 3));
        int tested=primary==QS_FILE_OK || alt==QS_FILE_OK;
        if (!tested && primary==QS_FILE_UNTESTED) moved=0x220;
        else if (!tested && alt==QS_FILE_UNTESTED) moved=0x440;
        qs_start();
        if (tested || primary==QS_FILE_UNTESTED || alt==QS_FILE_UNTESTED) {
            const char *want=primary==(tested ? QS_FILE_OK : QS_FILE_UNTESTED) ? QS_MODULE_PATH : QS_ALT_MODULE_PATH;
            char expected[256];
            snprintf(expected,sizeof expected,"Selected %s (%s) SHA-256 %s",want,tested ? "tested" : "untested",
                     !strcmp(want,QS_MODULE_PATH) ? "abababababababababababababababababababababababababababababababab"
                                                  : "0404040404040404040404040404040404040404040404040404040404040404");
            assert(selections==1 && !strcmp(selection,expected));
            struct qs_state initial;
            assert(qs_available && qs_installed && !strcmp(qs_module_path,want));
            if (!loaded) {
                struct qs_report linking={.module=3,.phase=QS_LINKING};
                memcpy(state,&linking,sizeof linking);
                qs_tick(1);
                qs_tick(2);
            }
            memcpy(&initial,state,sizeof initial);
            assert(initial.report.linked==1 && (intptr_t)initial.api.dispatch==0x10140+moved);
            assert(notice_count==!tested);
            if (!tested) assert(strstr(notice,"Untested QSSR module"));
            assert(!strcmp(initial.module,want));
            assert(!strcmp(QS_SETTINGS_PATH,"/data/VI-QSSR/settings.txt"));
            assert(!strcmp(QS_SETTINGS_PATH ".tmp","/data/VI-QSSR/settings.txt.tmp"));
            assert(!strcmp(QS_LOG_PATH,"/data/VI-QSSR/payload.log"));
            continue;
        }
        qs_tick(100);
        assert(!selections);
        assert(!qs_publish(&higher));
        assert(!qs_available && !qs_module_path && !qs_installed && !qs_waiting);
        int error=primary==QS_FILE_MISSING ? alt : primary;
        assert(notice_count==1 && strstr(notice,errors[error])==notice);
        if (error==QS_FILE_MISSING)
            assert(strstr(notice,QS_MODULE) && strstr(notice,"/data/VI-QSSR/") && strstr(notice,"/data/QSSR/"));
        else assert(strstr(notice,primary==QS_FILE_MISSING ? QS_ALT_MODULE_PATH : QS_MODULE_PATH));
        assert(!reads && !lookups && !stops && !writes);
        file_result=QS_FILE_OK;
        qs_begin_launch("PPSA00000");
        qs_start();
        assert(checked==3 && !qs_available && !reads && !lookups && !stops && !writes);
        qs_begin_launch("PPSA38500");
        qs_start();
        assert(checked==4 && qs_available && qs_installed && writes==NR && notice_count==1);
    }
    puts("Both PRX paths, SHA-256 logging, tested priority, moved exports, warning, settings and failure messages passed");
    reset(); file_result=QS_FILE_UNTESTED; preloaded=1;
    qs_begin_launch("PPSA01547"); qs_start();
    assert(!writes && !qs_available && !qs_installed && notice_count==2 && strstr(notice,"exports differ"));
    file_result=QS_FILE_OK;
    qs_begin_launch("PPSA01547"); qs_start();
    assert(qs_installed && notice_count==2);
    reset(); packets[0]=1; qs_start(); assert(!writes && !qs_installed);
    reset(); arena[0]=1; qs_start(); assert(!writes && !qs_installed);
    reset(); state[0]=1; qs_start(); assert(!writes && !qs_installed);
    reset(); bad_symbol=1; preloaded=1; qs_start(); assert(!writes && !qs_installed);
    reset(); bad_symbol=1; qs_start(); assert(qs_installed && qs_waiting);
    struct qs_report r={.module=3,.phase=QS_LINKING};
    memcpy(state,&r,sizeof r); qs_tick(1);
    struct qs_state bad;
    memcpy(&bad,state,sizeof bad);
    assert(!qs_waiting && bad.report.linked==2 && !bad.api.initialize);
    bad.report.phase=QS_UNAVAILABLE;
    memcpy(state,&bad,sizeof bad);
    qs_tick(1001);
    assert(notice_count==1 && strstr(notice,"export check failed"));
    for (unsigned i=1;i<=NR;i++) {
        reset(); fail=i; assert(!qs_publish(&higher) && !stopped && qs_original());
        reset(); fail=i; qs_start();
        assert(!stopped && !qs_installed && qs_original());
    }
    reset(); qs_start();
    assert(!stopped && qs_installed && writes==NR && qs_waiting);
    struct qs_state s;
    memcpy(&s,at(QS_STATE,sizeof s),sizeof s);
    assert(s.input_lines==1080 && s.output_lines==1440 && !s.report.enabled && s.start_module && s.sleep_us && !strcmp(s.module, QS_MODULE_PATH));
    for (unsigned i=0;i<NR;i++) {
        if(i>=QS_POOL_START&&i<QS_POOL_START+QS_POOL_COUNT) {
            const uint64_t expected=(uint64_t)(G6_COMBINED_UI?5136u:6160u)<<20;
            assert(qs_routes[i].size==sizeof expected&&!memcmp(bytes[i],&expected,sizeof expected));
        } else assert(!memcmp(bytes[i],qs_routes[i].after,qs_routes[i].size));
    }
    qs_tick(1);
    memcpy(state,&r,sizeof r); qs_tick(5);
    memcpy(&s,state,sizeof s);
    assert(!qs_waiting && s.report.linked==1 && s.api.dispatch);
    assert(s.start_disabled);
#if QS_IS_PRO == 0xe003cd0u
    assert(qs_routes[0].site==0x61f57b6 && qs_routes[1].site==0x61f5a43 && qs_routes[2].site==0x61f5ca0);
    assert(qs_routes[3].site==0x61f98e0 && qs_routes[4].site==0x36f9c5d);
    assert(qs_routes[5].site==0x6414689 && qs_routes[NR-1].site==0x84595c2);
#elif QS_IS_PRO == 0xe0e7650u
    assert(qs_routes[0].site==0x62e6c96 && qs_routes[1].site==0x62e6f23 && qs_routes[2].site==0x62e7180);
    assert(qs_routes[3].site==0x62eadc0 && qs_routes[4].site==0x384294b);
    assert(qs_routes[5].site==0x64fe389 && qs_routes[NR-1].site==0x84e4c92);
#endif
    live=render_ready=1;
    current=6; provider=QS_TAA; caps=0x120;
    r=(struct qs_report){.enabled=1,.active=1,.requested=1,.phase=QS_DRAWING,.frames=99};
    memcpy(state,&r,sizeof r);
    assert(qs_mode()==1);
    refresh[1]=1;
    assert(qs_request(0,100)==-2 && !refresh[0]);
    refresh[1]=0; provider=QS_UPSCALER;
    assert(qs_request(0,100)==-2 && !refresh[0]);
    provider=QS_TAA; refused=1;
    assert(qs_request(0,100)==-1 && !refresh[0] && state[offsetof(struct qs_report,requested)]==1);
    refused=0;
#ifndef VI_QSSR_LIVE_INPUT
    settings.input=960;
#endif
    for (int j=0;j<6;j++) {
        int target=j%2;
        assert(qs_request(target,5000*j+700)==0 && refresh[0]==1);
        assert(qs_mode()==target && qs_request(!target,5000*j+710)==-2);
        memcpy(&r,state,sizeof r);
        assert(r.active!=target && r.requested==target && caps==0x120);
        assert(current==6 && provider==QS_TAA);
        r.active=target; ++r.rebuilds; r.phase=target?QS_DRAWING:QS_STANDBY;
        memcpy(state,&r,sizeof r);
        refresh[0]=0;
        qs_tick(5000*j+1000);
        assert(!qs_change_until && qs_mode()==target);
    }
#ifdef VI_QSSR_LIVE_INPUT
    /* Scroll twice, then rebuild once. No acknowledgement until a
       new frame is recorded at the requested dimensions. */
    memcpy(&r,state,sizeof r);
    r.input_pair=qs_size(input_index(1080)); r.view_h=1080; r.view_w=1920;
    memcpy(state,&r,sizeof r);
    assert(qs_stage_input(-1,27000)==-1 && qs_stage_input(QS_INPUT_COUNT,27000)==-1);
    assert(qs_stage_input(0,27000)==0 && qs_stage_input(1,28000)==0);
    qs_size_tick(&r,29000);
    assert(!refresh[0] && !qs_input_sent && qs_input_choice==1);
    qs_size_tick(&r,29400);
    assert(refresh[0] && qs_input_sent && qs_stage_input(3,29500)==-2);
    refresh[0]=0;
    r.input_pair=qs_size(1); ++r.rebuilds;
    qs_size_tick(&r,29600); assert(qs_input_sent);
    r.view_w=1976; r.view_h=1112; ++r.frames;
    memcpy(state,&r,sizeof r);
    qs_size_tick(&r,29700);
    assert(!qs_input_due && !qs_input_sent && !refresh[0]);
#else
    /* A newly saved preset must survive Off/On without updating this session. */
    qs_tick(30000);
    memcpy(&s,state,sizeof s);
    assert(!refresh[0] && s.input_request==qs_size(input_index(1080)) && qs_input_choice==input_index(1080));
#endif
    assert(qs_set_sharpness(101)<0 && qs_set_sharpness(-1)<0);
    for (int i=0;i<=100;i++) {
        assert(!qs_set_sharpness(i));
        memcpy(&r,state,sizeof r);
        assert(r.sharpness==qs_float_bits(i/100.0f) && !refresh[0]);
    }
    assert(!qs_set_sharpness(0));
#ifdef VI_QSSR_LIVE_INPUT
    assert(!qs_stage_input(4,30000));
    refused=1; qs_size_tick(&r,31500); refused=0;
    assert(!qs_input_due && !qs_input_sent && restored==1 && qs_input_choice==1);
#endif
    assert(qs_request(0,32000)==0);
    refresh[0]=0;
    qs_tick(45000);
    assert(!qs_change_until && qs_mode()==1 && state[offsetof(struct qs_report,requested)]==1);
#ifdef VI_QSSR_LIVE_INPUT
    assert(!qs_stage_input(7,46000));
    qs_size_tick(&r,48000);
    assert(qs_input_sent && refresh[0]); refresh[0]=0;
    r.phase=QS_AUX; qs_size_tick(&r,64000);
    assert(qs_input_sent && !refresh[0]);
    r.phase=QS_BOUND; r.input_pair=qs_size(7); r.stage=0;
    qs_size_tick(&r,65000); assert(qs_input_sent && !refresh[0]);
    r.phase=QS_SKIPPED;
    qs_size_tick(&r,78000);
    assert(!qs_input_sent && refresh[0] && qs_input_choice==1);
    refresh[0]=0;
    r.active=r.requested=0; r.phase=QS_STANDBY;
    memcpy(state,&r,sizeof r);
    assert(!qs_stage_input(6,80000) && !qs_input_due && !refresh[0]);
    memcpy(&s,state,sizeof s);
    assert(s.input_request==qs_size(6) && s.report.input_pair==qs_size(7));
    r.enabled=0;
    memcpy(state,&r,sizeof r);
    assert(!qs_stage_input(0,81000) && !refresh[0] && qs_input_choice==0);
#else
    reset();
    qs_start();
    memcpy(&s,state,sizeof s);
    assert(qs_installed && s.input_lines==960 && !refresh[0]);
#endif
    qs_installed=0;
    assert(qs_request(1,82000)==0 && !refresh[0] && qs_mode()==-1);
    puts("QSSR guards, live switches with the TAA provider, busy/timeout and every graphics rollback passed");
}
