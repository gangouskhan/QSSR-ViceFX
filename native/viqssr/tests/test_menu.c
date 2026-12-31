/* In-memory test of the same Display installer used by the PS5 build.
 * Optional LE_FIXTURE uses the unmodified data_tab.h of a supported Leonida release. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define DIR_ "src/obj"
#define QS_SETTINGS_PATH DIR_ "/settings.txt"
#include "settings.h"
#include "data_qssr.h"
#ifdef LE_FIXTURE
#include "data_tab.h"
#endif
static uint64_t g_base;
static int g_own_gone, writes, fail;
static const uint16_t qs_lines[]={QS_INPUT_LINES};
static uint8_t memory[0xe840000];
static int qs_read(uint64_t a,void *p,size_t n) {
    assert(a>=g_base && a-g_base+n<=sizeof memory);
    memcpy(p,memory+(a-g_base),n);
    return 0;
}
static int qs_matches(uint64_t a,const void *p,size_t n) {
    assert(a>=g_base && a-g_base+n<=sizeof memory);
    return !memcmp(memory+(a-g_base),p,n);
}
static int qs_put(uint64_t a,const void *p,size_t n) {
    assert(a>=g_base && a-g_base+n<=sizeof memory);
    memcpy(memory+(a-g_base),p,n);
    return ++writes!=fail;
}
#define lg(...) ((void)0)
#define notify(...) ((void)0)
#include "menu.h"
static int mode,busy,sharp;
static int qs_request(int v,int64_t t) { (void)t; if (busy) return -1; mode=v; return 0; }
static int qs_mode(void) { return mode; }
static int qs_set_sharpness(int v) { sharp=v; return 0; }
#include "controls.h"

/* Simulated launch, with the real menu readiness and ownership logic. */
#define OWN_MARK 0xe83f200u
#define OWN_MAGIC 0x4b4f4b434f4c424full
static int peer_present, loads, stops, g_pid;
static int game_stop(void) { assert(!stops); ++stops; return 0; }
static void game_cont(void) { assert(stops==1); --stops; }
static int le_running(void) { return peer_present; }
static int own_ensure(int pid,uint64_t base) {
    assert(pid==g_pid && base==g_base && !peer_present);
    ++loads;
    return 1;
}
#define OWN_LATER (-1)
#define OWN_TRIES 6
#include "menu_start.h"
static int tries;
static int try_open(int peer) { return open_display(peer,&tries); }
static int try_publish(enum menu_kind kind) {
    struct option_binding options;
    return find_options(&options) && publish_menu(kind,&options);
}

static void qput(unsigned at,uint64_t v) { memcpy(memory+at,&v,8); }
static uint64_t q(unsigned at) { uint64_t v; memcpy(&v,memory+at,8); return v; }
#define MOCK_ROOT 0x10000u
#define MOCK_TABLE 0x11000u
#define MOCK_LIST 0x12000u
#define MOCK_GROUP 0x12100u
#define MOCK_ID 0x70000001u
#define MOCK_SLOT (MOCK_TABLE+24)
static void list_fixture(void) {
    memset(memory+MOCK_ROOT,0,0x4000);
    qput(QS_LISTS_ROOT,g_base+MOCK_ROOT);
    qput(MOCK_ROOT+8,g_base+MOCK_TABLE);
    qput(MOCK_ROOT+16,3);
    for (unsigned i=0;i<9;i++) qput(QS_LISTS_CLASS+8*i,g_base+0x123456+32*i);
    struct option_entry table[]={
        {QS_WEATHER_ID,0,g_base+0xe818e50},
        {MOCK_ID,0,g_base+MOCK_LIST},
        {0x80000000u,0,0}
    };
    memcpy(memory+MOCK_TABLE,table,sizeof table);
    struct option_header h={.vt=g_base+QS_LISTS_CLASS,.groups=2,.at=g_base+MOCK_GROUP};
    memcpy(memory+MOCK_LIST,&h,sizeof h);
    struct option_copy temp={0};
    for (int i=0;i<2;i++) memset(temp.group[i].tag,-128,16);
    for (unsigned i=0;i<14;i++) assert(add_option(&temp,i,0xabc000u+i));
    memcpy(memory+MOCK_GROUP,temp.group,sizeof temp.group);
}
static void reset(void) {
    memset(memory+0xe800000,0,0x40000);
    list_fixture();
    memcpy(memory+LOOKUP_SITE,lookup_site_original,sizeof lookup_site);
    memcpy(memory+VISIT_SITE,visit_site_original,sizeof visit_site);
    settings=(struct preferences){1,1112,1440,0};
    writes=fail=busy=sharp=tries=0; mode=1;
}

