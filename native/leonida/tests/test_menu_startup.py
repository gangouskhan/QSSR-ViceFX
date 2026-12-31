#!/usr/bin/env python3
"""Run the actual Settings core with simulated process memory and backend states.

Only platform I/O and the already separately tested schema/own allocator are
replaced. The menu installation and run_core control flow are unchanged.
"""
from pathlib import Path
import re
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
core=(root/'core.c').read_text()
core=re.sub(r'^#include (?!"menu_framework.inc").*$', '', core, flags=re.M)
prelude=r'''
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <signal.h>
#include <errno.h>
#include "native_ui_abi.h"
#include "pline.h"
typedef unsigned useconds_t;
#define GAME_VERSION "test"
#define GAME_READY 1
#define GAME_CORE test_core
#define NATIVE_BACKEND_SUPPORTED 1
#define VFX_READY_COUNT 0x1234u
#define BSS_TAIL_LO 0xe7c54e8u
#define BSS_TAIL_HI 0xe7c8000u
struct game_window {uint32_t rva;uint8_t bytes[16];};
struct game_core {const char *version;const struct game_window *windows;size_t n;int (*ready)(void);void (*run)(pid_t,uint64_t,uint64_t);};
static const struct game_window game_signatures[]={{0,{0}}};
static const struct pline vfx_tab_lines[]={{0x100,1,"00","01"}};
static const uint32_t vfx_tab_pointers[]={0x500};
static const uint32_t vfx_description_rvas[]={0xe808000};
static uint64_t g_cr3;
static int g_own,g_own_gone,g_own_mapped,g_own_claimed,g_ol_taken,g_tab_ready;
static int64_t ticks;
static int backend_status,connected,own_calls,menu_writes,notes,descriptions,never_settles;
static uint8_t installed;
static struct vfx_ui_shared channel;
static char last_description[160];
static const uint64_t base_address=0x5305c000;
static int64_t now_ms(void) {return ticks;}
static int fake_usleep(unsigned n) {ticks+=n/1000;return 0;}
static int fake_kill(pid_t pid,int sig) {(void)pid;(void)sig;return 0;}
#define usleep fake_usleep
#define kill fake_kill
static uint64_t proc_cr3(pid_t pid) {(void)pid;return 123;}
static int own_gone(pid_t pid) {(void)pid;return ticks>(never_settles?91000:1600);}
static int own_ensure(pid_t pid,uint64_t base) {(void)pid;assert(base==base_address);own_calls++;return 1;}
static void lg(const char *fmt,...) {(void)fmt;}
static void notify(const char *fmt,...) {(void)fmt;notes++;}
static int vfx_native_backend_status(pid_t pid) {(void)pid;return backend_status;}
static int phys_rw(uint64_t at,void *buf,size_t n,int write) {
    uint64_t rva=at-base_address;
    if(rva==VFX_READY_COUNT) {assert(!write&&n==2);uint16_t count=never_settles?0:7;memcpy(buf,&count,n);return 0;}
    if(rva==0x100) {assert(n==1);if(write)installed=*(uint8_t *)buf,menu_writes++;else *(uint8_t *)buf=installed;return 0;}
    if(rva>=VFX_UI_RVA&&rva+n<=VFX_UI_RVA+sizeof channel) {
        size_t offset=rva-VFX_UI_RVA;
        if(write)memcpy((uint8_t *)&channel+offset,buf,n);
        else {if(channel.host_ready)channel.backend_ready=connected;memcpy(buf,(uint8_t *)&channel+offset,n);}
        return 0;
    }
    if(rva==vfx_description_rvas[0]) {assert(write&&n==160);memcpy(last_description,buf,n);descriptions++;return 0;}
    assert(!"Unexpected platform memory access");return -1;
}
'''
test=r'''
static void reset(int status,int active) {
    ticks=0;backend_status=status;connected=active;
    own_calls=menu_writes=notes=descriptions=installed=never_settles=g_tab_ready=0;
    memset(&channel,0,sizeof channel);memset(last_description,0,sizeof last_description);
}
int main(void) {
    reset(0,0);run_core(100,base_address,123);
    assert(own_calls==1&&menu_writes==1&&installed==1&&channel.host_ready);
    assert(channel.magic==VFX_UI_MAGIC&&descriptions>0&&strstr(last_description,"inactive"));
    reset(-1,0);run_core(101,base_address,123);
    assert(menu_writes==1&&installed==1&&strstr(last_description,"did not start"));
    reset(1,1);run_core(102,base_address,123);
    assert(menu_writes==1&&installed==1&&descriptions==0);
    reset(0,0);never_settles=1;run_core(103,base_address,123);
    assert(menu_writes==0&&own_calls==0&&notes==1);
    puts("Actual Settings host: installs with pending or failed backend, preserves connected backend descriptions, and waits for renderer readiness.");
}
'''
with tempfile.TemporaryDirectory(prefix='vicefx-menu-startup-') as td:
    temp=Path(td);source=temp/'host.c';source.write_text(prelude+'\n'+core+'\n'+test)
    exe=temp/'host'
    (temp/'vfx_tab.h').write_text('#pragma once\n')
    subprocess.run(['clang','-std=c11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all',
                    '-I',str(temp),'-I',str(root),'-I',str(root/'menu_adapter'),
                    '-I',str(root.parent/'m3b3'),str(source),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
