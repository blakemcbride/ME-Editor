        name    strdisp2
STRDISP2_TEXT      SEGMENT  WORD PUBLIC 'CODE'
STRDISP2_TEXT      ENDS
_DATA   SEGMENT  WORD PUBLIC 'DATA'
_d@     label   byte
_DATA   ENDS
CONST   SEGMENT  WORD PUBLIC 'CONST'
CONST   ENDS
_BSS    SEGMENT  WORD PUBLIC 'BSS'
_b@     label   byte
_BSS    ENDS
DGROUP  GROUP   CONST, _BSS, _DATA

_BSS    segment word public 'BSS'
_lastrows       label   word
        db      2 dup (?)
_rowtable       label   dword
        db      4 dup (?)
_BSS    ends

_DATA   segment word public 'DATA'
_s@     label   byte
_DATA   ends

        ASSUME  CS: STRDISP2_TEXT, DS: DGROUP, SS: DGROUP
        extrn   _free:far
        extrn   JAP_NTABSTOP:far
        extrn   EMALLOC:far
        extrn   BIOS_STRDISP:far
        extrn   _Scr_Base:word
        extrn   _screen:word
        extrn   _Highlite:word
        extrn   _ClrToEOL:byte
        extrn   _NoSnow:byte
        extrn   _UseBIOS:byte
        extrn   _CurrBuffer:dword

STRDISP2_TEXT   segment
        ASSUME  CS: STRDISP2_TEXT

        public  _gen_rowtable
_gen_rowtable   proc    far
        push    si
        push    bp
        mov     bp,sp
        sub     sp,4
        mov     si,word ptr [bp+8]
        mov     word ptr DGROUP:_lastrows,si
        mov     ax,word ptr DGROUP:_rowtable
        or      ax,word ptr DGROUP:_rowtable+2
        je      @2
@7:
        push    word ptr DGROUP:_rowtable+2
        push    word ptr DGROUP:_rowtable
        call    far ptr _free
        pop     cx
        pop     cx
@2:
        mov     ax,si
        shl     ax,1
        push    ax
        call    far ptr EMALLOC
        mov     word ptr DGROUP:_rowtable+2,dx
        mov     word ptr DGROUP:_rowtable,ax
        les     bx,dword ptr DGROUP:_rowtable
        mov     word ptr es:[bx],0
        les     bx,dword ptr DGROUP:_rowtable
        add     bx,2
        mov     word ptr [bp-2],es
        mov     word ptr [bp-4],bx
        jmp     short @6
@5:
        mov     ax,word ptr [bp+10]
        shl     ax,1
        les     bx,dword ptr [bp-4]
        add     bx,-2
        add     ax,word ptr es:[bx]
        les     bx,dword ptr [bp-4]
        mov     word ptr es:[bx],ax
@4:
        add     word ptr [bp-4],2
@6:
        dec     si
        or      si,si
        jne     @5
@3:
@1:
        mov     sp,bp
        pop     bp
        pop     si
        ret     
_gen_rowtable   endp


        public  _strdisp
_strdisp        proc    far
        push    si
        push    di
        push    bp
        mov     bp,sp
        sub     sp,4

; if (UseBIOS) {
;   BIOS_strdisp(row, col, maxcol, attr, str);
;   return;
; }
        cmp     _UseBIOS, 0
        jz      NoBIOS
; Since BIOS_strdisp is declared with the PASCAL calling convention, we
; push the args onto the stack from left to right
        push    [bp+10]  ; row
        push    [bp+12]  ; col
        push    [bp+14]  ; maxcol
        push    [bp+16]  ; attr
        push    [bp+20]  ; str off
        push    [bp+18]  ; str seg
        call    far ptr BIOS_STRDISP
        jmp     @8


; if (lastrows != screen.length)
;   gen_rowtable(screen.length+1, screen.width);
NoBIOS:
        mov     al,byte ptr DGROUP:_screen+1
        mov     ah,0
        cmp     ax,word ptr DGROUP:_lastrows
        je      @9
        mov     al,byte ptr DGROUP:_screen
        mov     ah,0
        push    ax
        mov     al,byte ptr DGROUP:_screen+1
        mov     ah,0
        inc     ax
        push    ax
        push    cs
        call    near ptr _gen_rowtable
        pop     cx
        pop     cx

@9:
; _DX = (NoSnow || Scr_Base == 0xB000) ? 0 : CRT_STATUS;
        cmp     byte ptr DGROUP:_NoSnow,0
        jne     @34
        cmp     word ptr DGROUP:_Scr_Base,0B000H
        jne     @33
@34:
        xor     dx,dx
        jmp     short @32
@33:
        mov     dx,03DAH


