/* Base PS5 renderer, compiled once per supported GTA VI version. */
#include "game_build.h"
#include "qs_features.h"
#include "qssr.h"
#include "exports.h"
#include "data_qssr.h"
struct qs_route { uint32_t site; uint8_t size,before[19],after[19]; };
#include "qssr_code.h"
#include "qssr_sizes.h"
#ifdef VI_QSSR_DEBUG
#define QS_TRACE(...) lg(__VA_ARGS__)
#else
#define QS_TRACE(...) ((void)0)
#endif
_Static_assert(sizeof qs_code <= QS_LIMIT-QS_CODE,"QSSR code exceeds reservation");
_Static_assert(sizeof qs_packets <= QS_PM4_END-QS_PM4,"QSSR frame code exceeds reservation");
static int qs_installed, qs_waiting;
static const char *qs_module_path;
static struct qs_offsets qs_selected_offsets;
static int qs_last_phase;
static int qs_sdk_blocked;
static int qs_sdk_failure(const struct qs_report *r) {
    return r->phase==QS_UNAVAILABLE && !r->enabled && !r->linked &&
           (uint32_t)r->error==0x80020063u;
}
static const char *qs_startup_error_name(unsigned origin) {
    switch (origin) {
    case QS_LOAD_RETURN: return "loader return";
    case QS_START_RESULT: return "module start result";
    default: return "unknown";
    }
}
static void qs_sdk_notice(void) {
    notify("QSSR could not start (SDK version error 0x80020063). GTA VI is using TAA.");
}
static int64_t qs_next_check;
static int qs_announced;
static int64_t qs_menu_notice_until;
static int64_t qs_change_until;
static int qs_change_target;
static const uint16_t qs_lines[]={QS_INPUT_LINES};
static int qs_input_choice,qs_sharpness;
#ifdef VI_QSSR_LIVE_INPUT
static int qs_input_sent;
static int64_t qs_input_due,qs_input_until;
static uint64_t qs_prior_input;
static uint32_t qs_input_frames;
static void qs_restore_choice(int index);
#endif
static uint32_t qs_float_bits(float v) {
    uint32_t bits;
    memcpy(&bits,&v,sizeof v);
    return bits;
}
static uint64_t qs_size(int index) {
    uint32_t h=qs_lines[index];
    return ((uint64_t)qs_float_bits(h/2160.0f)<<32) | h;
}
#ifdef VI_QSSR_LIVE_INPUT
static int qs_write_input(uint64_t size,uint64_t old) {
    uint64_t at=g_base+QS_STATE+offsetof(struct qs_state,input_request);
    if (qs_put(at,&size,sizeof size)) return 1;
    if (!g_own_gone) qs_put(at,&old,sizeof old);
    return 0;
}
#endif

static void qs_log_module(const char *path,const uint8_t digest[32],int tested) {
    static const char hex[]="0123456789abcdef";
    char hash[65];
    for (unsigned i=0;i<32;i++) {
        hash[2*i]=hex[digest[i]>>4];
        hash[2*i+1]=hex[digest[i]&15];
    }
    hash[64]=0;
    lg("Selected %s (%s) SHA-256 %s",path,tested ? "tested" : "untested",hash);
}

/* Check the separate file once per game launch, including when a module of
   the same name is already loaded. Missing files are a normal stock launch. */
