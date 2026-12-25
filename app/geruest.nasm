; SPDX-License-Identifier: Apache-2.0
; Copyright 2026 Johannes Möller, Syhra
;
; Wuerfelglueck fuer GeoWorks 1.* (Ensemble 1.2 / GeoWorks 1.28), 8086
; geruest.nasm - die Verbindung zwischen GEOS und dem Spiel in C
;
; Hier stehen
;  * die Methoden des Prozesses und des Vis-Objekts (Fenster auf und zu,
;    Zeichnen, Maus, Tasten, Menues); sie rufen die Funktionen Game... in
;    wuerfel.c auf
;  * der Tick, der das Spiel am Laufen haelt
;  * der Info-Dialog
;  * die Funktionen K... aus geos.h: Kernelaufrufe fuer das C-Programm
;  * die Hilfsfunktionen des Compilers fuer 32-Bit-Zahlen
;
; Code und Daten liegen in einem Segment, das GEOS als Code-Ressource laedt:
; CS = DS im C-Programm. In den Methoden zeigt DS dagegen auf die
; Prozessdaten von GEOS (V_...). CCALL schaltet um.
;
; Geruest (Info-Dialog, Tick, Methoden) aus Kullerbunt 1.1.
bits 16
cpu 8086
segment _TEXT  public align=1 class=CODE use16
segment CONST  public align=2 class=DATA use16
segment CONST2 public align=2 class=DATA use16
segment _DATA  public align=2 class=DATA use16
segment _BSS   public align=2 class=BSS use16
group DGROUP _TEXT CONST CONST2 _DATA _BSS

; Fuer tools/pack_geo.py: KCALL = Fernaufruf des Kernels ueber seine Nummer.
; Jede Stelle kommt in die Tabelle GEORELOC, jede Methode des Prozesses in
; die Tabelle GEOMETHO.
segment CONST
 db 'GEORELOC'
 dw (rel_end-rel_start)/2
rel_start:
segment _TEXT
%macro KCALL 1
%%c: db 0x9a
 dw %1,0
segment CONST
 dw %%c+1
segment _TEXT
%endmacro
; CCALL name [, Bytes Parameter]: C-Funktion mit DS = ES = CS aufrufen. Die
; Parameter liegen schon auf dem Stapel, der letzte zuerst; vorher hat CSAVE
; die Segmente gerettet. Ergebnis in AX.
%macro CSAVE 0
 push ds
 push es
%endmacro
%macro CCALL 1-2 0
 extern %1
 push cs
 pop ds
 push cs
 pop es
 cld
 call %1
 %if %2
 add sp,%2
 %endif
 pop es
 pop ds
%endmacro

%define PROCESS_CLASS 0x40
%define BLKSIZE 40006               ; CANVAS_MAX + BM_HEAD in wgmal.c

; Prozessdaten, wie in der SDK-Vorlage / Sokoban
%define V_WIN     0xAE
%define V_ODS     0xC0
%define V_OSI     0xC2
%define VIS_CLASS 0x100
%define V_FW   0xC4
%define V_FH   0xC6
%define V_WTAB 0xC8
%define V_INFO 0xCA
%define UI_RES   3
%define D_PRIM   0x24               ; Hauptfenster (GenPrimary)
%define D_DLG    0xac               ; Info-Dialog
%define FONT_BERK 0x0202
%define C_DLG    7
%define VIS_RES   11
%define VIS_CHUNK 0x22
%define MSG_TICK  0x0c30

%macro VIS_ENTER 0
 mov [es:V_ODS],ds
 mov [es:V_OSI],si
 push es
 pop ds
 mov [cs:dgr],es
%endmacro

; Der Linker verlangt einen Anfang; GEOS benutzt ihn nicht
..start:
 retf

; Methoden des Prozesses, Reihenfolge und Zahl wie in tools/geruest.geo
segment _DATA
 db 'GEOMETHO'
 dw 10
 dw 0x0a01,app_open, 0x0a03,app_close, 0x0004,meta_attach
 dw 0x0057,view_closed, 0x0049,info_exposed, 0x007b,info_kbd
 dw 0x0c03,info_menu, 0x0c04,info_ok, MSG_TICK,tick, 0x0005,meta_detach
