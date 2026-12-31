/* Bind the ASLR image base before the module's game-reading constructors. */
#pragma once
#include "alloc_shared.h"
#include <stdint.h>
static inline int runtime_bootstrap(const struct alloc_shared *sh, uint64_t *game_base) {
    if (!sh || !game_base || sh->magic != A_MAGIC || sh->init_in_entry != 1) return -1;
    const uint64_t base=sh->runtime_game_base;
    if (base<0x10000 || (base&0x3fff) || base>UINT64_MAX-0xe7c8000u) return -2;
    if (!sh->alloc_base || !sh->alloc_size || sh->alloc_size>(1ull<<30) ||
        sh->alloc_base>UINT64_MAX-sh->alloc_size || !sh->init_array_count || sh->init_array_count>64) return -3;
    const uint64_t end=sh->alloc_base+sh->alloc_size;
    if (sh->init_array_addr<sh->alloc_base || sh->init_array_addr>end ||
        sh->init_array_count>(end-sh->init_array_addr)/8u || (sh->init_array_addr&7u)) return -4;
    const uint64_t *ctors=(const uint64_t *)(uintptr_t)sh->init_array_addr;
    for (uint64_t i=0;i<sh->init_array_count;i++)
        if (ctors[i] && (ctors[i]<sh->alloc_base || ctors[i]>=end)) return -5;
    *game_base=base;
    for (uint64_t i=0;i<sh->init_array_count;i++)
        if (ctors[i]) ((void (*)(void))(uintptr_t)ctors[i])();
    return 0;
}
