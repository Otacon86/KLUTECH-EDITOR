; ============================================================================
; Projekt:  KLUTECH EDITOR v0.2701 (KHEDIT.COM)
; Datei:    ui.asm
; Autor:    Otacon86
; Lizenz:   Open Source / Freeware (MIT License)
; Zweck:    Reiner 16-Bit x86-Assembler fuer Open Watcom Assembler (wasm).
; ============================================================================

.8086
.model tiny

PUBLIC _ui_video_seg
PUBLIC _ui_is_mono
PUBLIC _ui_has_mouse

PUBLIC _ui_init
PUBLIC _ui_shutdown
PUBLIC _ui_mouse_show
PUBLIC _ui_mouse_hide
PUBLIC _ui_set_cursor
PUBLIC _ui_cursor_visible
PUBLIC _ui_clear_screen
PUBLIC _ui_put_char
PUBLIC _ui_put_str
PUBLIC _ui_fill_rect
PUBLIC _ui_draw_box
PUBLIC _ui_draw_frame
PUBLIC _ui_poll_event

.data

_ui_video_seg       dw 0B800h
_ui_is_mono         db 0
_ui_has_mouse       db 0

orig_video_mode     db 03h
active_page         db 00h
orig_cursor_shape   dw 0607h
orig_cursor_pos     dw 0000h
prev_mouse_btn      db 0
mouse_hidden_depth  db 0

str_menu_0          db 'Datei', 0
str_menu_1          db 'Bearbeiten', 0
str_menu_2          db 'Suchen', 0
str_menu_3          db 'Optionen', 0

menu_labels         dw OFFSET str_menu_0, OFFSET str_menu_1, OFFSET str_menu_2, OFFSET str_menu_3
menu_cols           db 2, 10, 23, 33

box_single          db 0DAh, 0C4h, 0BFh, 0B3h, 0C0h, 0D9h
box_double          db 0C9h, 0CDh, 0BBh, 0BAh, 0C8h, 0BCh

.code

calc_vram_offset PROC NEAR
    push cx
    mov  cx, ax
    shl  ax, 1
    shl  ax, 1
    shl  ax, 1
    shl  ax, 1
    shl  cx, 1
    shl  cx, 1
    shl  cx, 1
    shl  cx, 1
    shl  cx, 1
    shl  cx, 1
    add  ax, cx
    add  ax, bx
    shl  ax, 1
    mov  di, ax
    pop  cx
    ret
calc_vram_offset ENDP

mouse_hide_safe PROC NEAR
    cmp  BYTE PTR [_ui_has_mouse], 0
    je   mhs_done
    cmp  BYTE PTR [mouse_hidden_depth], 0
    jne  mhs_inc
    push ax
    mov  ax, 0002h
    int  33h
    pop  ax
mhs_inc:
    inc  BYTE PTR [mouse_hidden_depth]
mhs_done:
    ret
mouse_hide_safe ENDP

mouse_show_safe PROC NEAR
    cmp  BYTE PTR [_ui_has_mouse], 0
    je   mss_done
    cmp  BYTE PTR [mouse_hidden_depth], 0
    je   mss_done
    dec  BYTE PTR [mouse_hidden_depth]
    jnz  mss_done
    push ax
    mov  ax, 0001h
    int  33h
    pop  ax
mss_done:
    ret
mouse_show_safe ENDP

_ui_init PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push cx
    push dx
    push di
    push es

    mov  ah, 0Fh
    int  10h
    mov  [orig_video_mode], al
    mov  [active_page], bh

    mov  ah, 03h
    int  10h
    mov  [orig_cursor_shape], cx
    mov  [orig_cursor_pos], dx

    cmp  BYTE PTR [orig_video_mode], 07h
    jne  init_color_mode

    mov  BYTE PTR [_ui_is_mono], 1
    mov  WORD PTR [_ui_video_seg], 0B000h
    jmp  init_blink