static void small_list(void) {
    struct option_group group={0};
    memset(group.tag,-128,sizeof group.tag);
    for (unsigned i=0;i<5;i++) {
        group.tag[i]=(int8_t)(option_hash(i)&127);
        group.items[i]=(struct option_pair){i,0xabc000u+i};
    }
    qput(MOCK_LIST+offsetof(struct option_header,groups),1);
    memcpy(memory+MOCK_GROUP,&group,sizeof group);
    struct option_binding options;
    assert(find_options(&options) && options.id==MOCK_ID);
    unsigned found=0;
    for (int g=0;g<2;g++) for (int i=0;i<16;i++) {
        const struct option_group *block=&options.copy.group[g];
        if (block->tag[i]<0) continue;
        struct option_pair p=block->items[i];
        if (p.index<INPUT_FIRST) {
            assert(p.index<5 && p.label==0xabc000u+p.index);
            found++;
        }
    }
    assert(found==5 && !writes);
    memory[MOCK_LIST+offsetof(struct option_header,has_default)]=1;
    assert(!find_options(&options) && !writes);
}

#ifdef LE_FIXTURE
static void leonida(unsigned filters) {
    for (size_t i=0;i<COUNT(g_names);i++) {
        const struct pline *l=&g_names[i];
        for (size_t j=0;j<l->n;j++) {
            unsigned byte;
            assert(sscanf(l->new_+j*2,"%2x",&byte)==1);
            memory[l->rva+j]=(uint8_t)byte;
        }
    }
    for (size_t i=0;i<COUNT(g_names_ptrs);i++) {
        unsigned a=g_names_ptrs[i];
        qput(a,q(a)-0x400000+g_base);
    }
    unsigned to=0,listed=0;
    while (q(ROWS+listed*8)) listed++;
    for (unsigned i=0;i<listed;i++) {
        uint64_t obj=q(ROWS+i*8);
        uint32_t title=(uint32_t)(q((uint32_t)(obj-g_base)+0x60)-g_base)+16;
        if ((filters&1) && (title==OWNTOG_TITLE_26 || title==OWNTOG_TITLE_27)) continue;
        if ((filters&2) && title==OWNTOG_TITLE_52) continue;
        qput(ROWS+8*to++,obj);
    }
    while (to<=listed) qput(ROWS+8*to++,0);
    memset(memory+0xe818e00,0xab,0x1a0); /* live weather list */
    memset(memory+0xe80f200,0xcd,512);    /* user's live controls */
}
#endif
struct snapshot {
    uint8_t block[0x40000],lookup[8],visit[5],heap[0x4000];
};
static struct snapshot before;
static void take(void) {
    memcpy(before.heap,memory+MOCK_ROOT,sizeof before.heap);
    memcpy(before.block,memory+0xe800000,sizeof before.block);
    memcpy(before.lookup,memory+LOOKUP_SITE,8);
    memcpy(before.visit,memory+VISIT_SITE,5);
}
static void unchanged(void) {
    assert(!memcmp(before.heap,memory+MOCK_ROOT,sizeof before.heap));
    assert(!memcmp(before.block,memory+0xe800000,sizeof before.block));
    assert(!memcmp(before.lookup,memory+LOOKUP_SITE,8));
    assert(!memcmp(before.visit,memory+VISIT_SITE,5));
}
static void dump(const char *path) {
    FILE *f=fopen(path,"wb");
    assert(f && fwrite(memory+0xe800000,1,0x40000,f)==0x40000);
    /* Leonida's older rows are in the page tail that QS_STATE is in too. */
    assert(fwrite(memory+(QS_STATE&~0x3fffu),1,0x4000,f)==0x4000);
    assert(fclose(f)==0);
}
static void check(enum menu_kind kind,const char *path) {
    unsigned n=(unsigned)q(LABELS);
    const struct le_menu *le=kind==ALONE ? NULL : le_find(n,(const struct entry *)(memory+LABELS+8),(const uint64_t *)(memory+ROWS));
    assert(kind==ALONE || le);
    int r=le ? le_length(le,(const uint64_t *)(memory+ROWS)) : 0;
    assert(r>=0);
    take();
    assert(menu_kind()==kind);
    assert(try_publish(kind));
    int trials=writes;
    assert(q(MOCK_SLOT)==published_list() && bound_options.id==MOCK_ID);
    assert(q(MOCK_TABLE+8)==g_base+0xe818e50);
    assert(!memcmp(memory+MOCK_LIST,before.heap+(MOCK_LIST-MOCK_ROOT),0x1000));
    /* Simulate a menu reload. Reattach only for an identical list. */
    qput(MOCK_SLOT,g_base+MOCK_LIST);
    memory[MOCK_GROUP+20]^=1;
    refresh_options();
    assert(q(MOCK_SLOT)==g_base+MOCK_LIST && writes==trials);
    memory[MOCK_GROUP+20]^=1;
    refresh_options();
    refresh_options();
    assert(q(MOCK_SLOT)==published_list() && writes==trials+1);
    assert(q(LABELS)==n+QS_LABELS && !q(ROWS+(r+4)*8));
    assert(!memcmp(memory+ROWS,before.block+(ROWS-0xe800000),8*r));
    if (kind==WITH_LE) {
        assert(!strcmp(le_release,le->release));
        for (unsigned i=0;i<n;i++) {
            unsigned key=LABELS+8+i*16;
            assert(q(key)==le->keys[i]);
            size_t object=q(key+8)-g_base;
            assert(!memcmp(memory+object,before.block+(LABELS-0xe800000)+8+16*(n+i),16));
        }
        assert(!memcmp(memory+0xe80f200,before.block+0xf200,512));
        assert(!memcmp(memory+0xe818800,before.block+0x18800,0x800));
        assert(!memcmp(before.lookup,memory+LOOKUP_SITE,8) && !memcmp(before.visit,memory+VISIT_SITE,5));
    }
    for (int i=0;i<4;i++) {
        struct row row;
        qs_read(q(ROWS+(r+i)*8),&row,sizeof row);
        uint32_t record[20];
        qs_read(row.record,record,sizeof record);
        assert(record[0]==DISPLAY_PAGE && record[1]==DISPLAY_PAGE);
        assert(record[2]==label_keys[0] && record[4]==label_keys[1+2*i]);
        assert(row.value==g_base+QS_AREA+4*i);
    }
    if (path) dump(path);
    menu_begin();
    struct display *d=(struct display *)(memory+QS_AREA);
    assert(d->values[1]==INPUT_FIRST+1 && d->values[2]==OUTPUT_FIRST);
    for (unsigned i=0;i<QS_INPUT_COUNT;i++) for (unsigned j=0;j<QS_OUTPUT_COUNT;j++) {
        d->values[1]=INPUT_FIRST+i; d->values[2]=OUTPUT_FIRST+j;
        controls_tick(8);
        assert(settings.input==qs_lines[i] && settings.output==output_lines[j]);
        struct display reopened;
        make_display(&reopened,MOCK_ID);
        assert(!memcmp(d->values,reopened.values,sizeof d->values));
    }
    d->values[0]=0; d->values[1]=INPUT_FIRST+3; d->values[2]=OUTPUT_FIRST+1; d->values[3]=53;
    controls_tick(10);
    assert(!mode && settings.input==960 && settings.output==2160 && sharp==53);
    assert(!strcmp((char *)memory+(d->texts[3].text-g_base),"QSSR Input"));
    busy=1; d->values[0]=1; d->values[1]=OUTPUT_FIRST; d->values[2]=1800; d->values[3]=223;
    controls_tick(12);
    assert(!d->values[0] && d->values[1]==INPUT_FIRST+3 && d->values[2]==OUTPUT_FIRST+1 && d->values[3]==53);
    flush_settings();
    FILE *f=fopen(QS_SETTINGS_PATH,"r");
    assert(f);
    struct preferences p=read_settings(f);
    fclose(f);
    assert(!p.enabled && p.input==960 && p.output==2160 && p.sharpness==53);
    writes=0;
    assert(!try_publish(kind) && !writes);
    memcpy(memory+MOCK_ROOT,before.heap,sizeof before.heap);
    memcpy(memory+0xe800000,before.block,sizeof before.block);
    memcpy(memory+LOOKUP_SITE,before.lookup,8);
    memcpy(memory+VISIT_SITE,before.visit,5);
    for (int i=1;i<=trials;i++) {
        writes=0; fail=i;
        assert(!try_publish(kind));
        unchanged();
    }
    writes=fail=0;
    memory[QS_AREA+120]=3;
    assert(!try_publish(kind) && !writes);
    memory[QS_AREA+120]=0;
    if (kind==WITH_LE) {
        memory[ROWS]^=8;
        assert(!try_publish(kind) && !writes);
        memory[ROWS]^=8;
        memory[LABELS+8]^=1;
        assert(!try_publish(kind) && !writes);
        memory[LABELS+8]^=1;
        /* The last label too: a release is known by all of them. */
        memory[LABELS+8+16*(n-1)]^=1;
        assert(!try_publish(kind) && !writes);
        memory[LABELS+8+16*(n-1)]^=1;
        const uint64_t counts[]={0,1,n-1,n+1,LE_KEYS_MAX+1,0xffffffffffull};
        for (size_t i=0;i<COUNT(counts);i++) {
            qput(LABELS,counts[i]);
            assert(!try_publish(kind) && !writes);
        }
        qput(LABELS,n);
        memory[VT+16]^=1;
        assert(!try_publish(kind) && !writes);
        memory[VT+16]^=1;
        /* A row of ours after the list's end, as in an unknown build. */
        qput(ROWS+8*(r+1),1);
        assert(!try_publish(kind) && !writes);
        qput(ROWS+8*(r+1),0);
    }
    memory[LOOKUP_SITE]^=2;
    assert(!try_publish(kind) && !writes);
    memory[LOOKUP_SITE]^=2;
    unchanged();
}
static int conflict(const char *line) {
    FILE *f=tmpfile();
    assert(f); fputs(line,f); rewind(f);
    int r=le_conflict(f);
    fclose(f);
    return r;
}
int main(void) {
    assert(conflict("1080p=1\n") && conflict("720p = On\n") && conflict("PSSR auto exposure=1\n"));
    assert(!conflict("1080p=0\nQSSR input 1080p=1\n120 Hz=1\n720p=0\n"));
    for (size_t i=0;i<COUNT(le_menus);i++)
        assert(le_menus[i].row_count<=LE_ROWS_MAX && le_menus[i].key_count<=LE_KEYS_MAX && le_menus[i].key_count>=QS_LABELS);
    g_base=0x400000;
    reset();
    small_list();
    reset();
    assert(try_open(-1)<0 && !writes && !loads);
    peer_present=1;
    qput(OWN_MARK,OWN_MAGIC);
    assert(!try_open(1) && !tries); /* Leonida is still setting up. */
    memory[LOOKUP_SITE]^=1;
    take();
    for (int i=1;i<OWN_TRIES;i++) assert(!try_open(1));
    assert(try_open(1)<0 && !loads && !writes && !stops);
    unchanged();
    peer_present=0;
    reset();
    qput(QS_LISTS_ROOT,0);
    assert(!try_open(0) && !writes && !loads);
    list_fixture();
    qput(MOCK_TABLE+8,g_base+MOCK_LIST);
    qput(MOCK_SLOT,0);
    assert(!try_open(0) && !writes && !loads && !tries && !stops);
    list_fixture();
    struct option_binding snapshot;
    assert(find_options(&snapshot));
    memory[MOCK_GROUP+20]^=1;
    assert(!publish_menu(ALONE,&snapshot) && !writes);
    list_fixture();
    memory[MOCK_GROUP]^=1;
    assert(!try_publish(ALONE) && !writes);
    list_fixture();
    assert(try_open(0)==1 && loads==1 && !stops);
    loads=0;
#ifdef LE_FIXTURE
    peer_present=1;
    reset();
    qput(OWN_MARK,OWN_MAGIC);
    leonida(3);
    qput(LABELS,q(LABELS)+1); /* Compatible hooks, unknown label table. */
    take();
    assert(try_open(1)<0 && !loads && !writes && !stops);
    unchanged();
    for (int first=0;first<2;first++) {
        reset();
        /* Both payloads start before GTA. The launch-time snapshot, not
         * their start order, determines who prepares the menu storage. */
        peer_present=first;
        int startup=le_running();
        peer_present=1;
        int peer=le_running();
        assert(peer && startup==first);
        assert(!try_open(peer) && !loads && !writes);
        qput(OWN_MARK,OWN_MAGIC);
        assert(!try_open(peer) && !loads && !writes);
        leonida(3);
        assert(try_open(peer)==1 && !loads && !stops);
        assert(le_release && !strcmp(le_release,LE_FIXTURE));
        int done=writes;
        assert(try_open(peer)!=1 && writes==done); /* never joined twice */
    }
    reset();
    assert(try_open(0)<0 && !loads && !writes);
#endif
    static const uint64_t bases[]={0x400000,0x21248000,0x4400120000};
    for (size_t b=0;b<COUNT(bases);b++) {
        g_base=bases[b];
        reset();
        check(ALONE,b==0 ? DIR_ "/solo.bin" : NULL);
#ifdef LE_FIXTURE
        for (unsigned filter=0;filter<4;filter++) {
            reset();
            leonida(filter);
            check(WITH_LE,b==0 && !filter ? DIR_ "/both.bin" : NULL);
        }
#endif
    }
    puts("Menu, preserved labels, controls, config, duplicate and bad layout guards, and rollback passed");
}
