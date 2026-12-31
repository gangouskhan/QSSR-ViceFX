#pragma once
/* Wait for the menu to settle. When Leonida owns the block, only attach
 * to a verified complete menu. Never start its block loader a second time. */
static int open_display(int peer,int *tries) {
    static const uint64_t signature=OWN_MAGIC;
    if (peer<0) return -1;
    if (peer) {
        if (!qs_matches(g_base+OWN_MARK,&signature,sizeof signature)) return 0;
        enum menu_kind kind=menu_kind();
        if (kind==ALONE) return 0; /* Leonida has not installed its hooks yet. */
        if (kind!=WITH_LE) {
            /* Allow a partially installed menu to settle. Never take it over. */
            if (++*tries<OWN_TRIES) return 0;
            lg("Unrecognized Leonida menu. Skipping Display integration.");
            return -1;
        }
    }
    /* The Settings registry can be present before its lists are populated.
     * Wait outside the game pause and do not spend any allocation retries. */
    struct option_binding options;
    if (!find_options(&options)) return 0;
    if (!peer) {
        if (le_running()!=0 || menu_kind()!=ALONE) return -1;
        int result=own_ensure(g_pid,g_base);
        if (result!=1) return result==OWN_LATER && ++*tries<OWN_TRIES ? 0 : -1;
    }
    if (game_stop()) return -1;
    int ok=publish_menu(peer ? WITH_LE : ALONE,&options);
    game_cont();
    if (!ok) {
        if (peer) {
            char known[96]="";
            size_t used_chars=0;
            for (size_t i=0;i<COUNT(le_menus) && used_chars<sizeof known;i++)
                used_chars+=snprintf(known+used_chars,sizeof known-used_chars,"%s%s",i?", ":"",le_menus[i].release);
            lg("Could not join Leonida's menu. This VI.QSSR knows Leonida %s, and another mod may have changed the menu",known);
        }
        return -1;
    }
    menu_begin();
    if (peer) lg("Display > Upscaling ready (shared with Leonida %s)",le_release);
    else lg("Display > Upscaling ready (standalone)");
    return 1;
}