init_color_mode:
    mov  BYTE PTR [_ui_is_mono], 0
    mov  WORD PTR [_ui_video_seg], 0B800h
    cmp  BYTE PTR [orig_video_mode], 03h
    je   init_blink
    mov  ax, 0003h
    int  10h
    mov  BYTE PTR [active_page], 00h

init_blink:
    mov  ax, 1003h
    xor  bx, bx
    int  10h

    mov  BYTE PTR [_ui_has_mouse], 0
    mov  BYTE PTR [prev_mouse_btn], 0
    mov  BYTE PTR [mouse_hidden_depth], 0

    xor  ax, ax
    mov  es, ax
    mov  di, 00CCh
    mov  bx, es:[di]
    mov  ax, es:[di+2]
    mov  cx, ax
    or   cx, bx
    jz   init_no_mouse

    mov  es, ax
    cmp  BYTE PTR es:[bx], 0CFh
    je   init_no_mouse

    xor  ax, ax
    int  33h
    cmp  ax, 0FFFFh
    jne  init_no_mouse

    mov  BYTE PTR [_ui_has_mouse], 1
    mov  ax, 0001h
    int  33h

init_no_mouse:
    xor  ax, ax
    pop  es
    pop  di
    pop  dx
    pop  cx
    pop  bx
    pop  bp
    ret
_ui_init ENDP

_ui_shutdown PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push cx
    push dx

    cmp  BYTE PTR [_ui_has_mouse], 0
    je   shut_clear
    mov  ax, 0002h
    int  33h
    mov  BYTE PTR [_ui_has_mouse], 0

shut_clear:
    mov  ax, 0007h
    push ax
    call _ui_clear_screen
    add  sp, 2

    mov  ah, 01h
    mov  cx, [orig_cursor_shape]
    int  10h

    mov  ah, 02h
    mov  bh, [active_page]
    xor  dx, dx
    int  10h

    pop  dx
    pop  cx
    pop  bx
    pop  bp
    ret
_ui_shutdown ENDP

_ui_mouse_show PROC NEAR
    cmp  BYTE PTR [_ui_has_mouse], 0
    je   ms_done
    mov  ax, 0001h
    int  33h
ms_done:
    ret
_ui_mouse_show ENDP

_ui_mouse_hide PROC NEAR
    cmp  BYTE PTR [_ui_has_mouse], 0
    je   mh_done
    mov  ax, 0002h
    int  33h
mh_done:
    ret
_ui_mouse_hide ENDP

_ui_set_cursor PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push dx

    mov  dl, [bp+4]
    mov  dh, [bp+6]
    mov  bh, [active_page]
    mov  ah, 02h
    int  10h

    pop  dx
    pop  bx
    pop  bp
    ret
_ui_set_cursor ENDP

_ui_cursor_visible PROC NEAR
    push bp
    mov  bp, sp
    push cx

    mov  ax, [bp+4]
    cmp  ax, 0
    je   cv_hide
    cmp  ax, 2
    je   cv_block
    mov  cx, [orig_cursor_shape]
    jmp  cv_apply
cv_block:
    mov  cx, 0007h
    jmp  cv_apply
cv_hide:
    mov  cx, 2000h
cv_apply:
    mov  ah, 01h
    int  10h

    pop  cx
    pop  bp
    ret
_ui_cursor_visible ENDP

_ui_clear_screen PROC NEAR
    push bp
    mov  bp, sp
    push cx
    push di
    push es

    call mouse_hide_safe

    mov  es, [_ui_video_seg]
    xor  di, di
    mov  al, ' '
    mov  ah, [bp+4]
    mov  cx, 2000
    cld
    rep  stosw

    call mouse_show_safe

    pop  es
    pop  di
    pop  cx
    pop  bp
    ret
_ui_clear_screen ENDP

_ui_put_char PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push di
    push es

    mov  bx, [bp+4]
    mov  ax, [bp+6]
    cmp  bx, 80
    jae  pc_done
    cmp  ax, 25
    jae  pc_done

    call calc_vram_offset
    mov  es, [_ui_video_seg]
    mov  al, [bp+8]
    mov  ah, [bp+10]
    mov  es:[di], ax

