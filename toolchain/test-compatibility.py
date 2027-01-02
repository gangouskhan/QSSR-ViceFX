#!/usr/bin/env python3
"""Exercise firmware readiness and real game signatures without a console."""
from pathlib import Path
import subprocess
import tempfile
from native_compat import artifact_name, game_data_0103, loader_sdk, GAME_DATA_0103

ROOT = Path(__file__).resolve().parents[1]
FIRMWARE = r'''
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
unsigned long KERNEL_ADDRESS_DATA_BASE=1, KERNEL_ADDRESS_ALLPROC=2;
unsigned long KERNEL_OFFSET_PROC_P_PID=0xbc, KERNEL_OFFSET_PROC_P_VMSPACE=0x200;
unsigned long KERNEL_OFFSET_VMSPACE_VM_PMAP=0x1e8;
static uint32_t firmware;
static int read_error, wrong_pid, reads;
static intptr_t proc=0x1000;
uint32_t kernel_get_fw_version(void) { return firmware; }
intptr_t kernel_get_proc(pid_t pid) { assert(pid==getpid()); return proc; }
int kernel_copyout(intptr_t address,void *out,size_t size) {
    assert(address==proc+0xbc && size==sizeof(pid_t)); ++reads;
    pid_t pid=getpid()+wrong_pid; memcpy(out,&pid,size); return read_error;
}
#include "native/compat/firmware.h"
int main(void) {
    const uint32_t versions[]={0x01000000u,0x04500005u,0x07610000u,
        0x10000000u,0x10010000u,0x10200000u,0x10400000u,0x10600000u,
        0x11000000u,0x11200000u,0x11400000u,0x11600000u,
        0x12000000u,0x12020000u,0x12200000u,0x12400000u,0x12600000u,0x12700000u,
        0x13000000u,0x13200000u,0x13400000u,0x13420000u,0x13600007u,
        0x14000000u,0x14100000u,0x14200000u,0x14220000u,0x14230000u,0x14400000u,0x14420000u,
        0x15000000u};
    /* Simulated SDK support: the future value tests absence of an upper band,
       not a claim that any shipping SDK supports that firmware. */
    for(size_t i=0;i<sizeof versions/sizeof *versions;i++) {
        firmware=versions[i]; assert(!g6_firmware_error());
    }
    firmware=0;reads=0;assert(g6_firmware_error()&&!reads);
    firmware=0x14420000u;
    unsigned long *required[]={&KERNEL_ADDRESS_DATA_BASE,&KERNEL_ADDRESS_ALLPROC,
        &KERNEL_OFFSET_PROC_P_PID,&KERNEL_OFFSET_PROC_P_VMSPACE,
        &KERNEL_OFFSET_VMSPACE_VM_PMAP};
    for(size_t i=0;i<sizeof required/sizeof *required;i++) {
        unsigned long saved=*required[i];*required[i]=0;reads=0;
        assert(g6_firmware_error()&&!reads);*required[i]=saved;
    }
    proc=0;assert(g6_firmware_error());proc=-1;assert(g6_firmware_error());proc=0x1000;
    read_error=-1;assert(g6_firmware_error());read_error=0;
    wrong_pid=1;assert(g6_firmware_error());wrong_pid=0;assert(!g6_firmware_error());
}
'''
IDENTITY = r'''
#include <assert.h>
#include <string.h>
#include "native/viqssr/src/game_build.h"
#define game_signatures sig102
#include "native/viqssr/src/game/01.002.001/build.h"
#undef game_signatures
#undef GAME_CORE
#undef GAME_VERSION
#undef GAME_READY
#define game_signatures sig103
#include "native/viqssr/src/game/01.003.001/build.h"
#undef game_signatures
static const struct game_core a={"01.002.001",sig102,3,NULL,NULL};
static const struct game_core b={"01.003.001",sig103,3,NULL,NULL};
static const struct game_core *const cores[]={&a,&b};
static const struct game_core *running;
static uint64_t base;
static int mode, corrupt;
static int read_game(uint64_t address,void *out,size_t size) {
    assert(size==16);
    if(mode==1)return -1;
    if(mode==2)return 0; /* mdbg says success but supplies nothing */
    memset(out,mode==3?0:0xcc,size);
    if(mode==3)return 0;
    for(size_t i=0;i<running->nwindows;i++) if(address==base+running->windows[i].rva) {
        memcpy(out,running->windows[i].bytes,size);
        if(corrupt && i==0)((unsigned char *)out)[0]^=1;
    }
    return 0;
}
int main(void) {
    for(size_t title=0;title<G6_GAME_TITLE_COUNT;title++) {
        assert(game_title_known(G6_GAME_TITLES[title]));
        assert(g6_game_process_matches("eboot.bin",G6_GAME_TITLES[title]));
        for(size_t v=0;v<2;v++)for(unsigned aslr=0;aslr<2;aslr++) {
            running=cores[v];base=aslr?0x4400120000ull:0x400000;
            const struct game_core *picked=NULL;enum window_answer got;
            mode=corrupt=0;
            assert(game_pick(cores,2,base,read_game,&picked)==GAME_MATCH&&picked==running);
            assert(game_ask(cores,2,base,read_game,&picked,&got)==GAME_MATCH&&picked==running);
            corrupt=1;picked=NULL;
            assert(game_pick(cores,2,base,read_game,&picked)==GAME_MISMATCH&&!picked);
            assert(game_ask(cores,2,base,read_game,&picked,&got)==GAME_MISMATCH&&!picked);
            corrupt=0;
            for(mode=1;mode<=3;mode++) {
                assert(game_ask(cores,2,base,read_game,&picked,&got)==GAME_UNREADABLE&&!picked);
                if(mode==2)assert(got==WINDOW_LOCKED);
                else assert(game_pick(cores,2,base,read_game,&picked)==GAME_UNREADABLE&&!picked);
            }
        }
    }
    assert(!game_title_known(NULL)&&!game_title_known("")&&!game_title_known("PPSA38500-extra"));
    assert(!game_title_known("CUSA38500")&&!game_title_known("PPSA00000"));
    assert(!g6_game_process_matches("shellcore","PPSA38500"));
    assert(!g6_game_process_matches("eboot.bin.extra","PPSA38500"));
}
'''