; Methoden des Vis-Objekts: erst alle Nachrichten, dann alle Adressen
 db 'G1VISCLS'
 dw 17
 dw 0x2071,0x0049,0x007b,0x00c3,0x0057,0x007a,0x00c4,0x00cb
 dw 0x0c20,0x0c21,0x0c22,0x0c23
 dw 0x0c10,0x0c11,0x0c12,0x0c13,0x0c14
 dw vis_draw,vis_exposed,vis_kbd_char,vis_start_select,vis_closed
 dw vis_ptr,vis_end_select,vis_drag_select
 dw m_new,m_roll,m_best,m_full
 dw m_sound,m_hints,m_quick,m_look,m_clear
segment _TEXT

app_open:
 push es
 pop ds
 mov word [V_WIN],0
 mov di,PROCESS_CLASS
 KCALL 489                       ; ObjCallSuperNoLock
 retf

; Programmende: erst den Tick anhalten, bevor das Fenster verschwindet. Ein
; Tick, der dabei noch zeichnet, endet in "bad handle passed to system".
meta_detach:
 mov word [es:V_WIN],0
 cmp byte [cs:inited],0
 je .super
 push ax
 push bx
 push cx
 push dx
 push si
 push bp
 CSAVE
 CCALL _GameExit
 pop bp
 pop si
 pop dx
 pop cx
 pop bx
 pop ax
.super:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

app_close:
 mov word [es:V_WIN],0
 xor cx,cx
 retf

meta_attach:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

view_closed:
 cmp word [V_INFO],0
 je .main
 mov word [V_INFO],0
 jmp .super
.main:
 mov word [V_WIN],0
.super:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

; ---------------------------------------------------------------- Info-Dialog
; Unveraendert aus Kullerbunt 1.1 (BeispielApp 2.4).
info_menu:
 mov word [V_INFO],1
 mov ax,0x4197                    ; MSG_GEN_INTERACTION_INITIATE
 mov si,D_DLG
 call info_ui_call
 retf

info_ok:
 retf

info_kbd:
 test dl,0x81
 jnz .pass
 cmp cl,0x1b                      ; ESC
 jne .pass
 cmp word [V_INFO],1
 jne .pass
 mov ax,0x419a                    ; MSG_GEN_INTERACTION_DISMISS
 mov si,D_DLG
 call info_ui_call
 retf
.pass:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

info_ui_call:
 push bx
 push di
 push ax
 mov bx,UI_RES
 KCALL 150                        ; GeodeGetResourceHandle
 pop ax
 mov di,0x80c0
 KCALL 169                        ; ObjMessage (call)
 pop di
 pop bx
 ret

info_exposed:
 mov di,cx
 KCALL 211                        ; GrCreateState
 KCALL 446                        ; GrBeginUpdate
 call info_bounds
 call info_paint
 KCALL 447                        ; GrEndUpdate
 KCALL 212                        ; GrDestroyState
 retf

info_bounds:
 push di
 KCALL 440                        ; GrGetWinBounds
 pop di
 push ax
 push bx
 push cx
 push dx
 mov si,ax
 or si,bx
 jz .not
 mov dx,ax
 xor cx,cx
 xor ax,ax
 push di
 KCALL 310                        ; GrApplyTranslation
 pop di
.not:
 pop dx
 pop cx
 pop bx
 pop ax
 sub cx,ax
 sub dx,bx
 inc cx
 inc dx
 mov [V_FW],cx
 mov [V_FH],dx
 ret

info_paint:
 mov al,C_DLG
 push di
 xor ah,ah
 KCALL 355                        ; GrSetAreaColor
 pop di
 xor ax,ax
 xor bx,bx
 mov cx,[V_FW]
 mov dx,[V_FH]
 push di
 KCALL 336                        ; GrFillRect
 pop di
 mov al,0
 push di
 xor ah,ah
 KCALL 359                        ; GrSetTextColor
 pop di
 mov si,info_tab