@32:
; _DI = rowtable[row] + col*sizeof(unsigned);
        mov     ax,word ptr [bp+10]
        shl     ax,1
        les     bx,dword ptr DGROUP:_rowtable
        add     bx,ax
        mov     di,word ptr es:[bx]
        mov     ax,word ptr [bp+12]
        shl     ax,1
        add     di,ax

; _ES=Scr_Base;
        mov     es,word ptr DGROUP:_Scr_Base
; _BH=color;
        mov     bh,byte ptr [bp+16]

; if (Highlite)
;   swab(Color);
        cmp     word ptr DGROUP:_Highlite,0
        je      @10
        mov     cl ,4
        ror     bh ,cl 

@10:
; _BH &= 0x7F;    /* turn blinking off */
        and     bh ,07fh 

; _CX = rightcol - col + 1;
        mov     cx,word ptr [bp+14]
        sub     cx,word ptr [bp+12]
        inc     cx

; DS:SI is the string to print
        push    ds 
        lds     si ,[bp+18]
        cld     

@11:
; if (_AL)
; {
        lodsb   
        or      al,al
        jne     @38
        jmp     @12

@38:
;   if (_AL != '\t')
;   {
        cmp     al,9
        je      @13
;     if (_DX==CRT_STATUS)
;     {
        cmp     dx,03DAH
        jne     @14
        mov     bl ,al 

@15:
        in      al ,dx 
        test    al ,1
        jnz     @15 
@16:
        in      al ,dx 
        test    al ,1
        jz      @16 
        mov     al ,bl 
@14:
        mov     ah ,bh 
        stosw   
        jmp     @17

@13:
;    c is a TAB
        pop     ax 
        push    ds 

;     atcol = (_DI - rowtable[row] - col*sizeof(unsigned)) / sizeof(unsigned)
;                       + (CurrBuffer ? CurrBuffer->window->left : 1);
        mov     ds ,ax 
        mov     word ptr [bp-2],cx
        push    bx 
        push    dx 
        push    es 
        mov     ax,di
        mov     dx,word ptr [bp+10]
        shl     dx,1
        les     bx,dword ptr DGROUP:_rowtable
        add     bx,dx
        sub     ax,word ptr es:[bx]
        mov     dx,word ptr [bp+12]
        shl     dx,1
        sub     ax,dx
        shr     ax,1
        push    ax
        mov     ax,word ptr DGROUP:_CurrBuffer
        or      ax,word ptr DGROUP:_CurrBuffer+2
        je      @36
@37:
        les     bx,dword ptr DGROUP:_CurrBuffer
        les     bx,dword ptr es:[bx+20]
        mov     ax,word ptr es:[bx+16]
        jmp     short @35
@36:
        mov     ax,1
@35:
;     _CX = jap_ntabstop(atcol) - atcol;
        pop     dx
        add     dx,ax
        mov     word ptr [bp-4],dx
        push    word ptr [bp-4]
        call    far ptr JAP_NTABSTOP
        mov     cx,ax
        sub     cx,word ptr [bp-4]

;     if (_CX < oldCX)
;     {
;       oldCX -= _CX;
;       ++oldCX;
;     }
;     else
;     {
;       _CX = oldCX;
;       oldCX = 1;
;     }
        cmp     cx,word ptr [bp-2]
        jae     @18
        sub     word ptr [bp-2],cx
        inc     word ptr [bp-2]
        jmp     short @19
@18:
        mov     cx, word ptr [bp-2]
        mov     word ptr [bp-2],1
@19:
        pop     es 
        pop     dx 
        pop     bx 
        or      cx,cx
        je      @20
        mov     ah,bh
@21:
        cmp     dx,03DAH
        jne     @22
@23:
        in      al ,dx 
        test    al ,1
        jnz     @23 
@24:
        in      al ,dx 
        test    al ,1
        jz      @24 
@22:
        mov     al,32
        stosw   
        loop    @21 
@20:
        mov     cx,word ptr [bp-2]
        pop     ax 
        push    ds 
        mov     ds ,ax 
@17:
@25:
        dec     cx 
        jcxz    @26 
        jmp     @11

@26:
@12:
        pop     ds 
        cmp     byte ptr DGROUP:_ClrToEOL,0
        je      @27
        or      cx,cx
        je      @27
        mov     ah,bh
@28:
        cmp     dx,986
        jne     @29
@30:
        in      al ,dx 
        test    al ,1
        jnz     @30 
@31:
        in      al ,dx 
        test    al ,1
        jz      @31 
@29:
        mov     al,32
        stosw   
        loop    @28 
@27:
@8:
        mov     sp,bp
        pop     bp
        pop     di
        pop     si
        ret     
_strdisp        endp
STRDISP2_TEXT   ends
END
