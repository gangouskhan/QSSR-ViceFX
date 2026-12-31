/* Compose the known standalone QSSR and ViceFX startup memory reservations.
 * No upscaler implementation or module bytes are included. */
#pragma once
#include <stdint.h>
#define NB_POOL_BYTES (UINT64_C(6236)<<20)
#define NB_FG_BYTES (UINT64_C(1024)<<20)
#define NB_QS_STATE 0x0e7c7bf0u
#define NB_QS_STARTUP 0x084e4c92u
#define NB_MODEL_KNOWN 0x0e0e7658u
#define NB_IS_PRO 0x0e0e7650u
#define NB_SELECTED 0x0b3d2128u
#define NB_CAPS 0x0b3d212cu
#define NB_PROVIDER 0x0b3d2138u
struct nb_renderer {
    uint8_t model_known,is_pro,selected;
    uint32_t caps;
    uint64_t provider;
};
/* The same pre-renderer condition used by the separate QSSR host. This and
 * the phase/age checks are conservative startup guards, not an allocation
 * handshake with the other payload. Paired console testing is still needed. */
static inline int nb_renderer_early(const struct nb_renderer *s) {
    return s->model_known==1&&!s->is_pro&&!s->selected&&!s->caps&&!s->provider;
}
enum nb_result { NB_WAIT=0,NB_READY=1,NB_LATE=-1,NB_FOREIGN=-2 };
static inline int nb_plan(const uint64_t current[10],uint32_t output,uint8_t phase,
                          int activated,int64_t age,uint64_t *next) {
    if(age<0||age>1000||phase!=0)return NB_LATE;
    if(output!=1440&&output!=2160)return NB_WAIT;
    const uint64_t reserved=(uint64_t)(output==2160?164:76)<<20;
    const uint64_t expected=NB_POOL_BYTES-reserved;
    int stock=1;
    for(unsigned i=0;i<10;i++) {
        if(current[i]!=NB_POOL_BYTES)stock=0;
        if(current[i]!=expected&&current[i]!=NB_POOL_BYTES)return NB_FOREIGN;
    }
    if(stock||!activated)return NB_WAIT;
    for(unsigned i=0;i<10;i++)if(current[i]!=expected)return NB_WAIT;
    *next=expected-NB_FG_BYTES;
    return NB_READY;
}