.l:
 mov al,[cs:si]
 or al,al
 jz .d
 mov bx,[cs:si+1]
 add si,3
 cmp al,1
 je .logo
 xor ah,ah
 push si
 push bx
 call info_font
 pop bx
 pop si
 call info_center
.skip:
 mov al,[cs:si]
 inc si
 or al,al
 jnz .skip
 jmp .l
.logo:
 push si
 mov ax,[V_FW]
 sub ax,72
 sar ax,1
 push di
 push ds
 push cs
 pop ds
 mov si,logo_bmp
 xor dx,dx
 xor cx,cx
 KCALL 326                        ; GrDrawBitmap
 pop ds
 pop di
 pop si
 jmp .l
.d:
 ret

info_font:
 push di
 mov bx,_bw10
 cmp ax,12
 jb .t
 mov bx,_bw12
.t:
 mov [V_WTAB],bx
 mov dx,ax
 mov cx,FONT_BERK
 xor ah,ah
 KCALL 366                        ; GrSetFont
 pop di
 push di
 xor al,al
 mov ah,0xff
 KCALL 362                        ; GrSetTextStyle
 pop di
 ret

info_center:
 push bx
 xor dx,dx
 push si
.w:
 mov al,[cs:si]
 or al,al
 jz .e
 inc si
 sub al,0x20
 jb .w
 xor ah,ah
 mov bx,ax
 add bx,[V_WTAB]
 mov al,[cs:bx]
 add dx,ax
 jmp .w
.e:
 pop si
 pop bx
 mov ax,[V_FW]
 sub ax,dx
 sar ax,1
 jns .x
 xor ax,ax
.x:
 push di
 push si
 push ds
 push cs
 pop ds
 xor cx,cx
 KCALL 330                        ; GrDrawText
 pop ds
 pop si
 pop di
 ret

segment _DATA
; Groesse, y, Text (GEOS-Zeichen: 0x8A ae, 0x9A oe, 0x9F ue, 0xA7 sz)
%macro INFO 3+
 db %1
 dw %2
 db %3,0
%endmacro
info_tab:
 INFO 12,6,'W',0x9F,'rfelgl',0x9F,'ck'
 INFO 12,24,'Version 1.1'
 db 1
 dw 46
 INFO 10,126,'F',0x9F,'nf W',0x9F,'rfel, drei W',0x9F,'rfe, ein Block:'
 INFO 10,140,'f',0x9F,'r einen bis vier Spieler'
 INFO 10,154,'Eigener Code in C und Assembler'
 INFO 10,168,'f',0x9F,'r GeoWorks 1.*'
 INFO 12,190,'2026 ',0xA9,' by M',0x9A,'llerjaner'
 INFO 12,208,'Johannes M',0x9A,'ller, Syhra'
 INFO 10,228,'Apache-Lizenz 2.0'
 INFO 10,242,'Build: 20261225-WUGL2'
 db 0
segment _TEXT

; ---------------------------------------------------------------- Menues
; Die Nummern MENU_... stehen in wuerfel.c. Gezeichnet wird beim naechsten Tick.
%macro MENU 2
%1:
 mov bx,%2
 jmp menu
%endmacro
 MENU m_new,0
 MENU m_roll,1
 MENU m_best,2
 MENU m_full,3
 MENU m_sound,4
 MENU m_hints,5
 MENU m_quick,6
 MENU m_look,7
 MENU m_clear,8
menu:
 VIS_ENTER
 cmp byte [cs:inited],0
 je vis_ret
 push bp
 CSAVE
 push bx
 CCALL _GameMenu,2
 pop bp
 jmp vis_ret

