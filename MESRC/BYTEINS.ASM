; CHARinsert(pos, count)
;   char *pos;  int count;
; {
;   register char *begin, *end;
;   begin = pos + strlen(pos);
;   end = begin + count;
;   while (begin >= pos)
;     (*end--) = (*begin--);
; }


if TC
				include tc8086.mac
        pseg byteins
else
        include lm8086.mac
        pseg
endif

if MSC
public  _byteins
else
public  byteins
endif

args    struc
        dw      3 dup (?)    ; bp and far return
pos     dd      ?
count   dw      ?
args    ends

if MSC
_byteins proc    far
else
byteins proc    far
endif
        push    bp
        mov     bp,sp
        push    ds
        push    es
        push    si
        push    di

        les     di,[bp].pos     ; load ptr
        mov     al,0            ; byte to scan for (0)
        mov     cx,0ffffh       ; largest value for count
        cld
        repne   scasb           ; es:di points to the NULL terminator
        dec     di
        not     cx              ; cx is the # of bytes in the string

        push    es              ; ds <- es
        pop     ds
        push    di              ; si <- di
        pop     si
        add     di,[bp].count   ; end = begin + count

; ds:si is the source pointer, and es:di is the destination pointer
        std
        rep     movsb

        cld
        pop     di
        pop     si
        pop     es
        pop     ds
if MSC
        mov     sp,bp
endif
        pop     bp
        ret

if MSC
_byteins endp
else
byteins endp
endif
if TC
        endps byteins
else
        endps
endif
        end