with tempfile.TemporaryDirectory(prefix='vicefx-compat-') as td:
    temp=Path(td)
    (temp/'ps5').mkdir()
    (temp/'ps5/kernel.h').write_text('/* declarations supplied by host fixture */\n')
    for name,source in [('firmware',FIRMWARE),('identity',IDENTITY)]:
        c=temp/(name+'.c');binary=temp/name;c.write_text(source)
        subprocess.run(['clang','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                        '-fsanitize=address,undefined','-fno-sanitize-recover=all',
                        '-I',str(temp),'-I',str(ROOT),str(c),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True,timeout=30)
    assert game_data_0103(temp)==[]
    (temp/GAME_DATA_0103[0]).write_text('fixture')
    try: game_data_0103(temp)
    except ValueError as e: assert 'missing' in str(e)
    else: raise AssertionError('partial backend data accepted')
    for name in GAME_DATA_0103:(temp/name).write_text('fixture')
    assert len(game_data_0103(temp))==3
    for name in ('sdk-current','sdk-fw1360-1442'):
        for file in ('bin/prospero-clang','target/lib/crt1.o','target/include/ps5/kernel.h'):
            path=temp/name/file;path.parent.mkdir(parents=True,exist_ok=True);path.touch()
    assert loader_sdk(temp)==(temp/'sdk-current').resolve()
    assert loader_sdk(temp,temp/'sdk-fw1360-1442')==(temp/'sdk-fw1360-1442').resolve()
    try:loader_sdk(temp,temp/'missing')
    except ValueError:pass
    else:raise AssertionError('explicit missing SDK silently replaced')
    assert artifact_name(True,'r3')=='ps5-qssr-vicefx-combined-r3.elf'
subprocess.run(['bash',str(ROOT/'native/one/tests/run_game_build_test.sh')],check=True)
print('Firmware readiness, three regional IDs, both QSSR signatures, ASLR, unreadable/locked code and build inputs passed.')