; ---------------------------------------------------------------- Vis-Objekt
; Das Fenster soll (neu) gezeichnet werden; BP = GState. Beim ersten Mal
; beginnt hier auch das Spiel.
vis_draw:
 VIS_ENTER
 mov word [V_WIN],1
 mov di,bp
 push bp
 cmp byte [cs:inited],0
 jne .paint
 push di
 mov ax,BLKSIZE
 mov cx,0xc000
 KCALL 0                         ; MemAlloc, gesperrt und mit Nullen
 pop di
 jc .nomem
 push di
 CSAVE
 push ax
 CCALL _GameInit,2
 mov byte [cs:inited],1
 pop di
.paint:
 call win_bounds
 CSAVE
 push word [cs:vh]
 push word [cs:vw]
 CCALL _GameDraw,4
 cmp byte [cs:running],0
 jne .r
 mov byte [cs:running],1
 call post_tick
.r:
 pop bp
 jmp vis_ret
.nomem:                                 ; kein Speicher: leere graue Flaeche
 push di
 mov ax,8
 KCALL 355                       ; GrSetAreaColor
 pop di
 xor ax,ax
 xor bx,bx
 mov cx,4000
 mov dx,3000
 KCALL 336                       ; GrFillRect
 jmp .r

vis_exposed:
 VIS_ENTER
 mov word [V_WIN],1
 mov ax,0x0049
 jmp vis_super

; Fenster zu oder Symbol: der Tick muss anhalten (Zeichnen ohne Fenster ist
; ein schwerer Fehler) und der Lautsprecher schweigen.
vis_closed:
 VIS_ENTER
 mov word [V_WIN],0
 push cx
 push dx
 push bp
 CSAVE
 CCALL _GameHide
 pop bp
 pop dx
 pop cx
 mov ax,0x0057
 jmp vis_super

vis_ret:
 mov si,[V_OSI]
 mov ds,[V_ODS]
 retf

vis_super:
 push ds
 pop es
 mov si,[V_OSI]
 mov ds,[V_ODS]
 mov di,VIS_CLASS
 KCALL 489
 retf

; Taste: CX = Zeichen (CH = FFh: Steuertaste), DL Bit 0 = losgelassen,
; Bit 2 = erster Druck, Bit 7 = Umschalttaste u. ae. selbst; DH = gehaltene
; Alt- und Strg-Tasten (obere vier Bits)
vis_kbd_char:
 VIS_ENTER
 cmp byte [cs:inited],0
 je .pass
 test dl,0x81
 jnz .pass
 test dh,0xf0
 jnz .pass
 mov ax,cx
 cmp ah,0xff
 je .ctrl
 xor ah,ah
 cmp al,0x20                     ; Eingabe, Tab ... auch ohne FFh
 jae .key
 mov ah,0xff
.ctrl:
 cmp al,0x88                     ; Rueckschritt und Tab gibt es auch so
 je .low
 cmp al,0x89
 jne .key
.low:
 and al,0x7f
.key:
 push cx
 push dx
 push bp
 xor bx,bx
 test dl,4
 jnz .first
 inc bx
.first:
 CSAVE
 push bx
 push ax
 CCALL _GameKey,4
 pop bp
 pop dx
 pop cx
 or ax,ax
 jz .pass
 mov ax,0x8000
 jmp vis_ret
.pass:
 mov ax,0x007b
 jmp vis_super

; Linke Maustaste gedrueckt: CX, DX = Stelle im Fenster
vis_start_select:
 VIS_ENTER
 cmp byte [cs:inited],0
 je .r
 push bp
 CSAVE
 push dx
 push cx
 CCALL _GameClick,4
 pop bp
.r:
 mov ax,0x8000
 jmp vis_ret

vis_end_select:
 VIS_ENTER
 cmp byte [cs:inited],0
 je .r
 push bp
 CSAVE
 push dx
 push cx
 CCALL _GameRelease,4
 pop bp
.r:
 mov ax,0x8000
 jmp vis_ret

vis_drag_select:
 VIS_ENTER
 mov ax,0x8000
 jmp vis_ret

; Maus bewegt: BP = Tasten
vis_ptr:
 VIS_ENTER
 cmp byte [cs:inited],0
 je .s
 push cx
 push dx
 push bp
 mov ax,bp
 and ax,0x803c
 CSAVE
 push ax
 push dx
 push cx
 CCALL _GamePtr,6
 pop bp
 pop dx
 pop cx
