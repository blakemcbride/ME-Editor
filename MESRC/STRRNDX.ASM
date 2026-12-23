;/*------- STRNDX.ASM -------------------------------------------------------
; returns the position of pat in str
; char *_strrndx(str, slen, pat, plen)
;   char *str, *pat;
;   int  slen, plen;

if TC
				include tc8086.mac
        pseg strrndx
else
        include lm8086.mac
        pseg
endif

public  _strrndx

ndxstr  struc
        dw      3 dup (?)    ; bp and far return
string  dd      ?            ; source string to search
slen    dw      ?            ; length of string
pat     dd      ?            ; pattern to find
plen    dw      ?
ndxstr  ends

_strrndx proc    far
        push    bp
        mov     bp,sp
        push    ds
        push    es
        push    si
        push    di
        std                             ;set dir flag to scan backwards

; if ((dx = slen) == 0)  return(NULL);
; bx = plen;
        mov     dx,[bp].slen
        cmp     dx,0
        jz      __no
        mov     bx,[bp].plen

; do {
;   if (!strncmp(str, pat, plen)) return(str);
_ha:    mov     cx,bx
        les     di,[bp].string          ;get the destination pointer
        lds     si,[bp].pat             ;get the pattern pointer
        repe    cmpsb                   ;compare strings
        jne     __nope                  ;not equal, look some more

success:
        mov     ax,di                   ;ax has the offset of the match
        inc     ax
        mov     dx,es                   ;dx has the segment
        jmp     __eqe

;   str++;
; } while (--slen < plen);
__nope: les     ax,[bp].string          ;get pointer from stack
        dec     ax                      ;increment the dest ptr
        mov     [bp + 6],ax             ;restore dest pointer
        dec     dx                      ;decrement the length of dest string
        or      dx,dx                   ;if len dest < pattern, no match
        jnz     _ha

__no:   xor     ax,ax                   ;return NULL if cant find pattern
        xor     dx,dx

__eqe:  pop     di
        pop     si
        pop     es                      ;restore registers
        pop     ds
        mov     sp,bp
        pop     bp
        cld
        ret

_strrndx endp
if TC
        endps strrndx
else
        endps
endif
        end
