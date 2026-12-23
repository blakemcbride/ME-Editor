        include lm8086.mac
        pseg

emm_name  db       'EMMXXXX0',0                  ; device name for EMM

_emsavail proc     far
          push     bp
          mov      bp,sp
          push     si                   ; save registers as per MS
          push     di
          push     ds

          ; Get the EMS Interrupt address into ES:DI. At offset 10,
          ; we should find the string "EMMXXXX0".
          mov      ah,35h
          mov      al,67H
          int      21h 

          mov      di,10
          mov      si,seg emm_name               ; let DS:DI = addr of
          mov      ds,si                         ; guaranteed driver name
          mov      si,offset emm_name            ; for EMM.
          mov      cx,8                          ; length of name fld.
          cld
          repz     cmpsb                         ; compare strings
          jnz      no_ems                        ; string didn't match
          xor      ax,ax
          jmp      fini

no_ems:   mov      al,90h
fini:     pop      ds
          pop      di
          pop      si
          pop      bp
          ret
_emsavail endp

          endps
          end
