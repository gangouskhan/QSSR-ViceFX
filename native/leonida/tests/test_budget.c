#include "../../one/native_budget.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    uint64_t values[10],next=123;
    for(unsigned mode=0;mode<2;mode++) {
        uint32_t output=mode?2160:1440;
        uint64_t reserve=(uint64_t)(mode?164:76)<<20;
        for(unsigned i=0;i<10;i++)values[i]=NB_POOL_BYTES-reserve;
        assert(nb_plan(values,output,0,1,50,&next)==NB_READY);
        assert(next==NB_POOL_BYTES-reserve-NB_FG_BYTES);
        assert(nb_plan(values,output,1,1,50,&next)==NB_LATE);
        assert(nb_plan(values,output,17,1,50,&next)==NB_LATE);
        assert(nb_plan(values,output,0,1,1001,&next)==NB_LATE);
        assert(nb_plan(values,output,0,1,-1,&next)==NB_LATE);
        assert(nb_plan(values,output,0,0,50,&next)==NB_WAIT);
        values[6]=NB_POOL_BYTES;
        assert(nb_plan(values,output,0,1,50,&next)==NB_WAIT);
        values[6]=NB_POOL_BYTES-reserve+1;
        assert(nb_plan(values,output,0,1,50,&next)==NB_FOREIGN);
    }
    for(unsigned i=0;i<10;i++)values[i]=NB_POOL_BYTES;
    next=123;
    assert(nb_plan(values,1440,0,0,50,&next)==NB_WAIT && next==123);
    assert(nb_plan(values,900,0,1,50,&next)==NB_WAIT && next==123);
    struct nb_renderer renderer={.model_known=1};
    assert(nb_renderer_early(&renderer));
    renderer.provider=1;assert(!nb_renderer_early(&renderer));renderer.provider=0;
    renderer.selected=1;assert(!nb_renderer_early(&renderer));renderer.selected=0;
    renderer.caps=1;assert(!nb_renderer_early(&renderer));renderer.caps=0;
    renderer.is_pro=1;assert(!nb_renderer_early(&renderer));renderer.is_pro=0;
    renderer.model_known=0;assert(!nb_renderer_early(&renderer));
    puts("Graphics budget: 1440p/4K reserves compose; partial, foreign and late startup states are rejected.");
}