.s:
 mov ax,0x007a
 jmp vis_super

; ---------------------------------------------------------------- Tick
; Die Nachricht wird erst am Ende neu abgeschickt; so staut sich auf langsamen
; Rechnern nichts.
post_tick:
 KCALL 149                       ; GeodeGetProcessHandle -> BX
 mov ax,MSG_TICK
 xor cx,cx
 xor si,si
 xor dx,dx
 xor bp,bp
 mov di,0x4000                   ; MF_FORCE_QUEUE
 KCALL 169                       ; ObjMessage
 ret

tick:
 push es
 pop ds
 mov [cs:dgr],es
 cmp word [V_WIN],0
 jne .on
 mov byte [cs:running],0         ; Fenster weg: anhalten
 CSAVE
 CCALL _GameHide
 retf
.on:
 CSAVE
 CCALL _GameStep
 or ax,ax
 jz .sleep
 call gs_begin
 jc .sleep
 CSAVE
 push word [cs:vh]
 push word [cs:vw]
 CCALL _GamePaint,4
 call gs_end
.sleep:
 CSAVE
 CCALL _GameSleep
 KCALL 184                       ; TimerSleep
 call post_tick
 retf

; GState ausserhalb von MSG_VIS_DRAW; CF = 1: kein Fenster
gs_begin:
 mov ax,[V_ODS]
 mov [cs:sv_ods],ax
 mov ax,[V_OSI]
 mov [cs:sv_osi],ax
 mov bx,VIS_RES
 KCALL 150                       ; GeodeGetResourceHandle
 mov si,VIS_CHUNK
 mov ax,0x2063                   ; MSG_VIS_VUP_CREATE_GSTATE
 mov di,0x8080
 KCALL 169                       ; ObjMessage
 mov di,bp
 or di,di
 jz .no
 call win_bounds
 clc
 ret
.no:
 call gs_restore
 stc
 ret

gs_end:
 mov di,[cs:gstate]
 KCALL 212                       ; GrDestroyState
gs_restore:
 mov ax,[cs:sv_ods]
 mov [V_ODS],ax
 mov ax,[cs:sv_osi]
 mov [V_OSI],ax
 ret

; DI = GState: Ursprung des Fensters auf 0,0; Groesse -> vw, vh
win_bounds:
 mov [cs:gstate],di
 push di
 KCALL 440                       ; GrGetWinBounds
 pop di
 push ax
 push bx
 push cx
 push dx
 mov si,ax
 or si,bx
 jz .not
 mov dx,ax
 xor cx,cx
 xor ax,ax
 push di
 KCALL 310                       ; GrApplyTranslation
 pop di
.not:
 pop dx
 pop cx
 pop bx
 pop ax
 sub cx,ax
 sub dx,bx
 inc cx
 inc dx
 mov [cs:vw],cx
 mov [cs:vh],dx
 ret

; ---------------------------------------------------------------- fuer C
; Funktionen aus geos.h, __cdecl. KENTER rettet alles, was der Kernel
; veraendern koennte; der erste Parameter liegt danach bei A1.
%macro KENTER 0
 push bp
 mov bp,sp
 push bx
 push cx
 push dx
 push si
 push di
 push ds
 push es
%endmacro
%macro KLEAVE 0
 pop es
 pop ds
 pop di
 pop si
 pop dx
 pop cx
 pop bx
 pop bp
 ret
%endmacro
%define A1 [bp+4]
%define A2 [bp+6]
%define A3 [bp+8]
%define A4 [bp+10]

global _KAreaColor
_KAreaColor:
 KENTER
 mov al,A1
 xor ah,ah
 mov di,[cs:gstate]
 KCALL 355                       ; GrSetAreaColor
 KLEAVE

global _KTextColor
_KTextColor:
 KENTER
 mov al,A1
 xor ah,ah
 mov di,[cs:gstate]
 KCALL 359                       ; GrSetTextColor
 KLEAVE

