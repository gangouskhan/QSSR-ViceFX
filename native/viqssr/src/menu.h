/* Native Display page. Reuse the game's single Settings visitor and text lookup.
 * With a known Leonida release present, only the validated data extension runs. */
#pragma once
#include <stddef.h>
#include "menu_abi.h"
#define COUNT(a) (sizeof(a)/sizeof *(a))
#define QS_AREA 0xe826000u   /* free interval after the Settings pictures in 3.3 and 3.4 */
#define QS_AREA_END 0xe828000u
#define QS_COUNT 4
#include "resolutions.h"
/* One supported Leonida release: the rows it lists, its labels in order, and
 * the rows it may leave out (two on a base PS5, one outside the AU/NZ copy). */
#define LE_ROWS_MAX 96
#define LE_KEYS_MAX 256
struct le_menu {
    const char *release;
    const uint32_t *rows,*keys;
    uint16_t row_count,key_count;
    uint8_t hide[3];
};
#include "leonida_menu.h"
static const char *le_release; /* the one the menu was joined to */
struct entry { uint64_t key,object; };
struct phrase { uint64_t vt,text; };
struct row {
    uint64_t self,pad,value,vt,link,metadata,reserved[2];
    uint32_t id,type,mask,unused[3];
    uint64_t field,record;
};
struct display {
    uint32_t values[QS_COUNT];
    uint32_t titles[QS_COUNT][20];
    struct row rows[QS_COUNT];
    uint64_t text_vt[8];
    struct phrase texts[QS_LABELS], saved[QS_LABELS];
    char strings[QS_LABELS][64];
};
_Static_assert(sizeof(struct row)==104 && offsetof(struct row,field)==0x58, "Settings row");
_Static_assert(sizeof(struct display)<=0x1000, "QSSR menu exceeds its reservation");
_Static_assert(sizeof(struct entry)==sizeof(struct phrase), "label layout");

enum menu_kind { INCOMPATIBLE, ALONE, WITH_LE };
static enum menu_kind menu_kind(void) {
    if (qs_matches(g_base+LOOKUP_SITE,lookup_site_original,sizeof lookup_site_original) &&
        qs_matches(g_base+VISIT_SITE,visit_site_original,sizeof visit_site_original)) return ALONE;
    if (qs_matches(g_base+LOOKUP_SITE,lookup_site,sizeof lookup_site) &&
        qs_matches(g_base+VISIT_SITE,visit_site,sizeof visit_site) &&
        qs_matches(g_base+LOOKUP,lookup_body,sizeof lookup_body) &&
        qs_matches(g_base+VISIT,visit_body,sizeof visit_body) &&
        qs_matches(g_base+ACCESS,access_body,sizeof access_body)) return WITH_LE;
    return INCOMPATIBLE;
}

static const uint16_t output_lines[]={QS_OUTPUT_LINES};
static unsigned output_choice(int lines) {
    for (unsigned i=0;i<QS_OUTPUT_COUNT;i++)
        if (output_lines[i]==lines) return OUTPUT_FIRST+i;
    return OUTPUT_FIRST;
}
static void make_display(struct display *d,uint32_t list_id) {
    memset(d,0,sizeof *d);
    uint64_t area=g_base+QS_AREA;
    int current=input_index(settings.input);
    d->values[0]=settings.enabled;
    d->values[1]=INPUT_FIRST+current;
    d->values[2]=output_choice(settings.output);
    d->values[3]=settings.sharpness;
    for (size_t i=0;i<COUNT(text_class);i++) d->text_vt[i]=g_base+text_class[i];
    for (int i=0;i<QS_LABELS;i++) {
        snprintf(d->strings[i],sizeof d->strings[i],"%s",label_text[i]);
        d->texts[i]=(struct phrase){area+offsetof(struct display,text_vt),
            area+offsetof(struct display,strings)+sizeof d->strings[i]*i};
    }
    for (int i=0;i<QS_COUNT;i++) {
        uint32_t *t=d->titles[i];
        t[0]=t[1]=DISPLAY_PAGE;
        t[2]=label_keys[0]; t[3]=1;
        t[4]=label_keys[1+i*2]; t[5]=label_keys[2+i*2];
        t[9]=980-i;
        if (i==1 || i==2) {
            t[6]=2; /* GTA list selector */
            t[7]=list_id;
            t[10]=t[13]=i==1 ? INPUT_FIRST : OUTPUT_FIRST;
            t[11]=t[14]=(i==1 ? OUTPUT_FIRST : OUTPUT_END)-1;
            t[12]=1;
        } else if (i==3) {
            t[6]=1; /* Sharpness is the only slider */
            t[11]=100;
            t[12]=1;
        }
        uint64_t at=area+offsetof(struct display,rows)+i*sizeof(struct row);
        d->rows[i]=(struct row){.self=at+0x18,.value=area+i*4,.vt=g_base+ROW_VT,
            .link=at+0x28,.metadata=at+0x58,.id=row_keys[i],.type=0x10000u+(i?6u:0u),
            .mask=0xffff,.field=g_base+VT,.record=area+offsetof(struct display,titles)+80*i};
    }
}

