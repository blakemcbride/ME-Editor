;        Disassembly of file :QUICKEYS.COM
;
;        Define common ASCII control codes.
;
;
;
BIOSSEG  EQU   0040H
KBDFLAG  EQU   0017H
KBDHEAD  EQU   001AH
KBDTAIL  EQU   001CH

if TC
				include tc8086.mac
        pseg quickfun
else
        include lm8086.mac
        pseg
endif


Old8Off: DW    ?
Old8Seg: DW    ?
Old9Off: DW    ?
Old9Seg: DW    ?

CurrKey:  DW    0
bRepeat:  DB    0
Delay:    DB    0
LongDelay:DB    7
ShrtDelay:DB    1


public    _FastKeyInit, _FastKeyTerminate


NewInt9: PUSH  DS
         PUSH  BX
         MOV   BX,BIOSSEG              ;Set up DS to point to BIOS seg 
         MOV   DS,BX
         MOV   BYTE PTR CS:[bRepeat],0
         MOV   BX,WORD PTR DS:[KBDTAIL]   ;Get the keyboard buffer tail   

         PUSHF                         ;Push flag register.
         CALL  DWORD PTR CS:[Old9Off]
         CMP   BX,WORD PTR DS:[KBDTAIL]   ;did the tail move?             
         JNZ   Int9_2                  ;YES, it did!                   

; The buffer tail did not move. This means that we pressed one of the
; "passive" shift keys. Store a -1 into CurrKey to signal that we should
; not be stuffing a char.
         MOV   WORD PTR CS:[CurrKey],0FFFFH
         TEST  BYTE PTR DS:[KBDFLAG],0AH  ;Test BIOS kbd flag for ALT or LSHIFT
         JZ    Int9Ret 

; If we pressed the ALT or LSHIFT key, clear the kbd buffer & return
         MOV   WORD PTR DS:[KBDHEAD],BX   ;Make head equal the tail       
         JMP   SHORT Int9Ret 
         NOP

; At this point, we know that a key was pressed or a key was stuffed into
; the kbd buffer by the new INT 8 routine.
Int9_2:  MOV   BX,WORD PTR DS:[BX]        ;Get the char at the tail       
         CMP   BX,WORD PTR CS:[CurrKey];Is it the same key?            
         MOV   WORD PTR CS:[CurrKey],BX
         MOV   BL,BYTE PTR CS:[LongDelay]
         JNZ   Int9_3                  ;Not the same key....
         MOV   BL,BYTE PTR CS:[ShrtDelay] ; Same key...
Int9_3:  MOV   BYTE PTR CS:[Delay],BL
         MOV   BYTE PTR CS:[bRepeat],1
Int9Ret: POP   BX
         POP   DS
         IRET                    ;Return from interupt.


NewInt8:
; If we aren't repeating or the stuffing-delay has not elapsed, return
         CMP   BYTE PTR CS:[bRepeat],1;Are we repeating?              
         JNZ   CallOld8          ;No ...                         
         DEC   BYTE PTR CS:[Delay];Decr the delay                 
         JNZ   CallOld8          ;Delay not 0? Don't do anything 

         PUSH  DS                ;----                           
         PUSH  DI                ;---|Save                       
         PUSH  BX                ;---| registers                 
         PUSH  AX                ;----                           
         MOV   BX,BIOSSEG        ;Make DS address the BIOS seg   
         MOV   DS,BX
         MOV   BX,WORD PTR DS:[KBDTAIL];Get the buffer tail            
         MOV   DI,BX             ;  and save it in DI            
         ADD   BX,2              ;Advance the tail               
         CMP   BX,003EH          ;Are we at the end of the buf?  
         JNZ   Int8_2            ;No...                          
         MOV   BX,001EH

Int8_2:  CMP   BX,WORD PTR DS:[KBDHEAD]   ;Is the head == the tail        
         JNZ   StuffKbd                   ;NO!!! Stuff a char             
         MOV   BYTE PTR CS:[bRepeat],0    ;The buffer is full! Don't repeat!
         JMP   SHORT New8Bye 
         NOP

; We want to stuff the kbd buffer with another character
StuffKbd:CLI                              ;Disable interupts.
         MOV   AX,WORD PTR CS:[CurrKey]   ;Put the current key in the     
         MOV   WORD PTR DS:[DI],AX        ;  buffer tail                  
         MOV   WORD PTR DS:[KBDTAIL],BX   ;Set the new tail               
         STI                              ;Enable interupts.
         MOV   AL,BYTE PTR CS:[ShrtDelay]
         MOV   BYTE PTR CS:[Delay],AL

New8Bye: POP   AX
         POP   BX
         POP   DI
         POP   DS
CallOld8:JMP   DWORD PTR CS:[Old8Off]


_FastKeyInit proc  far
         PUSH  BP
         MOV   BP,SP
         PUSH  ES

         XOR   AX,AX                         ;Set up 0 segment
         MOV   ES,AX
         MOV   AX,WORD PTR ES:[8*4 + 0]      ;Get int 8H address             
         MOV   BX,WORD PTR ES:[8*4 + 2]
         MOV   CX,WORD PTR ES:[9*4 + 0]      ;Get int9 address               
         MOV   DX,WORD PTR ES:[9*4 + 2]
         MOV   WORD PTR CS:[Old8Off],AX         ;store old int 8 address        
         MOV   WORD PTR CS:[Old8Seg],BX
         MOV   WORD PTR CS:[Old9Off],CX         ;store old int 9 address        
         MOV   WORD PTR CS:[Old9Seg],DX

         CLI                                 ;Disable interupts.
         LEA   AX,Word Ptr CS:[NewInt8]
         MOV   WORD PTR ES:[8*4 + 0],AX      ;Poke the new INT 8H address    
         MOV   WORD PTR ES:[8*4 + 2],CS
         LEA   AX,Word Ptr CS:[NewInt9]
         MOV   WORD PTR ES:[9*4 + 0],AX      ;Poke the new INT 9H addr       
         MOV   WORD PTR ES:[9*4 + 2],CS
         STI                                 ;Enable interupts.

         POP   ES
         MOV   SP,BP
         POP   BP
         RET
_FastKeyInit endp


_FastKeyTerminate proc far
         PUSH  BP
         MOV   BP,SP
         PUSH  ES

         XOR   AX,AX                         ;Set up 0 segment
         MOV   ES,AX

         MOV   AX,WORD PTR CS:[Old8Off]   
         MOV   BX,WORD PTR CS:[Old8Seg]
         MOV   CX,WORD PTR CS:[Old9Off]   
         MOV   DX,WORD PTR CS:[Old9Seg]

         CLI                                ;Disable interupts.
         MOV   WORD PTR ES:[8*4 + 0],AX
         MOV   WORD PTR ES:[8*4 + 2],BX
         MOV   WORD PTR ES:[9*4 + 0],CX
         MOV   WORD PTR ES:[9*4 + 2],DX
         STI                                 ;Enable interupts.

         POP   ES
         MOV   SP,BP
         POP   BP
         ret
_FastKeyTerminate endp


if TC
        endps quickfun
else
        endps
endif
        end

