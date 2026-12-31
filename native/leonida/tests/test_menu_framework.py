#!/usr/bin/env python3
"""Exercise the copied Leonida path with the complete generated ViceFX table."""
from pathlib import Path
import ast
import hashlib
import json
import re
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
provenance=json.loads((root/'framework-provenance.json').read_text())
assert hashlib.sha256((root/'tab_base.h').read_bytes()).hexdigest()==provenance['tab_base_sha256']
framework=(root/'menu_framework.inc').read_text()
for signature,expected in provenance['functions'].items():
    start=framework.index(signature);end=framework.index('\n}\n',start)+3
    assert hashlib.sha256(framework[start:end].encode()).hexdigest()==expected,signature
for version,expected in [('01.002.001','0xD797178'),('01.003.001','0xD6B2BC8')]:
    shared=(root/'game'/version/'shared.h').read_text()
    assert re.search(r'#define VFX_READY_COUNT\s+'+expected+r'u',shared)

tree=ast.parse((root/'tests/test_menu_startup.py').read_text())
prelude=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign)
             and any(isinstance(t,ast.Name) and t.id=='prelude' for t in n.targets))
a=prelude.index('static const struct pline vfx_tab_lines[]');b=prelude.index('static uint64_t g_cr3;',a)
prelude=prelude[:a]+'#include "vfx_tab.h"\n'+prelude[b:]
prelude=prelude.replace('static struct vfx_ui_shared channel;','')
a=prelude.index('static int phys_rw(')
prelude=prelude[:a]+r'''
static uint8_t memory[0xe840000];
#define channel (*(struct vfx_ui_shared *)(void *)(memory+VFX_UI_RVA))
static uint32_t fail_rva;
static int failure_kind,wrote_target,faulted;
static int phys_rw(uint64_t at,void *buf,size_t n,int write) {
    uint64_t rva=at-base_address;assert(rva+n<=sizeof memory);
    if(rva==VFX_READY_COUNT) {assert(!write&&n==2);uint16_t count=never_settles?0:7;memcpy(buf,&count,n);return 0;}
    if(write) {
        for(unsigned i=0;i<sizeof vfx_tab_lines/sizeof *vfx_tab_lines;i++) {
            const struct pline *l=&vfx_tab_lines[i];
            if(rva==l->rva&&n==l->n) {
                menu_writes++;
                if(rva<0x9000000u&&!faulted)assert(channel.magic==VFX_UI_MAGIC&&!channel.host_ready);
            }
        }
        memcpy(memory+rva,buf,n);
        if(rva==fail_rva) {
            wrote_target=1;
            if(failure_kind==1&&!faulted) {faulted=1;return -1;}
        }
    } else {
        if(rva==fail_rva&&wrote_target&&failure_kind==2&&!faulted) {faulted=1;return -1;}
        if(rva==VFX_UI_RVA&&n==sizeof channel&&channel.host_ready)channel.backend_ready=connected;
        memcpy(buf,memory+rva,n);
    }
    return 0;
}
'''
core=re.sub(r'^#include (?!"menu_framework.inc").*$', '', (root/'core.c').read_text(),flags=re.M)
test=r'''
enum {N=sizeof vfx_tab_lines/sizeof *vfx_tab_lines};
static void reset(void) {
    ticks=0;connected=backend_status=never_settles=0;
    own_calls=menu_writes=notes=descriptions=g_tab_ready=0;
    fail_rva=0;failure_kind=wrote_target=faulted=0;
    memset(&channel,0,sizeof channel);g_base=base_address;g_pid=100;g_cr3=123;
    for(unsigned i=0;i<N;i++) {
        const struct pline *l=&vfx_tab_lines[i];
        assert(hexb(l->orig,memory+l->rva,l->n)==(int)l->n);
    }
}
static void assert_original(void) {
    uint8_t expected[2048];
    for(unsigned i=0;i<N;i++) {
        const struct pline *l=&vfx_tab_lines[i];hexb(l->orig,expected,l->n);
        assert(!memcmp(memory+l->rva,expected,l->n));
    }
    struct vfx_ui_shared zero={0};assert(!memcmp(&channel,&zero,sizeof zero));
}
int main(void) {
    assert(N==181);
    reset();assert(install_menu()==1&&menu_writes==N&&g_tab_ready);
    assert(channel.magic==VFX_UI_MAGIC&&channel.count==37&&channel.host_ready);
    assert(group_state(g_base,&(struct pgroup){"test",g_names,N})==S_DONE);
    int old_writes=menu_writes;assert(install_menu()==1&&menu_writes==old_writes);
    /* Preserve the complete QSSR ABI list at the console's ASLR base. */
    for(unsigned i=0;i<69;i++) {uint64_t value;memcpy(&value,memory+0xe805c00+8*i,8);assert(value>=base_address&&value<base_address+sizeof memory);}
    reset();memory[vfx_tab_lines[0].rva]=0x91;
    assert(install_menu()==0&&menu_writes==0&&memory[vfx_tab_lines[0].rva]==0x91);
    /* Upstream's area check includes gaps between generated records. */
    reset();uint32_t gap=0,low=TAB_HI,high=TAB_LO;
    for(unsigned i=0;i<N;i++)if(g_names[i].rva>=TAB_LO&&g_names[i].rva+g_names[i].n<=TAB_HI) {
        if(g_names[i].rva<low)low=g_names[i].rva;
        if(g_names[i].rva+g_names[i].n>high)high=g_names[i].rva+g_names[i].n;
    }
    for(uint32_t at=low;at<high&&!gap;at++) {
        int in_line=0;
        for(unsigned i=0;i<N;i++)if(at>=g_names[i].rva&&at<g_names[i].rva+g_names[i].n)in_line=1;
        if(!in_line&&at>0xe805000u)gap=at;
    }
    assert(gap);memory[gap]=0x7a;assert(install_menu()==0&&menu_writes==0&&memory[gap]==0x7a);memory[gap]=0;
    const uint32_t failures[]={VFX_UI_RVA,0xe7c5600u,0xe806400u,0x52bf070u,
        VFX_UI_RVA+offsetof(struct vfx_ui_shared,host_ready)};
    for(unsigned i=0;i<sizeof failures/sizeof *failures;i++)for(int kind=1;kind<=2;kind++) {
        reset();fail_rva=failures[i];failure_kind=kind;
        assert(install_menu()==0&&faulted);assert_original();
    }
    puts("Pinned Leonida helper bodies verified. Full 181-line ASLR menu, QSSR ABI list, occupied-memory refusal and bridge/table failure rollback pass.");
}
'''
with tempfile.TemporaryDirectory(prefix='vicefx-leonida-framework-') as td:
    temp=Path(td)
    (temp/'vfx_tab.h').write_bytes((root/'generated/01.002.001/vfx_tab.h').read_bytes())
    source=temp/'test.c';source.write_text(prelude.replace('channel','live_bridge')+'\n'+core+'\n'+test.replace('channel','live_bridge'))
    exe=temp/'test'
    subprocess.run(['clang','-std=c11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all',
                    '-I',str(temp),'-I',str(root),'-I',str(root/'menu_adapter'),'-I',str(root.parent/'m3b3'),
                    str(source),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
