;/*------- STRNDX.ASM -------------------------------------------------------
; returns the position of pat in str
; char *_strndx(str, slen, pat, plen)
;   char *str, *pat;
;   int  slen, plen;

if TC
				include tc8086.mac
        pseg strndx
else
        include lm8086.mac
        pseg
endif

public  _strndx

ndxstr  struc
        dw      3 dup (?)    ; bp and far return
string  dd      ?            ; source string to search
slen    dw      ?            ; length of string
pat     dd      ?            ; pattern to find
plen    dw      ?
ndxstr  ends

_strndx  proc    far
        push    bp
        mov     bp,sp
        push    ds
        push    es
        push    si
        push    di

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
        cld
        repe    cmpsb                   ;compare strings
        jne     __nope                  ;not equal, look some more

        les     di,[bp].string          ;if equal, return ptr to location
        mov     dx,es
        mov     ax,di
        jmp     __eqe

;   str++;
; } while (--slen < plen);
__nope: les     di,[bp].string          ;get pointer from stack
        mov     ax,di
        inc     ax                      ;increment the dest ptr
        mov     [bp + 6],ax             ;restore dest pointer
        dec     dx                      ;decrement the length of dest string
        cmp     dx,bx                   ;if len dest < pattern, no match
        jge     _ha

__no:   xor     ax,ax                   ;return NULL if cant find pattern
        xor     dx,dx

__eqe:  pop     di
        pop     si
        pop     es                      ;restore registers
        pop     ds
        mov     sp,bp
        pop     bp
        ret

_strndx  endp
if TC
        endps strndx
else
        endps
endif
        end