static void qs_begin_launch(const char *title) {
    qs_installed=qs_announced=qs_waiting=0;
    qs_menu_notice_until=0;
    qs_last_phase=-1;
    qs_sdk_blocked=0;
    qs_change_until=0;
    qs_next_check=0;
    qs_available=0;
    qs_module_path=NULL;
    qs_selected_offsets=(struct qs_offsets){0};
    if (!game_title_known(title)) return;
    const char *selected=QS_MODULE_PATH;
    struct qs_module_info file;
    enum qs_module_result result=qs_verify_module(selected,QS_MODULE_BYTES,qs_module_sha256,&file);
    if (result!=QS_FILE_OK) {
        struct qs_module_info other;
        enum qs_module_result alt=qs_verify_module(QS_ALT_MODULE_PATH,QS_MODULE_BYTES,qs_module_sha256,&other);
        /* Prefer a tested revision in either folder. Break ties in favour of VI-QSSR. */
        if (alt==QS_FILE_OK || (alt==QS_FILE_UNTESTED && result!=QS_FILE_UNTESTED) ||
            result==QS_FILE_MISSING) {
            selected=QS_ALT_MODULE_PATH;
            file=other;
            result=alt;
        }
    }
    switch (result) {
    case QS_FILE_OK:
    case QS_FILE_UNTESTED: {
        const char *original=selected;
        selected=qs_sdk_select(title,original,&file);
        if (!selected) {
            notify("QSSR source changed during SDK matching. QSSR skipped.");
            break;
        }
        qs_module_path=selected;
        qs_selected_offsets=file.offsets;
        qs_available=1;
        qs_log_module(selected,file.sha256,result==QS_FILE_OK && !strcmp(selected,original));
        if (result==QS_FILE_UNTESTED)
            notify("Untested QSSR module. Visual glitches or crashes are possible.");
        break;
    }
    case QS_FILE_MISSING:
        notify("Missing " QS_MODULE ". Place it in " QS_DATA_DIR "/ or " QS_ALT_DIR "/.");
        break;
    case QS_FILE_UNREADABLE:
        notify("Cannot read %s. QSSR skipped.",selected);
        break;
    case QS_FILE_INVALID:
        notify("Incompatible %s. QSSR skipped.",selected);
        break;
    }
}

/* Install the adapter only before GTA builds its first graph. The game caches its provider
   separately from the capability mask, including during resolution changes. */
static int qs_early(void) {
    uint8_t pro, known, selected;
    uint32_t mask;
    uint64_t provider;
    return !g_late && !qs_read(g_base+QS_MODEL_KNOWN,&known,1) && known==1 &&
           !qs_read(g_base+QS_IS_PRO,&pro,1) && !pro &&
           !qs_read(g_base+QS_SELECTED,&selected,1) && !selected &&
           !qs_read(g_base+QS_CAPS,&mask,4) && !mask &&
           !qs_read(g_base+QS_PROVIDER,&provider,8) && !provider;
}

static int qs_original(void) {
    for (size_t i=0;i<sizeof qs_routes/sizeof *qs_routes;i++) {
        const struct qs_route *r=&qs_routes[i];
        if (!qs_matches(g_base+r->site,r->before,r->size)) {
            lg("QSSR: incompatible renderer at %x",r->site);
            return 0;
        }
    }
    return 1;
}

/* The output is fixed at launch. Keep the same budget through live Off/On. */
static unsigned qs_pool_mib(const struct qs_state *state) {
    unsigned pool=state->output_lines==2160 ? QS_POOL_4K_MIB : QS_POOL_MIB;
#if QS_WITH_VICEFX
    /* The only pool publisher reserves both renderers in one transaction. */
    pool-=1024u;
#endif
    return pool;
}

static int qs_publish(const struct qs_state *state) {
    static const uint8_t blank_packets[sizeof qs_packets]={0};
    static const uint8_t blank_code[sizeof qs_code]={0};
    static const uint8_t blank_state[sizeof *state]={0};
    if (!qs_available || (state->output_lines!=1440 && state->output_lines!=2160)) return 0;
    const uint64_t budget=(uint64_t)qs_pool_mib(state)<<20;
    if (game_stop()) return 0;
    int ok=0;
    if (qs_early() && qs_original() &&
        qs_matches(g_base+QS_PM4,blank_packets,sizeof blank_packets) &&
        qs_matches(g_base+QS_CODE,blank_code,sizeof blank_code) &&
        qs_matches(g_base+QS_STATE,blank_state,sizeof blank_state) &&
        qs_put(g_base+QS_PM4,qs_packets,sizeof qs_packets) &&
        qs_put(g_base+QS_CODE,qs_code,sizeof qs_code) &&
        qs_put(g_base+QS_STATE,state,sizeof *state)) {
        size_t i=0;
        for (;i<sizeof qs_routes/sizeof *qs_routes;i++) {
            const struct qs_route *r=&qs_routes[i];
            const void *value=r->after;
            if (i>=QS_POOL_START && i<QS_POOL_START+QS_POOL_COUNT) {
                if (r->size!=sizeof budget) break;
                value=&budget;
            }
            if (!qs_put(g_base+r->site,value,r->size)) break;
        }
        ok=(i==sizeof qs_routes/sizeof *qs_routes);
        if (!ok) {
            /* Include the attempted write: its readback may have failed. */
            for (size_t j=i+1;j>0 && !g_own_gone;j--) {
                const struct qs_route *r=&qs_routes[j-1];
                if (!qs_put(g_base+r->site,r->before,r->size))
                    lg("QSSR: failed restoring %x",r->site);
            }
        }
    }
    game_cont();
    return ok;
}