pc_done:
    pop  es
    pop  di
    pop  bx
    pop  bp
    ret
_ui_put_char ENDP

_ui_put_str PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push cx
    push si
    push di
    push es

    mov  bx, [bp+4]
    mov  ax, [bp+6]
    cmp  bx, 80
    jae  ps_done
    cmp  ax, 25
    jae  ps_done

    mov  si, [bp+8]
    test si, si
    jz   ps_done

    call mouse_hide_safe

    call calc_vram_offset
    mov  es, [_ui_video_seg]
    mov  ah, [bp+10]
    mov  cx, 80
    sub  cx, bx
    cld

ps_loop:
    lodsb
    test al, al
    jz   ps_finish
    stosw
    loop ps_loop

ps_finish:
    call mouse_show_safe

ps_done:
    pop  es
    pop  di
    pop  si
    pop  cx
    pop  bx
    pop  bp
    ret
_ui_put_str ENDP

_ui_fill_rect PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push cx
    push dx
    push di
    push es

    cmp  WORD PTR [bp+8], 0
    jle  fr_done
    cmp  WORD PTR [bp+10], 0
    jle  fr_done

    call mouse_hide_safe

    mov  es, [_ui_video_seg]
    mov  dx, [bp+6]
    mov  cx, [bp+10]
    cld

fr_row_loop:
    cmp  dx, 25
    jae  fr_end
    push cx
    mov  ax, dx
    mov  bx, [bp+4]
    call calc_vram_offset
    mov  cx, [bp+8]
    mov  al, [bp+12]
    mov  ah, [bp+14]
    rep  stosw
    pop  cx
    inc  dx
    loop fr_row_loop

fr_end:
    call mouse_show_safe

fr_done:
    pop  es
    pop  di
    pop  dx
    pop  cx
    pop  bx
    pop  bp
    ret
_ui_fill_rect ENDP

_ui_draw_box PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push cx
    push dx
    push si
    push di
    push es

    mov  ax, [bp+8]
    cmp  ax, 2
    jl   db_done
    mov  ax, [bp+10]
    cmp  ax, 2
    jl   db_done

    call mouse_hide_safe

    mov  si, OFFSET box_single
    cmp  WORD PTR [bp+14], 0
    je   db_charset_ok
    mov  si, OFFSET box_double

db_charset_ok:
    mov  es, [_ui_video_seg]
    cld

    mov  ax, [bp+6]
    mov  bx, [bp+4]
    call calc_vram_offset
    mov  ah, [bp+12]
    mov  al, [si]
    stosw
    mov  cx, [bp+8]
    sub  cx, 2
    mov  al, [si+1]
    rep  stosw
    mov  al, [si+2]
    stosw

    mov  cx, [bp+10]
    sub  cx, 2
    jz   db_bottom_row
    mov  dx, [bp+6]
    inc  dx

db_mid_loop:
    push cx
    mov  ax, dx
    mov  bx, [bp+4]
    call calc_vram_offset
    mov  ah, [bp+12]
    mov  al, [si+3]
    stosw
    mov  cx, [bp+8]
    sub  cx, 2
    mov  al, ' '
    rep  stosw
    mov  al, [si+3]
    stosw
    pop  cx
    inc  dx
    loop db_mid_loop

db_bottom_row:
    mov  ax, [bp+6]
    add  ax, [bp+10]
    dec  ax
    mov  bx, [bp+4]
    call calc_vram_offset
    mov  ah, [bp+12]
    mov  al, [si+4]
    stosw
    mov  cx, [bp+8]
    sub  cx, 2
    mov  al, [si+1]
    rep  stosw
    mov  al, [si+5]
    stosw

    cmp  WORD PTR [bp+16], 0
    je   db_finish

    mov  bx, [bp+4]
    add  bx, [bp+8]
    cmp  bx, 80
    jae  db_bottom_shadow

    mov  dx, [bp+6]
    inc  dx
    mov  cx, [bp+10]
