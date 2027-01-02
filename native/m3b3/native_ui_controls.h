/* Included after menu_draw.h. Only the retained ViceFX controls are defined here. */
#pragma once
#include "native_ui_abi.h"
enum vfx_ui_kind { VX_ITEM,VX_FG_ON,VX_GENERATOR,VX_LIGHT,VX_TICK,VX_HOLD,VX_PICK,VX_REQUEST,VX_HOUR,VX_FREEZE };
struct vfx_ui_control {
    int kind, id, page, row, max, tab;
    const char *section,*label,*help;
};
/* Native binary switches use 0 OFF / 1 ON. ViceFX's two protection enums
 * use ON first; keep their persisted values and translate at the UI boundary. */
static inline uint32_t vfx_item_to_ui(int id,uint32_t value) {
    if(id==IT_UIMASK)return value==UIM_ON||value==UIM_SHOW;
    if(id==IT_GUARD)return value==GUARD_ON;
    return value;
}
static inline uint32_t vfx_item_from_ui(int id,uint32_t value) {
    if(id==IT_UIMASK)return value?UIM_ON:UIM_OFF;
    if(id==IT_GUARD)return value?GUARD_ON:GUARD_OFF;
    return value;
}
static inline const char *vfx_item_value_name(int id,uint32_t value) {
    const uint32_t backend=vfx_item_from_ui(id,value);
    return backend<(uint32_t)MD_IT[id].nvals?MD_IT[id].vals[backend]:nullptr;
}
static const vfx_ui_control vfx_ui_controls[]={
    {VX_FG_ON,IT_F4FG,0,0,1,0,"Frame generation","Frame generation","Enable ViceFX frame generation. Restart the game after changing this."},
    {VX_ITEM,IT_MODE,0,0,MD_IT[IT_MODE].nvals-1,0,"Frame generation","Framegen mode","Uses ViceFX's frame-rate and output pacing modes. Frame-rate patches apply next game start."},
    {VX_GENERATOR,IT_GEN,0,0,1,0,"Frame generation","Frame generator","0 MOTION; 1 FSR3 frame generation. This does not select an upscaler."},
    {VX_ITEM,IT_FGMULT,0,0,3,0,"Frame generation","Frame multiplier","0 Dynamic; 1 x2; 2 x3; 3 x4. Uses the existing ViceFX memory and timing limits."},
    {VX_ITEM,IT_HUD,0,0,MD_IT[IT_HUD].nvals-1,0,"Frame generation","HUD handling","ViceFX's HUD protection mode for generated frames."},
    {VX_ITEM,IT_UIMASK,0,0,1,0,"Frame generation","UI mask","Protect the game's user interface while generating frames."},
    {VX_ITEM,IT_SCENE,0,0,MD_IT[IT_SCENE].nvals-1,0,"Frame generation","Scene changes","ViceFX's scene-change and stale-frame handling."},
    {VX_ITEM,IT_GUARD,0,0,1,0,"Frame generation","Character guard","ViceFX's character-edge protection for generated frames."},
    {VX_LIGHT,0,0,0,1,0,"Lighting","WINDY NATURAL 1.0","Switch between the game's lighting and the unchanged Windy Natural table."},

    {VX_TICK,0,0,0,1,1,"Trainer","Enable Trainer","Enable ViceFX's script tick at the next game start. Cheats require Story Mode."},
};
/* The Trainer's original hold/pick/request definitions are appended by the
 * schema exporter and by the module through the same builder below. */
struct vfx_ui_all {
    vfx_ui_control rows[VFX_UI_MAX_ROWS];
    int count=0;
    void add(vfx_ui_control c) { if(count<(int)VFX_UI_MAX_ROWS) rows[count++]=c; }
    vfx_ui_all() {
        for (auto c:vfx_ui_controls) add(c);
        for(int page=MD_TRP;page<=MD_TRV;page++) {
            const char *section=page==MD_TRP?"Player":page==MD_TRW?"Weapons":"Vehicle";
            for(int row=0;row<TR_SUB_NROWS[page-MD_TRP];row++) {
                if(page==MD_TRP&&row==TR_P_WANTED)continue; // Never Wanted is the retained wanted-level cheat.
                const tr_rowdef *d=tr_rowdef_of(page,row);
                if(!d)continue;
                if(d->hold>=0)add({VX_HOLD,d->hold,page,row,TR_HOLD_NVALS[d->hold]-1,1,section,d->label,d->help});
                if(d->pick>=0)add({VX_PICK,d->pick,page,row,TR_PICK_N[d->pick]-1,1,section,d->label,"Select a value, then use the matching action row."});
                if(d->req>=0)add({VX_REQUEST,d->req,page,row,1,1,section,
                    d->req==TR_REQ_SPAWN?"Spawn selected vehicle":d->req==TR_REQ_WSET?"Give selected weapon set":d->label,
                    "Switch On to request this ViceFX action once. It returns to Off after the request."});
            }
        }
        add({VX_REQUEST,TR_REQ_WP,MD_TR,TR_R_WAYPOINT,1,1,"Travel","Go to waypoint","Request ViceFX's waypoint teleport once."});
        add({VX_PICK,TR_PICK_PLACE,MD_TR,TR_R_PLACE,TR_NPLACE-1,1,"Travel","Place","Select a ViceFX place, then use Go to selected place."});
        add({VX_REQUEST,TR_REQ_PLACE,MD_TR,TR_R_PLACE,1,1,"Travel","Go to selected place","Request the selected place teleport once."});
        add({VX_PICK,TR_PICK_SLOT,MD_TR,TR_R_SLOT,TR_NSLOTS-1,1,"Travel","Saved place slot","Choose one of ViceFX's four saved-place slots."});
        add({VX_REQUEST,TR_REQ_GOTO,MD_TR,TR_R_GOTO,1,1,"Travel","Go to saved place","Request the selected saved-place slot once."});
        add({VX_REQUEST,TR_REQ_SAVE,MD_TR,TR_R_SAVE,1,1,"Travel","Save current place","Save the current place to the selected ViceFX slot."});

    }
};
