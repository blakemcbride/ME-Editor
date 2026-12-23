if TC
				include tc8086.mac
        pseg brk
else
        include lm8086.mac
        pseg
endif


oldint23 dd  ?
oldint1B dd  ?
BrkFoundAddr dd ?


public  _int23ini, _int23res, _int23rtn

_int23ini proc    far
        push    bp
        mov     bp,sp
        push    ds
        push    es
        push    si
        push    di

        mov     ax,3523H        ; get the old interrupt 23H into es:bx
        int     21H
        mov     si,offset cs:oldint23
        mov     cs:[si],bx
        mov     cs:[si+2],es
        mov     ax,351BH        ; get the old interrupt 23H into es:bx
        int     21H
        mov     si,offset cs:oldint1B
        mov     cs:[si],bx
        mov     cs:[si+2],es

        push    cs
        pop     ds
        mov     dx,offset _int23rtn
        mov     ax,2523H        ; make int 23H point to new handler
        int     21H
        mov     dx,offset _int1Brtn
        mov     ax,251BH        ; make int 23H point to new handler
        int     21H

        lea     bx,BrkFoundAddr
        mov     ax,word ptr [bp+6]      ; offset of break indicator
        mov     cs:[bx+0],ax
        mov     ax,word ptr [bp+8]      ; segment of break indicator
        mov     cs:[bx+2],ax

        pop     di
        pop     si
        pop     es
        pop     ds
        mov     sp,bp
        pop     bp
        ret
_int23ini endp

_int23res proc   far
        push    bp
        mov     bp,sp
        push    ds
        push    si

        mov     si,offset cs:oldint23
        mov     dx,cs:[si+0]
        mov     ds,cs:[si+2]
        mov     ax,2523H        ; make int 23H point to new handler
        int     21H

        lea     si,cs:oldint1B
        mov     dx,cs:[si+0]
        mov     ds,cs:[si+2]
        mov     ax,251BH        ; make int 23H point to new handler
        int     21H

        pop     si
        pop     ds
        mov     sp,bp
        pop     bp
        ret
_int23res endp

_int23rtn proc   far
         iret
         jmp    dword ptr cs:oldint23
_int23rtn endp

; INT1BRTN - we get here when CTRL BREAK is pressed
_int1Brtn proc   far
         push   es
         push   di
         les    di,dword ptr cs:BrkFoundAddr
         mov    byte ptr es:[di],1
         pop    di
         pop    es
         jmp    dword ptr cs:oldint1B
_int1Brtn endp

if TC
        endps brk
else
        endps
endif
        end
