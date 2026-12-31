/* ViceFX backend <-> Leonida-compatible native Settings data. No upscaler API. */
#pragma once
#include <stdint.h>
#define VFX_UI_RVA 0x0e830000u
#define VFX_UI_SIZE 0x2000u
#define VFX_UI_MAGIC UINT64_C(0x3155495846454356)
#define VFX_UI_VERSION 2u
#define VFX_UI_MAX_ROWS 69u
struct vfx_ui_shared {
    uint64_t magic;
    uint32_t version, count, backend_ready, host_ready;
    uint32_t values[VFX_UI_MAX_ROWS];
    uint32_t description_rva[VFX_UI_MAX_ROWS];
    uint32_t backend_ticks;
    uint32_t reserved;
    /* Diagnostic words; the game's Settings value addresses above stay fixed. */
    uint32_t trainer_state,trainer_paused,trainer_anchor,trainer_ticks;
    uint32_t trainer_pending,trainer_applied,trainer_rejected,trainer_holds;
};
#if defined(__cplusplus)
static_assert(sizeof(vfx_ui_shared)<=VFX_UI_SIZE,"native Settings bridge fits its reservation");
#else
_Static_assert(sizeof(struct vfx_ui_shared)<=VFX_UI_SIZE,"native Settings bridge fits its reservation");
#endif
