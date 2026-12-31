#pragma once
/* One owner builds both sections. No peer detection, external-menu wait or
 * second own-block loader runs in this payload. */
static int open_display(int *tries) {
    if(!g_tab_ready) {
        int result=own_ensure(g_pid,g_base);
        if(result!=1)return result==OWN_LATER&&++*tries<OWN_TRIES ? 0 : -1;
        if(!install_menu())return -1;
    }
    struct option_binding options;
    if(!find_options(&options))return 0;
    if(game_stop())return -1;
    int ok=publish_menu(WITH_LE,&options);
    game_cont();
    if(!ok) {lg("Combined: QSSR extension of the internal ViceFX Settings table failed");return -1;}
    menu_begin();
    lg("Combined: Display > Upscaling, VICEFX and VICEFX TRAINER ready in one Settings table");
    notify("Settings ready: Display > Upscaling, VICEFX, VICEFX TRAINER.");
    return 1;
}