db_rshadow_loop:
    cmp  dx, 25
    jae  db_bottom_shadow
    mov  ax, dx
    call calc_vram_offset
    mov  BYTE PTR es:[di+1], 08h
    inc  dx
    loop db_rshadow_loop

db_bottom_shadow:
    mov  ax, [bp+6]
    add  ax, [bp+10]
    cmp  ax, 25
    jae  db_finish

    mov  bx, [bp+4]
    add  bx, 2
    cmp  bx, 80
    jae  db_finish

    call calc_vram_offset
    mov  cx, [bp+8]
    dec  cx
db_bshadow_loop:
    cmp  bx, 80
    jae  db_finish
    mov  BYTE PTR es:[di+1], 08h
    add  di, 2
    inc  bx
    loop db_bshadow_loop

db_finish:
    call mouse_show_safe

db_done:
    pop  es
    pop  di
    pop  si
    pop  dx
    pop  cx
    pop  bx
    pop  bp
    ret
_ui_draw_box ENDP

_ui_draw_frame PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push cx
    push dx
    push si
    push di
    push es

    call mouse_hide_safe

    mov  es, [_ui_video_seg]

    xor  di, di
    mov  al, ' '
    mov  ah, 70h
    mov  cx, 80
    cld
    rep  stosw

    xor  bx, bx
df_menu_loop:
    cmp  bx, 4
    jae  df_workspace

    mov  si, bx
    mov  al, menu_cols[si]
    xor  ah, ah
    mov  dx, ax

    shl  si, 1
    mov  si, menu_labels[si]

    mov  cx, 7074h
    cmp  WORD PTR [bp+10], bx
    jne  df_menu_colors_ok
    mov  cx, 0F0Eh

df_menu_colors_ok:
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_draw_item
    mov  cx, 7070h
    cmp  WORD PTR [bp+10], bx
    jne  df_draw_item
    mov  cx, 070Fh

df_draw_item:
    mov  di, dx
    dec  di
    shl  di, 1
    mov  al, ' '
    mov  ah, ch
    stosw

    lodsb
    mov  ah, cl
    stosw

df_menu_char_loop:
    lodsb
    test al, al
    jz   df_menu_trail
    mov  ah, ch
    stosw
    jmp  df_menu_char_loop

df_menu_trail:
    mov  al, ' '
    mov  ah, ch
    stosw

    inc  bx
    jmp  df_menu_loop

df_workspace:
    mov  ax, 001Bh
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_frame_attr_ok
    mov  ax, 0007h
df_frame_attr_ok:
    xor  cx, cx
    push cx
    mov  cx, 1
    push cx
    push ax
    mov  cx, 23
    push cx
    mov  cx, 80
    push cx
    mov  cx, 1
    push cx
    xor  cx, cx
    push cx
    call _ui_draw_box
    add  sp, 14

    mov  si, [bp+4]
    test si, si
    jz   df_scrollbars

    xor  cx, cx
    push si
df_title_len:
    lodsb
    test al, al
    jz   df_title_len_done
    inc  cx
    jmp  df_title_len
df_title_len_done:
    pop  si

    mov  ax, 78
    sub  ax, cx
    shr  ax, 1
    mov  bx, ax
    mov  ax, 1
    call calc_vram_offset

    mov  ah, 71h
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_title_attr_ok
    mov  ah, 70h
df_title_attr_ok:
    mov  al, ' '
    stosw
df_title_loop:
    lodsb
    test al, al
    jz   df_title_end
    stosw
    jmp  df_title_loop
df_title_end:
    mov  al, ' '
    stosw

df_scrollbars:
    mov  ax, 2
    mov  bx, 79
    call calc_vram_offset
    mov  ah, 31h
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_sb_up
    mov  ah, 70h
df_sb_up:
    mov  al, 18h
    mov  es:[di], ax

    mov  dx, 3
df_vsb_loop:
    mov  ax, dx
    mov  bx, 79
    call calc_vram_offset
    mov  ah, 31h
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_vsb_char
    mov  ah, 70h
df_vsb_char:
    mov  al, 0B0h
    cmp  dx, 3
    jne  df_vsb_put
    mov  al, 0DBh
