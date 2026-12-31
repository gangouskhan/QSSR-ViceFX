/* Only inspect the current graphics thread's unsubmitted AGC buffer
   while the native upscaler call owns it. */
#include "qssr.h"
extern __attribute__((visibility("hidden"))) struct qs_state qs;
extern __attribute__((visibility("hidden"))) union qs_view qs_taa;
extern __attribute__((visibility("hidden"))) uintptr_t qs_provider;
extern __attribute__((visibility("hidden"))) void qs_attempt(union qs_view *,uintptr_t *,uintptr_t);
extern __attribute__((visibility("hidden"))) void qs_snapshot(const union qs_view *,uintptr_t);
typedef void *(*qs_pass)(uintptr_t *,union qs_view *,uintptr_t *);

#if __STDC_HOSTED__
extern uintptr_t *qs_commands(void);
#else
__attribute__((always_inline)) static uintptr_t *qs_commands(void) {
    uintptr_t ctx;
    __asm__ volatile("movq %%fs:0,%0\n\tmovq -40(%0),%0" : "=r"(ctx) :: "memory");
    return (uintptr_t *)(ctx+QS_AGC_COMMANDS);
}
#endif

/* Both command walks accept single-word padding and complete type-3 packets. */
static unsigned qs_packet_words(const uint32_t *p,const uint32_t *end) {
    uint32_t h=*p,len=((h>>16)&16383)+2;
    if (h==0xffff1000 || h>>30==2) return 1;
    return h>>30==3 && len<=(unsigned)(end-p) ? len : 0;
}

/* Honor waits only when a preceding release in the same range supplies
   the value without shader participation. Don't follow indirect buffers.
   Normal TAA has two direct 8x8 dispatches. Reject all other shapes. */
static int qs_pair(struct qs_report *r,uint32_t *p,uint32_t *end,uint32_t **pair) {
    const uint32_t *release=0;
    unsigned n=0;
    while (p<end) {
        unsigned len=qs_packet_words(p,end),op=(*p>>8)&255;
        if (!len) return 1;
        if (len==1) { ++p; continue; }
        switch(op) {
        case 0x15:
            if (n==2 || len!=5 || p[3]!=1 ||
                p[1]!=((n?r->width:r->view_w)+7)/8 ||
                p[2]!=((n?r->height:r->view_h)+7)/8) return 2;
            pair[n++]=p;
            break;
        case 0x49:
            release=(len==8 && (p[2]&~0x10000u)==0x20000000)?p:0;
            break;
        case 0x3c:
            if (!release || len!=7 || p[2]!=release[3] || p[3]!=release[4] ||
                ((p[1]&~0x100u)!=0x13 && (p[1]&~0x100u)!=0x15) || (release[5]&p[5])!=p[4]) return 3;
            break;
        case 0x50:
            if (len!=7) return 4;
            release=0;
            break;
        case 0x46: case 0x47: case 0x48:
            release=0;
            break;
        case 0x10: case 0x11: case 0x58: case 0x63: case 0x64: case 0x68:
        case 0x69: case 0x76: case 0x77: case 0x79: case 0x7a: case 0x9b: case 0x9f:
            break;
        default: return 0x100|op;
        }
        p+=len;
    }
    return n==2?0:5;
}

/* The library pads the command area. Count direct compute packets
   separately so a padded but empty stream cannot suppress GTA's work. */
static unsigned qs_launches(const uint32_t *p,const uint32_t *end) {
    unsigned count=0;
    while (p<end) {
        unsigned len=qs_packet_words(p,end);
        if (!len) return 0;
        if (((*p>>8)&255)==0x15 && len==5 && p[1] && p[2] && p[3]) ++count;
        p+=len;
    }
    return count;
}

/* GTA chooses the sampler bias during apply. Request Auto only for this
   call. The next stock apply uses the original mode and restores its bias.
   Leave the manual value at +0xb0 and sampler updates to GTA. */
static void *qs_apply_upscaled(qs_pass native,uintptr_t *out,union qs_view *view,uintptr_t *scene) {
    uint32_t mode=view->w[42]; /* +0xa8: 0 off, 1 auto, 2 manual */
    int adjust=(mode==0 || mode==2) && view->w[17] && view->w[17]<view->w[19];
    if (!adjust) return native(out,view,scene);
    view->w[42]=1;
    void *result=native(out,view,scene);
    view->w[42]=mode;
    return result;
}

__attribute__((section(".entry")))
void *qs_apply(uintptr_t *out,union qs_view *view) {
    /* The checked caller populates its seven handles at rsp+9e0 and
       passes its unchanged 176-byte scene at rsp+db0. */
    uintptr_t *in=(uintptr_t *)((uintptr_t)out+0x3d0);
    qs_pass native=((qs_pass *)view->q[0])[13];
    struct qs_report *r=&qs.report;
    if (view!=&qs_taa || qs_provider!=(uintptr_t)view) return native(out,view,in);

    /* If GTA has to draw this frame its history is stale. Flag the camera
       cut on the native copy only. PSML tracks its own history. */
    uintptr_t copy[22],*scene=in;
    if (r->dirty) {
        for (unsigned i=0;i<22;i++) copy[i]=in[i];
        ((uint8_t *)copy)[61]=1;
        scene=copy;
        r->dirty=0;
    }
    if (!r->active || r->error) return native(out,view,scene);
    if (view->b[152]==1) {
        ++r->aux_frames;
        r->phase=QS_AUX;
        return native(out,view,scene);
    }
    uintptr_t *cb=qs_commands();
    uintptr_t bottom=cb[0],start=cb[2];
    void *result=qs_apply_upscaled(native,out,view,scene);
    uintptr_t end=cb[2];
    uint32_t frames=r->frames;
    uintptr_t dest=out[6]?out[6]:out[0];
    qs_attempt(view,in,dest);
    if (frames==r->frames || r->phase!=QS_DRAWING) return result;

    r->launches=0;
    r->words=(uint32_t)((end-start)>>2);
    r->reason=6;
    /* GTA can append mask work after the PSML callback. Only commands
       in the callback itself can prove the colour pass ran. */
    uintptr_t final=cb[2],submit=bottom+r->command_offset,done=submit+r->command_bytes;
    if (bottom && cb[0]==bottom && bottom<=start && start<end && end<=submit && submit<done && done<=final &&
        final<=cb[3] && cb[3]<=cb[1] && end-start<=4096 && final-end<=0x20000 &&
        !((start|end|submit|done|final)&3)) {
        uint32_t *pair[2];
        r->launches=qs_launches((uint32_t *)submit,(uint32_t *)done);
        r->reason=qs_pair(r,(uint32_t *)start,(uint32_t *)end,pair);
        if (!r->reason && !r->launches) r->reason=7;
        if (!r->reason) {
            /* Two five-word NOPs. Preserve every barrier, state change,
               event and payload word, including the post-pass commands. */
            *pair[0]=*pair[1]=0xc0031000u;
            ++r->bypasses;
            r->dirty=1;
            qs_snapshot(view,dest);
            return result;
        }
    }
    ++r->retained;
    return result;
}