static int le_length(const struct le_menu *le,const uint64_t *rows);
/* The label count, every label in order and every row name the release. */
static const struct le_menu *le_find(uint64_t count,const struct entry *labels,const uint64_t *rows) {
    for (size_t m=0;m<COUNT(le_menus);m++) {
        const struct le_menu *le=&le_menus[m];
        unsigned i=0;
        if (le->key_count!=count) continue;
        while (i<count && labels[i].key==le->keys[i]) i++;
        if (i==count && le_length(le,rows)>=0) return le;
    }
    return NULL;
}
/* The stock visitor walks a null-terminated list. These are the only filters
 * Leonida applies when constructing that list (base PS5 and region). */
static int le_length(const struct le_menu *le,const uint64_t *rows) {
    for (unsigned mask=0;mask<4;mask++) {
        unsigned n=0;
        for (unsigned i=0;i<le->row_count;i++) {
            if ((mask&1) && (i==le->hide[0] || i==le->hide[1])) continue;
            if ((mask&2) && i==le->hide[2]) continue;
            if (rows[n]!=g_base+le->rows[i]) break;
            n++;
        }
        if (n==le->row_count-((mask&1)?2u:0u)-(mask>>1) && rows[n]==0) return (int)n;
    }
    return -1;
}

/* All expected bytes are checked before the first write. Include the
 * attempted write in rollback even on a readback error. */
struct edit { uint32_t rva; size_t n; const void *next; size_t at; };
static struct edit edits[16];
static uint8_t previous[8192];
static unsigned edit_count;
static size_t used;

static int plan(uint32_t rva,const void *expected,const void *next,size_t n) {
    if (edit_count==COUNT(edits) || n>sizeof previous-used) return 0;
    uint8_t *p=previous+used;
    if (qs_read(g_base+rva,p,n)) return 0;
    if (expected) {
        if (memcmp(p,expected,n)) return 0;
    } else for (size_t i=0;i<n;i++) if (p[i]) return 0;
    edits[edit_count++]=(struct edit){rva,n,next,used};
    used+=n;
    return 1;
}

