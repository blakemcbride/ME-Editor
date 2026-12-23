if TC
				include tc8086.mac
else
        include lm8086.mac
endif


save_regs    macro
             push  ds
             push  es
             push  ax
             push  bx
             push  cx
             push  dx
             push  si
             push  di
             push  bp
             endm

restore_regs macro
             pop   bp
             pop   di
             pop   si
             pop   dx
             pop   cx
             pop   bx
             pop   ax
             pop   es
             pop   ds
             endm

extrn   _trapbuf:far


if TC
        pseg int29
else
        pseg
endif


public  _int29in, _int29re, int29

oldint29 dd      ?
dosbuf   db      120 dup (0)
doscol   dw      0

C_ENVIRONMENT_DS DW ?                   ; filled by int init, used...
C_ENVIRONMENT_ES DW ?                   ; ...to recreate C environment
C_AuxStackSS     DW ?
C_AuxStackSP     DW ?

INT_TIME_SS     DW ?                    ; ...in above structures
INT_TIME_SP     DW ?                    ; ...in above structures

;-----------------------------------------------------------------------
; When this routine in entered, the stack is :
;    flags
;    cs
;    ip

int29   proc    far

        pushf
        call    oldint29

        cmp     al,0DH
        je      int29exit
        cmp     al,07
        je      int29exit


        cmp     al,08
        je      backspace
        cmp     al,0AH
        je      newline

normchar:
        mov     bx,cs:doscol            ; dosbuf[col++] = ch;
        mov     cs:dosbuf[bx],al
        inc     bx
        mov     cs:dosbuf[bx],0         ; dosbuf[col] = '\0';
        mov     cs:doscol,bx            ; if (col > 79)
        cmp     bx,79                   ;   newline();
        jg      newline

int29exit:
        iret

backspace:
        mov     bx,cs:doscol            ; if (col > 0)
        or      bx,bx                   ; {
        jz      int29exit               ;
        dec     bx                      ;    dosbuf[--col] = '\0';
        mov     cs:dosbuf[bx],0         ;
        mov     cs:doscol,bx            ;
        jmp     int29exit               ; }

newline:

        MOV     CS:INT_TIME_SS,SS       ; save SP as structs do not have it
        MOV     CS:INT_TIME_SP,SP       ; save SP as structs do not have it
        MOV     SS,CS:C_AuxStackSS
        MOV     SP,CS:C_AuxStackSP
        save_regs
        MOV     DS,CS:C_ENVIRONMENT_DS  ; set up C enviroment
        MOV     ES,CS:C_ENVIRONMENT_ES  ; complete C environment

        push    cs:doscol
        push    cs
        mov     ax,offset cs:dosbuf
        push    ax

        call    _trapbuf
        add     sp,6
        restore_regs

        mov     cs:doscol,0
        mov     cs:dosbuf,0

        MOV     SS,CS:INT_TIME_SS       ; save SS as structs do not have it
        MOV     SP,CS:INT_TIME_SP       ; save SP as structs do not have it
        jmp     int29exit

int29   endp


_int29in proc   far
        push    bp
        mov     bp,sp
        push    ds
        push    es
        push    si

        MOV     CS:C_ENVIRONMENT_DS,DS  ; save C environment for int time
        MOV     CS:C_ENVIRONMENT_ES,ES
        lds     si,dword ptr [bp+06]
        push    ds
        pop     CS:C_AuxStackSS
        MOV     CS:C_AuxStackSP,si

        cli

        mov     ax,3529H        ; get interrupt vector for interrupt 29
        int     21H             ;  result in ES:BX
        mov     si,offset oldint29
        mov     cs:[si],bx      ; save the old interrupt vector
        mov     cs:[si+2],es

        mov     ax,2529H        ; store new interrupt vector for int 29
        mov     dx,offset int29 ; new int address must be in DS:DX
        mov     bx,cs
        mov     ds,bx
        int     21H

        sti
        pop     si
        pop     es
        pop     ds
        mov     sp,bp
        pop     bp
        ret
_int29in endp

_int29re proc   far
        push    bp
        mov     bp,sp
        push    ds
        cli

        mov     ax,2529H        ; store new interrupt vector for int 29
        mov     si,offset oldint29
        mov     dx,cs:[si]
        mov     bx,cs:[si+2]
        mov     ds,bx
        int     21H

        sti
        pop     ds
        mov     sp,bp
        pop     bp
        ret
_int29re endp

if TC
        endps int29
else
        endps
endif
        end