global _KFillRect
_KFillRect:
 KENTER
 mov ax,A1
 mov bx,A2
 mov cx,A3
 mov dx,A4
 mov di,[cs:gstate]
 KCALL 336                       ; GrFillRect
 KLEAVE

global _KSetFont
_KSetFont:
 KENTER
 mov dx,A1
 xor ah,ah
 mov cx,FONT_BERK
 mov di,[cs:gstate]
 push di
 KCALL 366                       ; GrSetFont
 pop di
 xor al,al
 mov ah,0xff
 KCALL 362                       ; GrSetTextStyle: alles aus
 KLEAVE

global _KDrawText
_KDrawText:
 KENTER
 mov ax,A1
 mov bx,A2
 mov si,A3
 mov cx,A4
 mov di,[cs:gstate]
 KCALL 330                       ; GrDrawText
 KLEAVE

global _KDrawBitmap
_KDrawBitmap:
 KENTER
 mov ax,A1
 mov bx,A2
 mov ds,A3
 xor si,si
 xor dx,dx
 xor cx,cx
 mov di,[cs:gstate]
 KCALL 326                       ; GrDrawBitmap
 KLEAVE

; Verzeichnis GEOWORKS\STATE
goto_state:
 mov ax,0
 KCALL 76
 mov bx,0
 mov dx,statedir
 KCALL 51                        ; FileSetCurrentPath
 ret

global _KLoad
_KLoad:
 KENTER
 call goto_state
 mov al,0xc0
 mov dx,savename
 KCALL 52                        ; FileOpen
 jc .none
 push bp
 push ax
 mov bx,ax
 mov al,0
 mov dx,A1
 mov cx,A2
 KCALL 58                        ; FileRead -> CX = gelesen
 mov si,cx
 jnc .ok
 xor si,si
.ok:
 pop bx
 push si
 mov ax,0
 KCALL 54                        ; FileClose
 pop ax
 pop bp
 jmp .r
.none:
 xor ax,ax
.r:
 KLEAVE

global _KSave
_KSave:
 KENTER
 call goto_state
 mov ah,1
 mov al,0xc1
 mov cx,0
 mov dx,savename
 KCALL 53                        ; FileCreate
 jc .r
 push bp
 push ax
 mov bx,ax
 mov ax,0
 mov dx,A1
 mov cx,A2
 KCALL 59                        ; FileWrite
 pop bx
 mov ax,0
 KCALL 54                        ; FileClose
 pop bp
.r:
 KLEAVE

; MSG_GEN_DISPLAY_SET_MAXIMIZED an das Hauptfenster; dieselbe Nachricht wie
; "Maximieren" im Fenstermenue von MOTIF.GEO
global _KMaximize
_KMaximize:
 KENTER
 mov ds,[cs:dgr]
 mov ax,0x41c2
 mov si,D_PRIM
 xor cx,cx
 mov dx,1                        ; VUM_NOW: sofort neu anordnen
 xor bp,bp
 push word [V_ODS]
 push word [V_OSI]
 call info_ui_call
 mov ds,[cs:dgr]
 pop word [V_OSI]
 pop word [V_ODS]
 KLEAVE

global _KTicks
_KTicks:
 push es
 mov ax,0x40
 mov es,ax
 mov ax,[es:0x6c]
 pop es
 ret

; Zaehler 0 des Zeitgeberbausteins laeuft mit 1,19 MHz und ist beim Klicken
; praktisch zufaellig
global _KRandom
_KRandom:
 push dx
 mov al,0
 out 0x43,al                     ; Stand festhalten
 in al,0x40
 mov ah,al
 in al,0x40
 xchg al,ah
 mov dx,ax
 call _KTicks
 xor ax,dx
 pop dx
 ret

