ENTRY(qs_apply)
qs_allocate = 0x8ec6980;
qs_free = 0x8ec6990;
qs_is_pro = 0x8ec7540;
qs_canvas_width = 0xbf9fc78;
qs_canvas_height = 0xcc8fff0;
qs_selected = 0xb32ed08;
qs_provider = 0xb32ed18;
qs_taa = 0xb32f990;
qs_record = 0x61f5780;
qs_copy = 0x61fbe40;
qs_lod = 0xe2af0c8;
qs_lod_mode = 0xe2af0c4;
qs_default_scale = 0x9bda204;
qs_mask_slot = 0xb32fd36;
qs_continue_startup = 0x6e7f4e0;
qs_update_dimensions = 0x64143a0;
qs = 0xe6e3bf0;
SECTIONS { . = 0x8eca600;
        .text : { *(.entry) *(.text*) *(.rodata*) }
        /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) }
    }
qs_attempt = 0x8ecb114;
qs_snapshot = 0x8ecb3c8;
