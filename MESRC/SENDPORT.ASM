; SENDPORT.ASM - sends a value to the interrupt controller and waits for
;                an acknowledgement
;
; sendport(val)
;  unsigned val;

        include lm8086.mac
        pseg


public  _sendport
_sendport proc  far

        push    bp
        mov     bp,sp

; /* Turn off interrupts */
; cli();
        cli          
        mov     al,[BP+06]      ; AL has the value to send to the port
        xchg    al,ah           ;  and store it in AH for safekeeping 
                     

; /* Wait for bit 1 of the interrupt controller to go low */
; for (cx = 0xFFFF;  cx && (inp(0x64) & 0x02);  cx--)  ;
; if (cx == 0)
; {
;   /* It never went low */
;   sti();
;   return 0;
; }
        xor     cx,cx           ; Wait in a 64K-count loop
wait1:  in      al,64H          ; Wait for bit1 of port 64H to go to 0
        test    al,2 
        loopnz  wait1
        jcxz    bye             ; If it didn't go to 0, exit
                     
; outp(0x60, val);
        xchg    al,ah           ; Restore the port value 
        out     60H,al          ;  and send it to port 60H
                     

; for (cx = 0xFFFF;  cx && (inp(0x64) & 0x02);  cx--)  ;
; if (cx == 0)
; {
;   sti();
;   return 0;
; }
        xor     cx,cx           ; Wait in a 64K-count loop
wait2:  in      al,64H          ; Wait for bit1 of port 64H to go to 0
        test    al,2 
        loopnz  wait2
        jcxz    bye             ; If it didn't go to 0, exit
                     
                     
; for (cx = 0xFFFF;  cx && !(inp(0x64) & 0x01);  cx--)  ;
; if (cx == 0)
; {
;   sti();
;   return 0;
; }
        xor     cx,cx           ; Wait in a 64K loop for bit 0 to go high
wait3:  in      al,64H
        test    al,1 
        loopz   wait3
        jcxz    bye
                     
; if (inp(0x60) == 0x0F)
;   sti();
;   return cx;
; else
;   sti();
;   return 0;
        in      al,60H
        cmp     al,0FH
        jz      bye
        xor     cx,cx
                     
bye:
        mov     ax,cx           ; send result back in AX and quit
        sti     
        mov     sp,bp
        pop     bp
        ret

_sendport endp
        endps
        end