; Lautsprecher: Teiler, 0 = aus
global _KSpeaker
_KSpeaker:
 push bp
 mov bp,sp
 push bx
 mov bx,A1
 or bx,bx
 jz .off
 mov al,0xb6
 out 0x43,al
 mov al,bl
 out 0x42,al
 mov al,bh
 out 0x42,al
 in al,0x61
 or al,3
 out 0x61,al
 mov byte [cs:beeping],1
 jmp .r
.off:
 cmp byte [cs:beeping],0         ; fremde Toene nicht abschalten
 je .r
 mov byte [cs:beeping],0
 in al,0x61
 and al,0xfc
 out 0x61,al
.r:
 pop bx
 pop bp
 ret

; void PackNibbles(byte far *p, word n)
global _PackNibbles
_PackNibbles:
 KENTER
 lds si,A1
 mov di,si
 push ds
 pop es
 mov dx,A3
 mov cl,4
 cld
 or dx,dx
 jz .r
.l:
 lodsw
 shl al,cl
 or al,ah
 stosb
 dec dx
 jnz .l
.r:
 KLEAVE

; ---------------------------------------------------------------- 32 Bit
; Der Compiler ruft fuer long-Zahlen diese Hilfsfunktionen auf (sonst aus
; clibs.lib): DX:AX und CX:BX -> DX:AX, beim Teilen dazu Rest in CX:BX.
global __U4M
global __I4M
__U4M:
__I4M:
 push si
 push di
 mov si,ax                       ; si = a0, di = b0
 mov di,bx
 mov ax,dx
 mul di                          ; a1 * b0
 mov bx,ax
 mov ax,si
 mul cx                          ; a0 * b1
 add bx,ax
 mov ax,si
 mul di                          ; a0 * b0
 add dx,bx
 pop di
 pop si
 ret

global __U4D
__U4D:
 push si
 push di
 or cx,cx
 jnz .big
 mov si,ax                       ; Teiler passt in 16 Bit: zweimal DIV
 mov ax,dx
 xor dx,dx
 div bx
 mov di,ax
 mov ax,si
 div bx
 mov bx,dx                       ; Rest
 mov dx,di
 pop di
 pop si
 ret
.big:                            ; sonst Bit fuer Bit, das kommt kaum vor
 push bp
 mov si,bx                       ; CX:SI = Teiler
 xor bx,bx                       ; BP:BX = Rest
 xor bp,bp
 mov di,32
.b:
 shl ax,1
 rcl dx,1
 rcl bx,1
 rcl bp,1
 cmp bp,cx
 jb .n
 ja .s
 cmp bx,si
 jb .n
.s:
 sub bx,si
 sbb bp,cx
 inc ax
.n:
 dec di
 jnz .b
 mov cx,bp
 pop bp
 pop di
 pop si
 ret

global __I4D
__I4D:
 or dx,dx
 js .an
 or cx,cx
 jns __U4D
 neg cx                          ; a >= 0, b < 0
 neg bx
 sbb cx,0
 call __U4D
.nq:
 neg dx
 neg ax
 sbb dx,0
 ret
.an:
 neg dx
 neg ax
 sbb dx,0
 or cx,cx
 js .both
 call __U4D                      ; a < 0, b >= 0
 call .nr
 jmp .nq
.both:
 neg cx
 neg bx
 sbb cx,0
 call __U4D
.nr:                             ; Rest hat das Vorzeichen von a
 neg cx
 neg bx
 sbb cx,0
 ret

; ---------------------------------------------------------------- Daten
segment CONST
rel_end:
segment _DATA
statedir:  db 'STATE',0
savename:  db 'WUERFEL.SAV',0
inited:    db 0                      ; das Spiel ist eingerichtet
running:   db 0                      ; der Tick laeuft
beeping:   db 0                      ; der Lautsprecher klingt durch uns
 align 2
dgr:       dw 0                      ; Segment der Prozessdaten
gstate:    dw 0
vw:        dw 0
vh:        dw 0
sv_ods:    dw 0
sv_osi:    dw 0
segment CONST
global _bw10
global _bw12
global _bw14
global _bw18
%include "berkwidth.inc"
%include "logo.inc"
%include "sprites.inc"