df_vsb_put:
    mov  es:[di], ax
    inc  dx
    cmp  dx, 22
    jl   df_vsb_loop

    mov  ax, 22
    mov  bx, 79
    call calc_vram_offset
    mov  ah, 31h
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_sb_dn
    mov  ah, 70h
df_sb_dn:
    mov  al, 1Fh
    mov  es:[di], ax

    mov  ax, 23
    mov  bx, 1
    call calc_vram_offset
    mov  ah, 31h
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_hsb_go
    mov  ah, 70h
df_hsb_go:
    mov  al, 11h
    stosw
    mov  al, 0DBh
    stosw
    stosw
    mov  al, 0B0h
    mov  cx, 74
    rep  stosw
    mov  al, 10h
    stosw

    mov  ax, 24
    xor  bx, bx
    call calc_vram_offset
    mov  al, ' '
    mov  ah, 30h
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_st_fill
    mov  ah, 70h
df_st_fill:
    mov  cx, 80
    rep  stosw

    mov  si, [bp+6]
    test si, si
    jz   df_st_right
    mov  ax, 0030h
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_st_l_call
    mov  ax, 0070h
df_st_l_call:
    push ax
    push si
    mov  ax, 24
    push ax
    mov  ax, 1
    push ax
    call _ui_put_str
    add  sp, 8

df_st_right:
    mov  si, [bp+8]
    test si, si
    jz   df_done
    xor  cx, cx
    push si
df_sr_len:
    lodsb
    test al, al
    jz   df_sr_len_done
    inc  cx
    jmp  df_sr_len
df_sr_len_done:
    pop  si
    mov  bx, 79
    sub  bx, cx
    cmp  bx, 40
    jge  df_sr_draw
    mov  bx, 40
df_sr_draw:
    mov  ax, 0030h
    cmp  BYTE PTR [_ui_is_mono], 0
    je   df_st_r_call
    mov  ax, 0070h
df_st_r_call:
    push ax
    push si
    mov  ax, 24
    push ax
    push bx
    call _ui_put_str
    add  sp, 8

df_done:
    call mouse_show_safe

    pop  es
    pop  di
    pop  si
    pop  dx
    pop  cx
    pop  bx
    pop  bp
    ret
_ui_draw_frame ENDP

_ui_poll_event PROC NEAR
    push bp
    mov  bp, sp
    push bx
    push cx
    push dx
    push di

    mov  di, [bp+4]

    mov  WORD PTR [di+0], 0
    mov  WORD PTR [di+2], 0
    mov  WORD PTR [di+4], 0
    mov  WORD PTR [di+6], 0

    mov  ah, 01h
    int  16h
    jz   pe_check_mouse

    xor  ah, ah
    int  16h
    mov  BYTE PTR [di+0], 1
    mov  [di+1], al
    mov  [di+2], ah

    mov  ah, 02h
    int  16h
    mov  [di+3], al

    mov  ax, 1
    jmp  pe_done

pe_check_mouse:
    cmp  BYTE PTR [_ui_has_mouse], 0
    je   pe_idle

    mov  ax, 0003h
    int  33h

    shr  cx, 1
    shr  cx, 1
    shr  cx, 1
    shr  dx, 1
    shr  dx, 1
    shr  dx, 1
    mov  [di+4], cl
    mov  [di+5], dl
    mov  [di+6], bl

    mov  al, [prev_mouse_btn]
    cmp  bl, al
    je   pe_idle

    mov  [prev_mouse_btn], bl
    test bl, 03h
    jz   pe_mouse_up
    mov  BYTE PTR [di+0], 2
    mov  ax, 2
    jmp  pe_done

pe_mouse_up:
    mov  BYTE PTR [di+0], 3
    mov  ax, 3
    jmp  pe_done

pe_idle:
    int  28h
    xor  ax, ax

pe_done:
    pop  di
    pop  dx
    pop  cx
    pop  bx
    pop  bp
    ret
_ui_poll_event ENDP

END