static int publish_menu(enum menu_kind kind,const struct option_binding *options) {
    struct display d;
    struct entry added[QS_LABELS];
    struct entry first[QS_LABELS], moved[QS_LABELS];
    uint64_t rows[LE_ROWS_MAX+QS_COUNT+1]={0};
    _Static_assert(ROWS+sizeof rows<=VT,"Leonida's row list");
    uint64_t add[QS_COUNT+1]={0};
    uint64_t cls[COUNT(row_class)], le_cls[COUNT(le_row_class)], ids[COUNT(fields)], host[COUNT(visitor)];
    uint64_t n=0;
    unsigned r=0;
    edit_count=used=0;
    if (kind==INCOMPATIBLE || menu_kind()!=kind) return 0;
    make_display(&d,options->id);
    for (size_t i=0;i<COUNT(row_class);i++) cls[i]=g_base+row_class[i];
    for (size_t i=0;i<COUNT(le_row_class);i++) le_cls[i]=g_base+le_row_class[i];
    for (size_t i=0;i<COUNT(visitor);i++) host[i]=g_base+visitor[i];
    for (size_t i=0;i<COUNT(fields);i++)
        ids[i]=(!(i&1) && fields[i]) ? g_base+fields[i] : fields[i];
    if (kind==WITH_LE) {
        static struct entry le[LE_KEYS_MAX];
        if (!qs_matches(g_base+VT,le_cls,sizeof le_cls) || !qs_matches(g_base+FIELDS,ids,sizeof ids) ||
            !qs_matches(g_base+VISITOR,host,sizeof host) ||
            qs_read(g_base+ROWS,rows,sizeof rows) || qs_read(g_base+LABELS,&n,8) ||
            n<QS_LABELS || n>COUNT(le) || qs_read(g_base+LABELS+8,le,n*sizeof *le)) return 0;
        const struct le_menu *menu=le_find(n,le,rows);
        if (!menu) return 0;
        le_release=menu->release;
        r=(unsigned)le_length(menu,rows);
        /* The array ends exactly where its text objects begin. Preserve
         * those first objects in our own area and keep their keys intact.
         * Every other original entry, string, and row stays in place. */
        uint64_t objects=g_base+LABELS+8+n*16;
        uint64_t vt=objects+n*16;
        if (!qs_matches(vt,d.text_vt,sizeof d.text_vt) ||
            qs_read(objects,d.saved,sizeof d.saved)) return 0;
        for (size_t i=0;i<n;i++) {
            if (le[i].object!=objects+i*16) return 0;
            for (int j=0;j<QS_LABELS;j++) if (le[i].key==label_keys[j]) return 0;
        }
        for (int i=0;i<QS_LABELS;i++) {
            if (d.saved[i].vt!=vt || d.saved[i].text<vt+64 || d.saved[i].text>=g_base+0xe80d000u) return 0;
            first[i]=le[i];
            moved[i]=(struct entry){le[i].key,g_base+QS_AREA+offsetof(struct display,saved)+16*i};
        }
    } else if (!plan(VT,NULL,cls,sizeof cls) || !plan(FIELDS,NULL,ids,sizeof ids) ||
               !plan(VISITOR,NULL,host,sizeof host) || !plan(LOOKUP,NULL,lookup_body,sizeof lookup_body) ||
               !plan(ACCESS,NULL,access_body,sizeof access_body) || !plan(VISIT,NULL,visit_body,sizeof visit_body))
        return 0;
    uint64_t total=n+QS_LABELS;
    for (int i=0;i<QS_LABELS;i++)
        added[i]=(struct entry){label_keys[i],g_base+QS_AREA+offsetof(struct display,texts)+16*i};
    for (int i=0;i<QS_COUNT;i++) add[i]=g_base+QS_AREA+offsetof(struct display,rows)+i*sizeof(struct row);
    if (!plan(OPTION_AREA,NULL,&options->copy,sizeof options->copy) ||
        !plan(QS_AREA,NULL,&d,sizeof d) ||
        (n && !plan(LABELS+8,first,moved,sizeof first)) ||
        !plan(LABELS+8+n*16,n ? d.saved : NULL,added,sizeof added) ||
        !plan(LABELS,&n,&total,8) || !plan(ROWS+8*r,NULL,add,sizeof add)) return 0;
    if (kind==ALONE &&
        (!plan(LOOKUP_SITE,lookup_site_original,lookup_site,sizeof lookup_site) ||
         !plan(VISIT_SITE,visit_site_original,visit_site,sizeof visit_site))) return 0;
    uint64_t slot,object;
    struct option_copy checked;
    if (!find_option_id(options->id,&slot,&object) || slot!=options->slot ||
        object!=options->original || !copy_options(object,&checked) ||
        memcmp(&checked,&options->copy,sizeof checked))
        return 0;
    unsigned attempted=0;
    while (attempted<edit_count) {
        struct edit *e=&edits[attempted++];
        if (!qs_put(g_base+e->rva,e->next,e->n)) goto rollback;
    }
    /* Publish the one external pointer while the game is still stopped. */
    uint64_t ours=published_list();
    if (!qs_matches(slot,&object,8)) goto rollback;
    if (!qs_put(slot,&ours,8)) {
        if (!g_own_gone && !qs_put(slot,&object,8)) {
            /* Keep storage alive if the game can still reference it. */
            lg("Resolution list rollback failed");
            return 0;
        }
        goto rollback;
    }
    bound_options=*options;
    return 1;
rollback:
    while (attempted && !g_own_gone) {
        struct edit *e=&edits[--attempted];
        if (!qs_put(g_base+e->rva,previous+e->at,e->n)) lg("Display rollback failed at %x",e->rva);
    }
    return 0;
}
