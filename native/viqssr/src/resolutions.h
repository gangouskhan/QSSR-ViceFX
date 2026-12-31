/* GTA VI 01.003.001 native Settings lists. The combined Leonida build put
 * its labels after Weather. Standalone VI.QSSR cannot own that list since
 * Leonida periodically refreshes it. Keep its ID completely off limits.
 *
 * Use a private copy of a small, dense Settings list. All its original
 * values must round-trip. The only published change to the sorted registry
 * is a single list pointer. No change to its count, order or backing store.
 * List layout and hash from Leonida 3.3 weather_names.h. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "qssr_sizes.h"

#ifndef QS_LISTS_ROOT
#define QS_LISTS_ROOT  0xe685038u
#endif
#ifndef QS_LISTS_CLASS
#define QS_LISTS_CLASS 0xa3171e0u
#endif
#define QS_WEATHER_ID  0x6d126853u
#define INPUT_FIRST 14u
#define OUTPUT_FIRST (INPUT_FIRST + QS_INPUT_COUNT)
#define OUTPUT_END (OUTPUT_FIRST + QS_OUTPUT_COUNT)
#define OPTION_AREA (QS_AREA + 0x1000u)

struct option_entry { uint32_t id,reserved; uint64_t object; };
struct option_header {
    uint64_t vt;
    uint32_t refs;
    uint8_t has_default,pad[3];
    uint32_t default_key,b,groups,c;
    uint64_t at;
};
struct option_pair { uint32_t index,label; };
struct option_group { int8_t tag[16]; struct option_pair items[16]; };
struct option_copy {
    uint64_t vt[9],pad;
    struct option_header header;
    uint64_t reserved;
    struct option_group group[2];
};
struct option_binding {
    uint64_t slot,original;
    uint32_t id;
    struct option_copy copy;
};
_Static_assert(sizeof(struct option_header)==40 && sizeof(struct option_group)==144 &&
               sizeof(struct option_copy)==416 && sizeof(struct option_entry)==16,"native option map");
_Static_assert(OPTION_AREA+sizeof(struct option_copy)<=QS_AREA_END,"menu reservation");
_Static_assert(OUTPUT_END<=28 && QS_SIZE_LABEL+QS_INPUT_COUNT+QS_OUTPUT_COUNT==QS_LABELS,
               "native resolution slots");

static uint64_t published_list(void) {
    return g_base+OPTION_AREA+offsetof(struct option_copy,header);
}
static uint32_t option_hash(uint32_t n) {
    n=(n^(n>>16))*0x85ebca6bu;
    n=(n^(n>>13))*0xc2b2ae35u;
    return n^(n>>16);
}
static int add_option(struct option_copy *out,uint32_t value,uint32_t label) {
    uint32_t h=option_hash(value);
    struct option_group *g=&out->group[(h>>7)&1];
    /* Keep a terminating empty slot in each group. */
    for (int i=0;i<15;i++) if (g->tag[i]==-128) {
        g->items[i]=(struct option_pair){value,label};
        g->tag[i]=(int8_t)(h&127);
        return 1;
    }
    return 0;
}

static int copy_options(uint64_t address,struct option_copy *out) {
    struct option_header src;
    if (!address || (address&7) || qs_read(address,&src,sizeof src) ||
        src.vt!=g_base+QS_LISTS_CLASS || src.has_default || !src.at ||
        (src.at&7) || (src.groups!=1 && src.groups!=2)) return 0;
    struct option_group old[2];
    if (qs_read(src.at,old,src.groups*sizeof *old)) return 0;
    uint32_t labels[INPUT_FIRST]={0},n=0;
    for (uint32_t g=0;g<src.groups;g++) for (int i=0;i<16;i++) {
        if (old[g].tag[i]==-128) continue;
        struct option_pair p=old[g].items[i];
        uint32_t h=option_hash(p.index);
        if (p.index>=INPUT_FIRST || !p.label || labels[p.index] ||
            old[g].tag[i]!=(int8_t)(h&127) || ((h>>7)&(src.groups-1))!=g) return 0;
        labels[p.index]=p.label;
        n++;
    }
    if (!n) return 0;
    memset(out,0,sizeof *out);
    if (qs_read(g_base+QS_LISTS_CLASS,out->vt,sizeof out->vt)) return 0;
    for (unsigned i=0;i<9;i++) if (out->vt[i]<=g_base) return 0;
    /* The game's teardown must never free static menu storage. */
    out->vt[0]=out->vt[1]=out->vt[2];
    out->header.vt=g_base+OPTION_AREA;
    out->header.groups=2;
    out->header.at=g_base+OPTION_AREA+offsetof(struct option_copy,group);
    for (int g=0;g<2;g++) memset(out->group[g].tag,-128,16);
    for (unsigned i=0;i<n;i++) if (!labels[i] || !add_option(out,i,labels[i])) return 0;
    for (unsigned i=INPUT_FIRST;i<OUTPUT_END;i++)
        if (!add_option(out,i,label_keys[QS_SIZE_LABEL+i-INPUT_FIRST])) return 0;
    return 1;
}

/* First install chooses one compatible list. A reload may only use the same
 * ID and the same set of original labels. Always re-read the slot just before
 * publishing it. */
static int list_table(uint64_t *addr,uint16_t *count) {
    uint64_t root;
    return !qs_read(g_base+QS_LISTS_ROOT,&root,8) && root && !(root&7) &&
           !qs_read(root+8,addr,8) && *addr && !(*addr&7) &&
           !qs_read(root+16,count,2) && *count;
}
static int find_options(struct option_binding *result) {
    uint64_t table;
    uint16_t count;
    if (!list_table(&table,&count)) return 0;
    for (uint32_t i=0;i<count && i<256;i++) {
        struct option_entry e;
        uint64_t at=table+i*sizeof e;
        if (qs_read(at,&e,sizeof e)) return 0;
        if (!e.id || e.id==QS_WEATHER_ID || !copy_options(e.object,&result->copy)) continue;
        result->slot=at+offsetof(struct option_entry,object);
        result->original=e.object;
        result->id=e.id;
        return 1;
    }
    return 0;
}

static int find_option_id(uint32_t id,uint64_t *slot,uint64_t *object) {
    uint64_t table;
    uint16_t count;
    if (!list_table(&table,&count)) return 0;
    for (uint32_t lo=0,hi=count;lo<hi;) {
        struct option_entry e;
        uint32_t mid=lo+(hi-lo)/2;
        uint64_t at=table+mid*sizeof e;
        if (qs_read(at,&e,sizeof e)) return 0;
        if (e.id==id) {
            *slot=at+offsetof(struct option_entry,object);
            *object=e.object;
            return 1;
        }
        if (e.id<id) lo=mid+1;
        else hi=mid;
    }
    return 0;
}
static struct option_binding bound_options;
static void refresh_options(void) {
    uint64_t at,object,again,now;
    uint32_t id=bound_options.id;
    if (!id || !find_option_id(id,&at,&object) || object==published_list()) return;
    struct option_copy fresh;
    uint64_t ours=published_list();
    if (!copy_options(object,&fresh) || memcmp(&fresh,&bound_options.copy,sizeof fresh) ||
        !qs_matches(g_base+OPTION_AREA,&fresh,sizeof fresh) ||
        !find_option_id(id,&again,&now) || again!=at || object!=now) return;
    if (!qs_put(at,&ours,8)) lg("Resolution list unavailable after Settings reload");
}
