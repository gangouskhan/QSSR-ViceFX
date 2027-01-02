#!/usr/bin/env python3
"""Run the real combined worker with fake process identity and FG callbacks."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
source=r'''
#define _DEFAULT_SOURCE 1
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/sysctl.h>
#include <sys/user.h>
static atomic_int live_pid,mode,phase,module_loads;
static _Atomic int64_t live_start,time_offset;
int64_t now_ms(void) {
    struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
    return (int64_t)ts.tv_sec*1000+ts.tv_nsec/1000000+atomic_load(&time_offset);
}
void lg(const char *format,...) {(void)format;}
int sysctl(const int *mib,unsigned count,void *out,size_t *length,const void *in,size_t in_length) {
    (void)in;(void)in_length;assert(count==4);
    struct kinfo_proc ki={.ki_pid=atomic_load(&live_pid)};
    if(ki.ki_pid!=mib[3])return -1;
    int64_t start=atomic_load(&live_start);
    ki.ki_start.tv_sec=start/1000000;ki.ki_start.tv_usec=start%1000000;
    assert(*length>=sizeof ki);*length=sizeof ki;memcpy(out,&ki,sizeof ki);return 0;
}
#include "combined_host.c"
int vicefx_native_session(void) {
    assert(vfx_native_find_game()==-1);
    atomic_store(&phase,1);vfx_combined_armed();
    pid_t pid;
    while((pid=vfx_native_find_game())<=0)usleep(1000);
    assert(vfx_combined_pool(pid)==5136||vfx_combined_pool(pid)==5048);
    if(atomic_load(&mode)==1)return 1; /* fail before installing initial hooks */
    vfx_combined_hooks_ready(pid);atomic_store(&phase,2);
    if(!vfx_combined_wait_menu(pid))return 1;
    atomic_fetch_add(&module_loads,1);
    vfx_native_backend_result(pid,0);atomic_store(&phase,3);
    return 0;
}
static void wait_phase(int expected) {
    for(int i=0;i<2000&&atomic_load(&phase)<expected;i++)usleep(1000);
    assert(atomic_load(&phase)>=expected);
}
static void wait_failure(pid_t pid) {
    for(int i=0;i<2000&&vfx_native_backend_status(pid)==0;i++)usleep(1000);
    assert(vfx_native_backend_status(pid)==-1);
}
static void finish(pid_t pid) {
    atomic_store(&live_pid,-1);vfx_combined_end(pid);
    assert(GET(idle)&&GET(pid)==-1);
}
int main(void) {
    assert(!vfx_combined_start());
    for(int trial=0;trial<4;trial++) {
        atomic_store(&phase,0);atomic_store(&mode,trial==2?1:0);
        assert(vfx_combined_arm());wait_phase(1);
        int prior=atomic_load(&module_loads);
        /* A QSSR-only launch never publishes a backend session. Closing it
         * leaves the worker armed for the next supported combined launch. */
        atomic_store(&live_pid,90+trial);atomic_store(&live_start,123000000+trial);
        usleep(3000);assert(vfx_native_find_game()==-1&&atomic_load(&module_loads)==prior);
        vfx_combined_end(90+trial);
        assert(GET(pid)==-1&&vfx_combined_arm());
        /* A running process alone never authorizes the FG worker. */
        pid_t pid=100+trial;int64_t start=567000003+trial;
        atomic_store(&live_pid,pid);atomic_store(&live_start,start);
        usleep(3000);assert(vfx_native_find_game()==-1&&atomic_load(&module_loads)==prior);
        unsigned pool=trial==1?5048:5136;
        vfx_combined_accept(pid,"PPSA38500",start,now_ms(),pool);
        assert(vfx_native_find_game()==pid&&!strcmp(vfx_native_title(),"PPSA38500"));
        if(trial==2) {
            wait_failure(pid);assert(vfx_combined_hooks_status(pid)==-1);
            vfx_combined_menu_finished(pid,1); /* menu can still succeed */
        } else {
            wait_phase(2);usleep(3000);
            assert(atomic_load(&module_loads)==prior); /* blocked behind native menu */
            if(trial==3) {
                atomic_fetch_add(&time_offset,180001);wait_failure(pid);
                assert(atomic_load(&module_loads)==prior);
            } else {
                vfx_combined_menu_finished(pid,trial==1?-1:1);wait_phase(3);
                assert(vfx_native_backend_status(pid)==1&&atomic_load(&module_loads)==prior+1);
            }
        }
        /* A reused PID is not this session's game. */
        atomic_store(&live_start,start+1);assert(vfx_native_find_game()==-1);
        finish(pid);
    }
    puts("Actual combined host: waits for renderer publication, stages menu/FG writes, isolates menu/FG failures, rejects reused PIDs, times out without loading, and rearms for new launches.");
}
'''
with tempfile.TemporaryDirectory(prefix='qssr-vicefx-coordination-') as td:
    temp=Path(td);(temp/'sys').mkdir()
    (temp/'sys/sysctl.h').write_text('#pragma once\n#include <stddef.h>\n#define CTL_KERN 1\n#define KERN_PROC 14\n#define KERN_PROC_PID 1\nint sysctl(const int *,unsigned,void *,size_t *,const void *,size_t);\n')
    (temp/'sys/user.h').write_text('#pragma once\n#include <sys/types.h>\n#include <sys/time.h>\nstruct kinfo_proc {pid_t ki_pid;struct timeval ki_start;};\n')
    c=temp/'test.c';c.write_text(source);exe=temp/'test'
    subprocess.run(['clang','-std=c11','-O1','-g','-pthread','-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all','-I',str(temp),'-I',str(root/'src'),str(c),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,timeout=20)
