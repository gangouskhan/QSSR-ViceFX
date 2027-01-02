#!/usr/bin/env python3
"""Install the actual ViceFX table and QSSR menu in one simulated game."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
le=root.parent/'leonida'
source=(root/'tests/test_menu.c').read_text()
source='#include <errno.h>\n#include <signal.h>\n#include <sys/types.h>\n'+source
source=source.replace('static int g_own_gone, writes, fail;','static int g_own_gone, writes, fail;\nstatic uint64_t fail_address;')
source=source.replace('return ++writes!=fail;','++writes;\n    if(a==fail_address) {fail_address=0;return 0;}\n    return writes!=fail;')
start=source.index('/* Simulated launch,')
end=source.index('static int tries;',start)
source=source[:start]+r'''
#include "native_ui_abi.h"
static int peer_present,loads,stops,g_pid,g_tab_ready,allocation_result;
#include "menu_build.h"
static int hexb(const char *s,uint8_t *b,int maximum) {
    int n=0;unsigned v;
    while(s[0]&&s[1]&&n<maximum&&sscanf(s,"%2x",&v)==1) {b[n++]=v;s+=2;}
    return n;
}
static int phys_rw(uint64_t address,void *bytes,size_t length,int write) {
    return write ? (qs_put(address,bytes,length)?0:-1) : qs_read(address,bytes,length);
}
static int own_gone(pid_t pid) {(void)pid;return g_own_gone;}
static int fake_kill(pid_t pid,int signal) {(void)pid;(void)signal;return 0;}
static int fake_usleep(unsigned micros) {(void)micros;return 0;}
#define kill fake_kill
#define usleep fake_usleep
#include "menu_framework.inc"
static int game_stop(void) {assert(!stops);++stops;return 0;}
static void game_cont(void) {assert(stops==1);--stops;}
static int own_ensure(int pid,uint64_t base) {assert(pid==g_pid&&base==g_base);++loads;return allocation_result;}
#define OWN_LATER (-1)
#define OWN_TRIES 6
#include "combined_menu_start.h"
''' +source[end:]
source=source.replace('return open_display(peer,&tries);','(void)peer;return open_display(&tries);')
source=source[:source.index('int main(void) {')]+r'''
static const uint32_t regions[][2]={
    PRESERVED_REGIONS
};
static void prepare(void) {
    reset();g_tab_ready=loads=stops=tries=g_own_gone=0;g_pid=100;allocation_result=1;fail_address=0;
    for(unsigned i=0;i<COUNT(g_names);i++) {
        const struct pline *l=&g_names[i];
        assert(hexb(l->orig,memory+l->rva,l->n)==(int)l->n);
    }
    for(unsigned i=0;i<COUNT(regions);i++)memset(memory+regions[i][0],0x5a,regions[i][1]);
}
static void check_regions(void) {
    for(unsigned i=0;i<COUNT(regions);i++)for(unsigned j=0;j<regions[i][1];j++)
        assert(memory[regions[i][0]+j]==0x5a);
}
int main(void) {
    static const uint64_t bases[]={0x400000,0x46b90000,0x4400120000};
    for(unsigned b=0;b<COUNT(bases);b++) {
        g_base=bases[b];prepare();
        assert(open_display(&tries)==1&&loads==1&&g_tab_ready&&!stops);
        struct vfx_ui_shared bridge;qs_read(g_base+VFX_UI_RVA,&bridge,sizeof bridge);
        assert(bridge.magic==VFX_UI_MAGIC&&bridge.host_ready&&bridge.count==37);
        assert(q(LABELS)==194+QS_LABELS&&!q(ROWS+73*8));
        check_regions();
        /* QSSR's full preservation, controls, rollback and foreign-table tests
         * now run against the exact generated ViceFX table, not a facsimile. */
        prepare();assert(install_menu());writes=0;check(WITH_LE,NULL);check_regions();
        prepare();allocation_result=OWN_LATER;
        for(int i=1;i<OWN_TRIES;i++)assert(!open_display(&tries));
        assert(open_display(&tries)<0&&!g_tab_ready&&!writes);
        prepare();fail=1;
        assert(open_display(&tries)<0&&!g_tab_ready);
        check_regions();
        prepare();fail_address=g_base+QS_AREA;
        assert(open_display(&tries)<0&&g_tab_ready&&loads==1);
        assert(q(MOCK_SLOT)==g_base+MOCK_LIST);
        assert(group_state(g_base,&(struct pgroup){"native",g_names,COUNT(g_names)})==S_DONE);
        assert(open_display(&tries)==1&&loads==1);check_regions();
    }
    puts(TEST_GAME_VERSION ": actual combined menu, 181-line ViceFX table plus 4 QSSR rows, three load bases, intact FG/QSSR storage, allocation/retry and rollback checks passed.");
}
'''
regions={
    '01.002.001':[(0xe7c5700,0xd8),(0xe7c5800,0x268),(0xe7c6000,0xb00),(0xe7c7ff8,8),
                 (0xe7c6b00,0x110),(0xe7c6c40,0x100),
                 (0xe7c7bf0,0x210),(0x8f69440,0xf25),(0x8f6a600,0x1100),(0x8f6b740,0x824)],
    '01.003.001':[(0xe6e3100,0xd8),(0xe6e2d40,0x268),(0xe6e2000,0xb00),(0xe6e3ff8,8),
                 (0xe6e2b00,0x110),(0xe6e2c40,0x100),
                 (0xe6e3bf0,0x210),(0x8ec9440,0xf25),(0x8eca600,0x1100),(0x8ecb740,0x824)],
}
with tempfile.TemporaryDirectory(prefix='qssr-vicefx-menu-') as td:
    temp=Path(td)
    (temp/'data_tab.h').write_text('#pragma once\n#include "pline.h"\n#include "'+str(le/'menu_adapter/data_tab.h')+'"\n')
    c=temp/'test.c';exe=temp/'test'
    for version,preserved in regions.items():
        c.write_text(source.replace('PRESERVED_REGIONS',','.join('{%#x,%#x}'%r for r in preserved)))
        subprocess.run(['clang','-std=c11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all',
                        '-DLE_FIXTURE="3.4.0"',f'-DTEST_GAME_VERSION="{version}"','-I',str(temp),'-I',str(root/'src'),
                        '-I',str(root/'src/game'/version),'-I',str(root/'src/obj'/version),
                        '-I',str(le),'-I',str(le/'generated'/version),
                        '-I',str(le.parent/'m3b3'),str(c),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True,timeout=30,cwd=root)
