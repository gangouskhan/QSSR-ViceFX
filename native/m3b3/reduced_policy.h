/* Reduced ViceFX: frame generation, Windy Natural and Trainer only.
 * A runtime allow list also rejects settings left by the full payload. */
#pragma once
#include <string.h>
#ifndef G6_NATIVE_UI
#define G6_NATIVE_UI 0
#endif
#ifndef G6_REDUCED
#define G6_REDUCED 0
#endif
static inline int reduced_patch_allowed(const char *id) {
    return !strcmp(id, "fps-unlock") || !strcmp(id, "fps-40") || !strcmp(id, "fps-full") ||
           !strcmp(id, "120hz") || !strcmp(id, "gpumem") || !strcmp(id, "closefix") ||
           !strcmp(id, "closefix-off");
}
static inline int reduced_switch_allowed(const char *path) {
    static const char prefix[] = "/data/viceFx/ps5-fg-";
    if (strncmp(path, prefix, sizeof(prefix)-1)) return 0;
    const char *id = path + sizeof(prefix)-1;
    if (!strncmp(id, "patch-", 6)) return reduced_patch_allowed(id+6);
    if (!strncmp(id, "tr-", 3) || !strcmp(id, "trainer")) return 1;
    static const char *const keep[] = {
        "mvfg", "fsr3", "hybrid", "f4-fg", "f4-x3", "f4-x4", "gens0", "gens1", "huddetect", "hudalways", "nohudmask",
        "nostale", "nocut", "noguard", "nouimask", "nosuspend", "f5-nodyn", "f5-pin3", "f5-pin4",
        "tclight", "tclight-writing",
        "menukey-hold", "menukey-l3r3", "menukey-l3r3-hold"
    };
    for (unsigned i=0; i<sizeof(keep)/sizeof(keep[0]); ++i)
        if (!strcmp(id, keep[i])) return 1;
    return 0;
}
