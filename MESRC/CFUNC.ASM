;-------------------------------------------------------------------------
; CFUNC.ASM - this routine provides an interface between the script
; language interpreter and a C function. What is passed to this function
; by the interpreter is an array of datum pointers. The first datum is
; the last argument to the C function, the second datum is the next to 
; last arg, etc. All this routine does is to extract the value of the
; argument and push it onto the PC's stack. Then a far call is made to
; the C function.
;-------------------------------------------------------------------------

if TC
				include tc8086.mac
        pseg cfunc
else
        include lm8086.mac
        pseg
endif


args    struc
         dw      3 dup (?)      ; bp and far return
funcaddr dd      ?              ; address of the C routine
arglist  dd      ?              ; ptr to array of arguments
args    ends

datum   struc
typ      dw      ?
nval     dd      ?
sval     dd      ?
datum   ends


NUMBER  equ     257
STRING  equ     262
ADDR    equ     501

public  _cfunccall

_saveds dw ?
_savees dw ?
_savecx dw ?

; ------------ cfunccall(funcaddr, arglist) ------------
;                int (*funcaddr)();
;                DATUM *arglist[];

_cfunccall proc far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        pop     cs:_saveds
        push    es
        pop     cs:_savees

        xor     cx,cx           ; cx counts the # of bytes pushed
        les     di,[bp].arglist

argloop:
        lds     bx, dword ptr es:[di]   ; get the address of the arg
        mov     ax,ds           ; if the arg ptr is NULL, no more args
        or      ax,bx
        jz      go
        
        mov     ax,ds:[bx].typ
        cmp     ax,NUMBER
        jne     addr_or_str
numarg:
        mov     ax,word ptr ds:[bx].nval ; push the numeric arg on the stack
        push    ax              ; push the numeric arg on the stack
        add     di,4            ; mov to the next pointer
        add     cx,2            ; we pushed 2 more bytes onto the stack
        jmp     argloop
        
addr_or_str:
        cmp     ax,STRING
        je      strarg

long_or_addr:
        lds     bx,ds:[bx].nval ; DS:BX has a pointer to the string arg
        cmp     ax,ADDR
        je      addrarg
longarg:
        push    ds
        push    bx              ; push a long
        jmp     advance
addrarg:
        push    ds              ; push an address
        push    bx
        jmp     advance

strarg:
        lds     bx,ds:[bx].sval ; DS:BX has a pointer to the string arg
        push    ds
        push    bx

advance:
        add     di,4            ; advance to the next Datum
        add     cx,4            ; we pushed 4 more bytes onto the stack
        jmp     argloop

go:
; Restore the segment registers. Save the # of bytes we pushed on the stack.
        push    cs:_saveds
        pop     ds
        push    cs:_savees
        pop     es
        mov     cs:_savecx,cx
        call    dword ptr [bp].funcaddr
        mov     cx,cs:_savecx                   ; restore the stack pointer
        add     sp,cx

        pop     di
        pop     si
        mov     sp,bp
        pop     bp
        ret
_cfunccall endp

if TC
        endps cfunc
else
        endps
endif
        end
