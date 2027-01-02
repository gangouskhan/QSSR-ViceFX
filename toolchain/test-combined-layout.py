#!/usr/bin/env python3
"""Exercise the real cave allocator and shared-data layout on both game builds."""
from pathlib import Path
import subprocess
import tempfile

repo=Path(__file__).resolve().parents[1]
tests=repo/'native/one/tests'
fixture=(tests/'cave_psp_test.c').read_text().split('int main(void) {',1)[0]
fixture+='''
#include "../../m2r/reg_shared.h"
#include "../../m2r/stage_shared.h"
#include "../../m3b2/alloc_shared.h"
int main(void) {
    g_mem=calloc(1,VA_EBOOT_END);
    if(!g_mem)return 1;
    for(g_gb=0;g_gb<GB_COUNT;g_gb++) {
        memset(g_mem,0,VA_EBOOT_END);
        memset(g_mem+GB(CL_LO),0xcc,CL_HI-CL_LO);
        CHECK(one_cave_compute(++g_pid,(uintptr_t)g_mem)==1,"combined caves fit build %d",g_gb);
        check_clear(g_gb==GB_0103?0x8f6a500:0x8f69380,0x80,"native Settings loader");
        check_clear(0x8f6a600,0x1100,"QSSR PM4 and code");
        for(int i=0;i<3;i++)CHECK(g_cl[i].va&&g_cl[i].len,"piece %d placed",i);
        const uint32_t pub=GB(UP_OUR_PUB),alloc=GB(UP_OUR_ALLOC),reg=GB(UP_OUR_REG);
        CHECK(pub==(g_gb==GB_0103?0xe6e3100u:0xe7c5700u),"published inputs map");
        CHECK(alloc==(g_gb==GB_0103?0xe6e2d40u:0xe7c5800u),"loader data map");
        CHECK(sizeof(struct alloc_shared)==UP_OUR_ALLOC_LEN,"loader reservation fits actual struct");
        CHECK(REG_H2_END==UP_OUR_REG_LEN,"initialization limited to active allocation log");
        CHECK(UP_OUR_STAGE_LEN==sizeof(struct stage_shared),"XML protection includes the entire stage handshake");
        CHECK(!overlaps(alloc,sizeof(struct alloc_shared),reg,REG_H2_END),"loader clear of hook");
        CHECK(!overlaps(alloc,sizeof(struct alloc_shared),GB(STAGE_VA_SHARED),sizeof(struct stage_shared)),"loader clear of stage");
        CHECK(!overlaps(pub,UP_OUR_PUB_LEN,alloc,sizeof(struct alloc_shared)),"published inputs clear of loader");
    }
    free(g_mem);
    printf("Combined cave/shared layout: %s\\n",g_fail?"FAIL":"PASS");
    return !!g_fail;
}
'''
with tempfile.TemporaryDirectory(prefix='vicefx-combined-layout-') as td:
    c=Path(td)/'layout.c';exe=Path(td)/'layout';c.write_text(fixture)
    subprocess.run(['clang','-std=c11','-O1','-g','-DG6_NATIVE_UI=1','-DG6_REDUCED=1',
        '-fsanitize=address,undefined','-fno-sanitize-recover=all','-I',str(tests),c,'-o',exe],check=True)
    subprocess.run([exe],check=True)
for test in ('native/one/tests/run_stage_image_test.sh','native/m2r/tests/run_stage_test.sh'):
    subprocess.run(['bash',str(repo/test)],check=True)
