#!/usr/bin/env python3
"""Exercise the real linked wrappers with concurrent and nested SDK calls."""
from pathlib import Path
import re
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
names=re.findall(r'^VFX_HOST_IO\([^,]+,([A-Za-z_][A-Za-z0-9_]*)',(root/'host_io_api.inc').read_text(),re.M)
assert len(names)==len(set(names)) and {'kernel_copyin','kernel_copyout','mdbg_copyin','mdbg_copyout'}<=set(names)
# Cover direct calls and function-pointer references in host sources. These
# files are the payload host, not the separately retained in-game backend.
repo=root.parents[1]
files=list((repo/'native/one').glob('*.c'))+list((repo/'native/one').glob('*.h'))+list((repo/'native/one').glob('*.inc'))
files+=list(root.glob('*.c'))+list(root.glob('*.h'))+list(root.glob('*.inc'))
files+=[repo/'native/m2r/m2inj.c',repo/'native/m2r/proc_write.h',repo/'native/m3b3/m3b3c.c',repo/'native/m3b3/sbxdata.h']
files+=list((repo/'native/viqssr/src').rglob('*.h'))+list((repo/'native/viqssr/src').glob('*.c'))
used=set()
for p in files:
    if p.name in {'host_io.c','host_io_api.inc'}:continue
    text=p.read_text()
    text=re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"','',text,flags=re.S)
    used.update(re.findall(r'\b(?:kernel|mdbg)_[A-Za-z0-9_]+',text))
used.discard('mdbg_read') # identify.h's local callback, which calls wrapped mdbg_copyout.
assert used<=set(names),f'Host SDK references missing a guard: {sorted(used-set(names))}'
sdk=r'''
#define _DEFAULT_SOURCE 1
#include <assert.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#define VFX_HOST_IO(type,name,parameters,arguments,error_value) extern type __wrap_##name parameters;
#include "host_io_api.inc"
#undef VFX_HOST_IO
static atomic_int active,peak,overlaps;
static int runtime_ready;
static _Thread_local int mock_errno;
static _Thread_local int depth;
int *vfx_test_errno_slot(void) {assert(runtime_ready);return &mock_errno;}
void mock_runtime_ready(void) {runtime_ready=1;}
void mock_reset(void) {atomic_store(&active,0);atomic_store(&peak,0);atomic_store(&overlaps,0);}
int mock_peak(void) {return atomic_load(&peak);}
int mock_overlaps(void) {return atomic_load(&overlaps);}
static int simulate(const char *name) {
    if(!runtime_ready)return 42;
    int outer=depth++==0;
    if(outer) {
        int n=atomic_fetch_add(&active,1)+1;
        int old=atomic_load(&peak);
        while(n>old&&!atomic_compare_exchange_weak(&peak,&old,n)) {}
        if(n>1)atomic_fetch_add(&overlaps,1);
    }
    if(!strcmp(name,"kernel_dynlib_mapbase_addr")) {
        uint8_t value=0;
        assert(__wrap_mdbg_copyout(1,0x1234,&value,1)==42);
    }
    struct timespec pause={0,50000};nanosleep(&pause,NULL);
    depth--;if(outer)atomic_fetch_sub(&active,1);
    errno=EIO;return 42;
}
#define VFX_HOST_IO(type,name,parameters,arguments,error_value) \
    type name parameters {return (type)simulate(#name);}
#include "host_io_api.inc"
#undef VFX_HOST_IO
'''
worker=r'''
#define _DEFAULT_SOURCE 1
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/types.h>
#include "host_io.h"
#define VFX_HOST_IO(type,name,parameters,arguments,error_value) extern type name parameters;
#include "host_io_api.inc"
#undef VFX_HOST_IO
void mock_reset(void);int mock_peak(void);int mock_overlaps(void);
void mock_runtime_ready(void);
static pthread_barrier_t start;
static void *run(void *arg) {
    (void)arg;pthread_barrier_wait(&start);
    uint8_t byte=0;
    for(int i=0;i<160;i++) {
        int64_t result;
        switch(i%4) {
        case 0:result=kernel_copyin(&byte,0x1234,1);break;
        case 1:result=kernel_copyout(0x1234,&byte,1);break;
        case 2:result=mdbg_copyout(1,0x1234,&byte,1);break;
        default:result=kernel_dynlib_mapbase_addr(1,0);break;
        }
        assert(result==42&&errno==EIO);
    }
    return NULL;
}
static void concurrent(void) {
    pthread_t threads[4];assert(!pthread_barrier_init(&start,NULL,4));
    for(unsigned i=0;i<4;i++)assert(!pthread_create(&threads[i],NULL,run,NULL));
    for(unsigned i=0;i<4;i++)assert(!pthread_join(threads[i],NULL));
    assert(!pthread_barrier_destroy(&start));
}
int main(void) {
    /* __error is unresolved during CRT startup. Any access here aborts. */
    uint8_t byte=0;
    assert(kernel_copyout(0x1234,&byte,1)==42);
    assert(kernel_get_proc(1)==42);
    mock_runtime_ready();
    /* Model the old uncoordinated host first, with harmless SDK mocks. */
    mock_reset();concurrent();assert(mock_peak()>1&&mock_overlaps()>0);
    mock_reset();assert(!vfx_host_io_start());assert(!vfx_host_io_start());
    concurrent();assert(mock_peak()==1&&mock_overlaps()==0);
    puts("Actual linked SDK guards: bootstrap needs no errno; enabled calls serialize across four threads, allow nested SDK calls, and preserve results/errno.");
}
'''
with tempfile.TemporaryDirectory(prefix='vicefx-host-io-test-') as td:
    temp=Path(td);(temp/'sdk.c').write_text(sdk);(temp/'worker.c').write_text(worker)
    (temp/'errno_test.h').write_text('#include <errno.h>\n#undef errno\nint *vfx_test_errno_slot(void);\n#define errno (*vfx_test_errno_slot())\n')
    exe=temp/'test'
    subprocess.run(['clang','-std=c11','-O1','-g','-pthread','-D_DEFAULT_SOURCE=1','-DVFX_HOST_IO_TEST',
                    '-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wno-unused-parameter',
                    '-include',str(temp/'errno_test.h'),'-I',str(root),str(root/'host_io.c'),str(temp/'sdk.c'),str(temp/'worker.c'),
                    *['-Wl,--wrap='+name for name in names],'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,timeout=15)
print('Host SDK reference coverage:',len(used),'APIs; guarded entries:',len(names))
