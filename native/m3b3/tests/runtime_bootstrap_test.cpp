#include "../runtime_bootstrap.h"
#include "../../one/game_build.h"
#include <assert.h>
#include <stdio.h>
#include <sys/mman.h>
#include <algorithm>

extern "C" void *a_thread(void *);
static uint64_t runtime_base,expected_base;
static int first_count,second_count,entry_count,delegate;
static void first_constructor() {
    assert(runtime_base==expected_base);
    assert(gb_in_game(runtime_base)==GB_0102);
    ++first_count;
}
static void second_constructor() { assert(first_count==1); ++second_count; }
static uint64_t constructors[2]={(uintptr_t)&first_constructor,(uintptr_t)&second_constructor};
static uint64_t entry(void *p) {
    auto *sh=(alloc_shared *)p;
    if (delegate) {
        assert(!first_count && !second_count);
        assert(!runtime_bootstrap(sh,&runtime_base));
    }
    assert(first_count==1 && second_count==1);
    ++entry_count; sh->run=0; return 0;
}
static alloc_shared context() {
    alloc_shared sh={}; sh.magic=A_MAGIC;
    sh.runtime_game_base=expected_base; sh.init_in_entry=1;
    const uint64_t lo=std::min({(uint64_t)(uintptr_t)constructors,(uint64_t)(uintptr_t)&first_constructor,
                              (uint64_t)(uintptr_t)&second_constructor,(uint64_t)(uintptr_t)&entry})&~0x3fffull;
    const uint64_t hi=std::max({(uint64_t)(uintptr_t)(constructors+2),(uint64_t)(uintptr_t)&first_constructor+1,
                              (uint64_t)(uintptr_t)&second_constructor+1,(uint64_t)(uintptr_t)&entry+1});
    sh.alloc_base=sh.alloc_pre=lo; sh.alloc_size=(hi-lo+0x3fff)&~0x3fffull;
    sh.init_array_addr=(uintptr_t)constructors; sh.init_array_count=2;
    sh.entry_offset=(uintptr_t)&entry-lo; sh.run=sh.blob_ready=1;
    return sh;
}
int main() {
    /* The console's exact ASLR base from the R1 crash. No mapping exists at
     * the inherited fixed GAME_BASE+GB_PARAM_0102 address. */
    expected_base=0x5305c000;
    void *game=mmap((void *)(uintptr_t)expected_base,0xe7c8000,PROT_READ|PROT_WRITE,
                   MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
    assert(game!=(void *)-1 && (uintptr_t)game==expected_base);
    memcpy((void *)(uintptr_t)(expected_base+GB_PARAM_0102+8),"ORBI",4);
    alloc_shared sh=context(); uint64_t output=123;
    assert(runtime_bootstrap(nullptr,&output)<0 && output==123);
    sh.magic=0; assert(runtime_bootstrap(&sh,&output)<0); sh=context();
    sh.runtime_game_base++; assert(runtime_bootstrap(&sh,&output)<0); sh=context();
    sh.init_array_count=65; assert(runtime_bootstrap(&sh,&output)<0); sh=context();
    sh.init_array_addr=sh.alloc_base+sh.alloc_size; assert(runtime_bootstrap(&sh,&output)<0); sh=context();
    const uint64_t saved=constructors[1]; constructors[1]=sh.alloc_base-1;
    assert(runtime_bootstrap(&sh,&output)<0 && !first_count && !second_count && output==123);
    constructors[1]=saved;
    delegate=1; runtime_base=0;
    assert(a_thread(&sh)==nullptr);
    assert(first_count==1 && second_count==1 && entry_count==1 && sh.called==1 && sh.call_result==0);
    /* The actual threadblob still initializes legacy modules before entry. */
    first_count=second_count=entry_count=0; delegate=0; runtime_base=expected_base;
    sh=context(); sh.init_in_entry=0;
    assert(a_thread(&sh)==nullptr);
    assert(first_count==1 && second_count==1 && entry_count==1 && sh.called==1);
    munmap(game,0xe7c8000);
    puts("ASLR startup regression: actual threadblob binds the console's game base before constructors, exactly once; legacy order retained");
}
