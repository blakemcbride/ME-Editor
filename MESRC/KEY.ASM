if TC
				include tc8086.mac
        pseg key
else
        include lm8086.mac
        pseg
endif


if MSC
public  _keyready
_keyready  proc    far
else
public  keyready
keyready  proc    far
endif

        push    bp
        mov     bp,sp

        mov     ax,0100H
        int     16H
        jnz     k1
        xor     ax,ax

k1:
if MSC
        mov     sp,bp
endif
        pop     bp
        ret
if MSC
_keyready endp
else
keyready endp
endif

if TC
        endps key
else
        endps
endif
        end