static int qs_exports(uint32_t module,struct qs_api *api) {
    /* Confirm the loader resolved the same eight functions we inspected. */
    intptr_t base=kernel_dynlib_mapbase_addr(g_pid,module);
    if (base<=0) return 0;
#define QS_BIND(name,nid,off) do { \
    intptr_t fn=kernel_dynlib_resolve(g_pid,module,nid); \
    if (fn<=base || fn-base!=qs_selected_offsets.rva[QS_IDX_##name]) { \
        lg("QSSR: unexpected export " #name); return 0; \
    } \
    api->name=(__typeof__(api->name))fn; \
} while (0);
    QS_PSML_EXPORTS(QS_BIND)
#undef QS_BIND
    return 1;
}

static void qs_start(void) {
    if (!qs_available) return;
    struct qs_state state={.label="MainCTX"};
    memcpy(state.module,qs_module_path,strlen(qs_module_path)+1);
    state.start_disabled=!settings.enabled;
    qs_input_choice=input_index(settings.input);
    if (qs_input_choice<0) return;
    qs_sharpness=settings.sharpness;
#ifdef VI_QSSR_LIVE_INPUT
    qs_input_due=qs_input_sent=0;
#endif
    state.input_request=qs_size(qs_input_choice);
    state.report.sharpness=qs_float_bits(qs_sharpness/100.0f);
    state.output_lines=settings.output;
    QS_TRACE("QSSR: %up to %up, start %s",state.input_lines,state.output_lines,state.start_disabled?"TAA":"QSSR");
    if (!qs_early()) {
        lg("QSSR: requires base PS5 before renderer selection, leaving game settings unchanged");
        return;
    }
    if (!qs_original()) {
        lg("QSSR: incompatible game or occupied reservation");
        return;
    }
    uint32_t module=0;
    int loaded=!kernel_dynlib_handle(g_pid,QS_MODULE,&module) && module;
    if (!loaded) {
        QS_TRACE("QSSR: loading %s",state.module);
        uint32_t kernel=0;
        intptr_t start=0;
        static const char *const libs[]={"libkernel.sprx","libkernel_web.sprx","libkernel_sys.sprx"};
        for (size_t i=0;start<=0 && i<sizeof libs/sizeof *libs;i++)
            if (!kernel_dynlib_handle(g_pid,libs[i],&kernel) && kernel)
                start=kernel_dynlib_dlsym(g_pid,kernel,"sceKernelLoadStartModule");
        if (start<=0) {
            lg("QSSR: game module API unavailable");
            return;
        }
        state.start_module=(__typeof__(state.start_module))start;
        intptr_t sleep=kernel_dynlib_dlsym(g_pid,kernel,"sceKernelUsleep");
        if (sleep<=0) { lg("QSSR: timer unavailable"); return; }
        state.sleep_us=(__typeof__(state.sleep_us))sleep;
    } else {
        if (!qs_exports(module,&state.api)) {
            qs_available=0;
            notify("Loaded QSSR exports differ from the selected PRX. QSSR skipped.");
            return;
        }
        state.report.module=module;
        state.report.linked=1;
    }
    qs_installed=qs_publish(&state);
    if (qs_installed)
        QS_TRACE("QSSR: %up graphics pool %u MiB, %u budget sites verified",
           state.output_lines,qs_pool_mib(&state),QS_POOL_COUNT);
    qs_waiting=qs_installed && !loaded;
    if (!qs_installed) lg("QSSR: renderer busy or changed, no activation");
}

/* Only a settled TAA provider can accept a display rebuild. */
static int qs_provider_mode(void) {
    uint8_t selected, ready, flags[3];
    uint32_t current;
    uint8_t active;
    uint64_t provider;
    if (qs_read(g_base+QS_REFRESH,flags,sizeof flags) || flags[0] || flags[1] || flags[2] ||
        qs_read(g_base+QS_RENDER_READY,&ready,1) || ready!=1 ||
        qs_read(g_base+QS_SELECTED,&selected,1) || selected!=1 ||
        qs_read(g_base+QS_STATE+offsetof(struct qs_report,active),&active,1) ||
        qs_read(g_base+QS_CURRENT,&current,4) ||
        qs_read(g_base+QS_PROVIDER,&provider,8)) return -1;
    if (current==6 && provider==g_base+QS_TAA && active<=1) return active;
    return -1;
}

static int qs_set_sharpness(int value) {
    if ((unsigned)value>100) return -1;
    uint32_t bits=qs_float_bits(value/100.0f);
    uint64_t at=g_base+QS_STATE+offsetof(struct qs_report,sharpness);
    if (qs_installed && !qs_put(at,&bits,sizeof bits)) {
        uint32_t old=qs_float_bits(qs_sharpness/100.0f);
        if (!g_own_gone) qs_put(at,&old,sizeof old);
        return -1;
    }
    qs_sharpness=value;
    return 0;
}

#ifdef VI_QSSR_LIVE_INPUT
/* A resolution request never modifies the active view. GTA latches the
   pair at its normal resize callback, just before recalculating sizes. */
static int qs_stage_input(int index,int64_t now) {
    if ((unsigned)index>=QS_INPUT_COUNT) return -1;
    if (!qs_installed || qs_waiting) return -1;
    struct qs_report r;
    if (qs_read(g_base+QS_STATE,&r,sizeof r)) return -1;
    if (!r.enabled || r.error) {
        if (qs_sdk_failure(&r)) {
            qs_sdk_notice();
            return -2;
        }
        qs_input_choice=index;
        notify("QSSR unavailable this session. Input applies on restart.");
        return 0;
    }
    if (qs_input_sent || qs_change_until || r.active!=r.requested) {
        notify("QSSR input busy. Try again after resuming.");
        return -2;
    }
    uint64_t pending=qs_size(index);
    if (!qs_write_input(pending,qs_size(qs_input_choice))) return -1;
    qs_input_choice=index;
    /* No display reset on TAA. The next On picks up the latest choice. */
    qs_input_due=r.active && pending!=r.input_pair ? now+1300 : 0;
    qs_input_until=qs_input_due ? qs_input_due+12000 : 0;
    qs_prior_input=r.input_pair;
    qs_input_frames=r.frames;
    qs_next_check=0;
    return 0;
}
static void qs_size_tick(const struct qs_report *r,int64_t now) {
    if (!qs_input_due || now<qs_input_due || qs_change_until) return;
    uint64_t wanted=qs_size(qs_input_choice);
    int mode=qs_provider_mode();
    if (mode==0 || (mode==1 && r->input_pair==wanted && r->phase==QS_DRAWING &&
        r->view_h==r->input && r->view_w==r->input*16/9 && r->frames!=qs_input_frames)) {
        if (mode) lg("QSSR: input active at %ux%u",r->view_w,r->view_h);
        qs_input_sent=0;
        qs_input_due=0;
        return;
    }
    /* Pause-only passes don't produce a new scene to confirm. */
    if (qs_input_sent && !r->error && (r->phase==QS_AUX ||
        (r->phase==QS_BOUND && r->input_pair==wanted && !r->stage))) {
        qs_input_until=now+12000;
        return;
    }
    if (now<qs_input_until && !r->error) {
        if (mode!=1 || qs_input_sent || r->input_pair==wanted) return;
        qs_input_frames=r->frames;
        qs_input_sent=1;
        uint8_t request=1;
        if (qs_put(g_base+QS_REFRESH,&request,1)) return;
        /* The renderer can consume the flag before our readback. */
        struct qs_report after;
        if (g_own_gone || qs_read(g_base+QS_STATE,&after,sizeof after) ||
            after.input_pair==wanted || after.rebuilds!=r->rebuilds) return;
    }
    /* Never spam retries or resize over a busy reset. Keep Off available. */
    qs_input_sent=0;
    qs_input_due=0;
    if (g_own_gone || !qs_write_input(qs_prior_input,wanted)) {
        if (!g_own_gone) notify("QSSR input unconfirmed. Switch QSSR off.");
        return;
    }
    for (int i=0;i<QS_INPUT_COUNT;i++) if (qs_size(i)==qs_prior_input) {
        qs_input_choice=i;
        qs_restore_choice(i);
        break;
    }
    if (mode==1 && !r->error && r->input_pair!=qs_prior_input) {
        uint8_t reset=1;
        qs_put(g_base+QS_REFRESH,&reset,1);
    }
    notify("QSSR input unconfirmed. Previous setting restored. Switch QSSR off if needed.");
}
#endif

static int qs_mode(void) {
    if (!qs_installed || qs_waiting) return -1;
    if (qs_sdk_blocked) return 0; /* Report TAA without changing the saved preference. */
    if (qs_change_until) return qs_change_target;
    uint8_t enabled=0;
    if (qs_read(g_base+QS_STATE,&enabled,1) || !enabled) return -1;
    return qs_provider_mode();
}
static int qs_request(int target,int64_t now) {
    struct qs_report r;
    if (target!=0 && target!=1) return -1;
    if (!qs_installed || qs_waiting) {
        notify("QSSR: restart GTA VI to apply this setting.");
        return 0;
    }
    if (qs_read(g_base+QS_STATE,&r,sizeof r)) return -1;
    if (!r.enabled) {
        if (qs_sdk_failure(&r)) {
            if (!target) return 0;
            qs_sdk_notice();
            return -2; /* Reject On so the UI restores the previous row. */
        }
        notify("QSSR unavailable this session. Setting applies on restart.");
        return 0;
    }
    int mode=qs_provider_mode();
    if (mode<0 || qs_change_until || r.active!=mode || r.requested!=mode ||
        (target && r.error)) {
        notify("QSSR: renderer busy or unavailable. See payload.log.");
        return -2;
    }
    if (mode==target) return 0;
    uint64_t addr=g_base+QS_STATE+offsetof(struct qs_report,requested);
    uint8_t value=(uint8_t)target, request=1;
    if (!qs_put(addr,&value,1)) {
        if (!g_own_gone) qs_put(addr,&r.requested,1);
        return -1;
    }
    /* GTA can consume the flag before the write is read back. */
    if (!qs_put(g_base+QS_REFRESH,&request,1)) {
        struct qs_report after;
        if (g_own_gone || qs_read(g_base+QS_STATE,&after,sizeof after)) return -1;
        if (after.active!=value) {
            qs_put(addr,&r.requested,1);
            return -1;
        }
    }
#ifdef VI_QSSR_LIVE_INPUT
    if (!target) qs_input_due=qs_input_sent=0;
#endif
    qs_change_until=now+12000;
    qs_change_target=target;
    qs_next_check=0;
    QS_TRACE("QSSR: requested live %s, rebuild count %u",target?"QSSR":"TAA",r.rebuilds);
    return 0;
}
static void qs_follow_change(const struct qs_report *r,int64_t now) {
    if (!qs_change_until) return;
    int mode=qs_provider_mode();
    if (mode==qs_change_target && mode==r->active &&
        (mode ? r->phase==QS_DRAWING : r->phase==QS_STANDBY)) {
        QS_TRACE("QSSR: base renderer, switched to %s, rebuild count %u",mode?"QSSR":"TAA",r->rebuilds);
        /* The Performance row already handles On / Off Messages. */
        qs_change_until=0;
    } else if (now>=qs_change_until) {
        /* Cancel a pending change only if the old renderer is still stable.
           Don't queue another rebuild on a deferred frame. */
        if (mode>=0 && mode!=qs_change_target && r->active==mode && !g_own_gone)
            qs_put(g_base+QS_STATE+offsetof(struct qs_report,requested),&r->active,1);
        lg("QSSR: unconfirmed switch, provider %d, active %u, phase %u, rebuilds %u",
           mode,r->active,r->phase,r->rebuilds);
        notify("Renderer switch unconfirmed. See payload.log.");
        qs_change_until=0;
    }
}
#ifdef VI_QSSR_DEBUG
/* The high width bits end at 11. Bits 12 and 13 are padding
   before the height field. Both sizes are stored minus one. */
static unsigned qs_surface_width(const uint32_t *t) {
    return ((t[1]>>30)|((t[2]&4095)<<2))+1;
}
static unsigned qs_surface_height(const uint32_t *t) {
    return ((t[2]>>14)&16383)+1;
}
static void qs_frame_log(const struct qs_report *r) {
    lg("QSSR: map history copies %u, status %u",r->snapshots,r->snapshot_status);
    lg("QSSR: TAA recorded %u words, retained %u, reason %x, PSML compute packets %u",
       r->words,r->retained,r->reason,r->launches);
    const uint32_t *p=r->constants;
    lg("QSSR: scene %ux%u, exposure %x, jitter %x/%x, planes %x/%x, reset %x, flags %x, command delta %u",
       p[3],p[4],p[0],p[5],p[6],p[11],p[12],p[13],p[14],r->command_bytes);
    for (int i=0;i<4;++i) {
        const uint32_t *t=r->textures[i];
        unsigned w=qs_surface_width(t), h=qs_surface_height(t);
        lg("QSSR: surface %d %ux%u format %u words %x %x %x %x %x %x %x %x",
           i,w,h,(t[1]>>20)&511,t[0],t[1],t[2],t[3],t[4],t[5],t[6],t[7]);
    }
}
#endif
/* The menu is optional. Report the actual renderer separately from the
   preferences read at launch, even when QSSR=On fell back to TAA. */
static void qs_menu_unavailable(int64_t now) {
    lg("Display > Upscaling unavailable. Using " QS_SETTINGS_PATH " at launch.");
    qs_menu_notice_until=now+10000;
    qs_next_check=0;
}
static void qs_menu_notice(const struct qs_report *r,int64_t now) {
    if (!qs_menu_notice_until) return;
    const char *status;
    if (r && r->enabled && r->active && !r->error && r->phase==QS_DRAWING && r->frames)
        status="Active";
    else if (r && (r->error || r->phase==QS_UNAVAILABLE || r->phase==QS_SELECTED_EARLY ||
                   r->phase==QS_STANDBY || r->phase==QS_DISPATCH))
        status="Inactive";
    else if (now<qs_menu_notice_until) return; /* startup or temporary auxiliary pass */
    else status=r && r->phase==QS_SKIPPED ? "Inactive" : "Status unconfirmed";
    qs_menu_notice_until=0;
    notify("%s. No QSSR menu in Settings.\nsettings.txt | %s | %dp to %dp | Sharpness %d",
           status,settings.enabled ? "On" : "Off",settings.input,settings.output,settings.sharpness);
}
static void qs_tick(int64_t now) {
    if (!qs_installed || (!qs_waiting && now<qs_next_check)) return;
    struct qs_report r;
    if (qs_read(g_base+QS_STATE,&r,sizeof r)) {
        if (!g_own_gone) qs_menu_notice(NULL,now);
        return;
    }
    qs_menu_notice(&r,now);
    if (qs_waiting && r.phase==QS_LINKING && r.module>0 && !r.linked) {
        /* Publish the API only after all eight exports pass validation. */
        struct qs_api api={0};
        uint32_t result=2;
        if (qs_exports((uint32_t)r.module,&api) &&
            qs_put(g_base+QS_STATE+offsetof(struct qs_state,api),&api,sizeof api))
            result=1;
        if (!qs_put(g_base+QS_STATE+offsetof(struct qs_report,linked),&result,sizeof result))
            lg("QSSR: could not acknowledge PSML exports");
        QS_TRACE("QSSR: PSML 2b module %x, exports %s",r.module,result==1?"verified":"unavailable");
        qs_waiting=0;
        qs_next_check=0;
        return;
    }
    if (r.phase==QS_SELECTED_EARLY || r.phase==QS_UNAVAILABLE || r.phase==QS_DRAWING ||
        (r.phase>=QS_DIMENSIONS && r.phase<=QS_CONTEXT_CREATE && r.error)) qs_waiting=0;
    qs_sdk_blocked=qs_sdk_failure(&r);
    qs_follow_change(&r,now);
    int pending=qs_change_until!=0;
#ifdef VI_QSSR_LIVE_INPUT
    qs_size_tick(&r,now);
    pending=pending || qs_input_due;
#endif
    qs_next_check=now+(pending ? 250 : 1000);
    if (r.phase==QS_BOUND && r.active && qs_change_until)
        QS_TRACE("QSSR: first frame stage %u, view %ux%u",r.stage,r.view_w,r.view_h);
    if (r.phase==qs_last_phase) {
#ifdef VI_QSSR_DEBUG
        if (r.phase==QS_DRAWING && qs_announced==1 && r.frames>=120) {
            lg("QSSR: sustained dispatches %u, view %ux%u, output %ux%u",r.frames,r.view_w,r.view_h,r.width,r.height);
            lg("QSSR: TAA bypasses %u, native extra passes %u, rejected %u",r.bypasses,r.aux_frames,r.skipped);
            qs_frame_log(&r);
            qs_announced=2;
        }
#endif
        return;
    }
    qs_last_phase=r.phase;
#ifdef VI_QSSR_DEBUG
    if (r.phase==QS_BOUND || r.phase==QS_STANDBY || r.phase==QS_DRAWING || r.phase==QS_SKIPPED) {
        uint64_t handle=0;
        if (!qs_read(g_base+QS_EXPOSURE,&handle,sizeof handle))
            lg("QSSR: native exposure handle %s, frame stage %u",handle?"present":"absent",r.stage);
    }
    if (r.phase>=QS_DIMENSIONS)
        lg("QSSR: initial canvas %ux%u, settings %up to %up, view %ux%u",
           r.canvas_w,r.canvas_h,r.input,r.height,r.view_w,r.view_h);
    lg("QSSR: phase %u, %ux%u, context %llu bytes, rc %x, successful dispatches %u",
       r.phase,r.width,r.height,(unsigned long long)r.bytes,(unsigned)r.error,r.frames);
    lg("QSSR: TAA bypasses %u, native extra passes %u, rejected %u",r.bypasses,r.aux_frames,r.skipped);
    if ((r.phase==QS_DRAWING && r.frames) || r.phase==QS_SKIPPED) qs_frame_log(&r);
#else
    if (r.error) lg("QSSR: phase %u failed, rc %x",r.phase,(unsigned)r.error);
#endif
    if (!qs_announced && r.phase==QS_DRAWING && r.frames) {
        qs_announced=1;
        lg("QSSR: active at %ux%u to %ux%u",r.view_w,r.view_h,r.width,r.height);
    } else if (r.phase==QS_AUX) {
        QS_TRACE("QSSR: native pass required for the auxiliary target");
    } else if (r.phase==QS_SKIPPED) {
        QS_TRACE("QSSR: kept TAA, skipped %u incompatible frames",r.skipped);
        if (!qs_announced) notify("QSSR: frame rejected. Kept TAA.");
        qs_change_until=0;
    } else if (r.phase==QS_STANDBY) {
        QS_TRACE("QSSR: TAA active, context on standby");
    } else if (r.phase==QS_SELECTED_EARLY) {
        lg("QSSR: renderer already selected, leaving the current provider in place");
    } else if (r.phase==QS_DISPATCH) {
        notify("QSSR dispatch failed. Set QSSR=Off in settings.txt and restart GTA VI.");
    } else if (r.phase==QS_ALLOCATE && r.error) {
        notify("QSSR memory allocation failed. GTA VI kept TAA. See payload.log.");
    } else if (r.phase==QS_UNAVAILABLE) {
        lg("QSSR: PSML unavailable, module %x, link %u, rc %x",r.module,r.linked,(uint32_t)r.error);
        if (qs_sdk_blocked) {
            lg("QSSR: SDK error 0x80020063 from %s",qs_startup_error_name(r.startup_error_source));
            qs_sdk_notice();
        } else if (r.linked==2) notify("QSSR export check failed. GTA VI kept TAA.");
        else notify("QSSR unavailable. GTA VI kept TAA. See payload.log.");
    } else if (!r.enabled && r.error && r.phase>=QS_DIMENSIONS && r.phase<=QS_CONTEXT_CREATE) {
        notify("QSSR unavailable. GTA VI kept TAA. See payload.log.");
    }
}
