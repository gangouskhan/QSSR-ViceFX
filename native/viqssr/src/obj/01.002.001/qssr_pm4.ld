ENTRY(qs_apply)
qs_allocate = 0x8f669a0;
qs_free = 0x8f669b0;
qs_is_pro = 0x8f67550;
qs_canvas_width = 0xc042d18;
qs_canvas_height = 0xcd74850;
qs_selected = 0xb3d2128;
qs_provider = 0xb3d2138;
qs_taa = 0xb3d2db0;
qs_record = 0x62e6c60;
qs_copy = 0x62ed320;
qs_lod = 0xe392a48;
qs_lod_mode = 0xe392a44;
qs_default_scale = 0x9c7b9ec;
qs_mask_slot = 0xb3d3156;
qs_continue_startup = 0x6f65660;
qs_update_dimensions = 0x64fe0a0;
qs = 0xe7c7bf0;
SECTIONS { . = 0x8f6a600;
        .text : { *(.entry) *(.text*) *(.rodata*) }
        /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) }
    }
qs_attempt = 0x8f6b114;
qs_snapshot = 0x8f6b3c8;
