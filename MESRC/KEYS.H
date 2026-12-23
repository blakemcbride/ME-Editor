/****************************************************************************/
/* KEYS.H - keystroke codes for the IBM PC                                  */
/*                                                                          */
/* (C) COPYRIGHT 1984  Marc Adler      All Rights Reserved                  */
/****************************************************************************/

/*************************************************************************
* CODES NOT USED (so far)
*  167-171, 179-186, 197-198, 202, 204, 206
**************************************************************************/

//jlh  Mouse button definitions
#define MOUSE_LEFT   202   //jlh
#define MOUSE_RIGHT  204   //jlh
#define MOUSE_MIDDLE 206   //jlh

#define F1           187
#define _DELLINE     F1
#define F2           188
#define _INSLINE     F2
#define F3           189
#define _PLAYMACRO   F3
#define F4           190
#define _DEFNMACRO   F4
#define F5           191
#define _FSEARCH     F5
#define F6           192
#define _FSUBST      F6
#define F7           193
#define _MARK        F7
#define F8           194
#define _PICK_CLEAR  F8
#define F9           195
#define _PUT         F9
#define F10          196
#define _WRITE       F10
#define F11    261
#define F12    262

/************************** SHIFTED FUNCTION KEYS **************************/

#define SH_F1        212
#define _FUNCTOKEY   SH_F1
#define SH_F2        213
#define _APPLINE     SH_F2
#define SH_F3        214
#define _GENMACRO    SH_F3
#define SH_F4        215
#define _ASSNKEYMAC  SH_F4
#define SH_F5        216
#define _RSEARCH     SH_F5
#define SH_F6        217
#define _RSUBST      SH_F6
#define SH_F7        218
#define _RMARK       SH_F7
#define SH_F8        219
#define _PICK_NOCLE  SH_F8
#define SH_F9        220
#define _COPY        SH_F9
#define SH_F10       221
#define _READ        SH_F10

/**************************** ALT FUNCTION KEYS *****************************/

#define ALT_F1       232
#define _KEYTOFUNC   ALT_F1
#define ALT_F2  233
#define ALT_F3  234
#define ALT_F4       235
#define _ASSIGNKEY   ALT_F4
#define ALT_F5       236
#define _CHG_CASE    ALT_F5
#define ALT_F6  237
#define ALT_F7       238
#define _MARKLINE    ALT_F7
#define ALT_F8       239
#define _MARKLRANGE  ALT_F8
#define ALT_F9       240
#define _DUPLINE     ALT_F9
#define ALT_F10      241
#define _TESTKEYS    ALT_F10

/**************************** CTRL FUNCTION KEYS *****************************/

#define CTRL_F1      222
#define _SHOWDOSSCREEN CTRL_F1
#define CTRL_F2  223
#define CTRL_F3  224
#define CTRL_F4  225
#define CTRL_F5  226
#define CTRL_F6  227
#define CTRL_F7      228
#define _CHGPICKNUM  CTRL_F7
#define CTRL_F8  229
#define _INITMARK    CTRL_F8
#define CTRL_F9  230
#define CTRL_F10     231
#define _CHG_BUFNAME CTRL_F10

/**************************** KEYPAD FUNCTION KEYS ***************************/
#define ESC           27
#define _UP           200
#define _DOWN         208
#define _LEFT         203
#define _RIGHT        205
#define _INSCHAR      210
#define _DELCHAR      211
#define DELETE        8

/************************* CONTROL FUNCTION KEYS ************************/

#define HOMEKEY       199
#define CTRL_HOME     247
#define END           207
#define CTRL_END      245
#define _HOME         CTRL_HOME
#define _BOTTOM       CTRL_END
#define PGUP          201
#define _PREVSCREEN   PGUP
#define PGDN          209
#define _NEXTSCREEN   PGDN
#define _GOBLINE   HOMEKEY
#define _GOELINE   END
#define CTRL_PGUP  132
#define _PREVPARA  CTRL_PGUP
#define CTRL_PGDN  246
#define _NEXTPARA  CTRL_PGDN
#define CTRL_LEFT  243
#define _PREVWORD  CTRL_LEFT
#define CTRL_RIGHT 244
#define _NEXTWORD  CTRL_RIGHT

/******************** SHIFTED KEYPAD KEYS and PRTSCR KEY *********************/
#define SH_HOME    133
#define SH_UP      134
#define SH_PGUP       135
#define _GOFIRSTLINE  SH_PGUP
#define SH_MINUS   136
#define SH_LEFT    137
#define SH_FIVE       138
#define _DELEOL       SH_FIVE
#define SH_RIGHT   139
#define SH_PLUS    140
#define SH_END     141
#define SH_DOWN    142
#define SH_PGDN       154
#define _GOLASTLINE   SH_PGDN
#define SH_INS     155
#define SH_DEL        156
#define _DELWORD      SH_DEL
#define PRTSCREEN     157
#define CTRL_PRTSCREEN  242
#define _GOWINDOW     PRTSCREEN
#define _GOPREVWIN    CTRL_PRTSCREEN

/**************************** CONTROL KEYS < ' ' *****************************/
#define CTRL_A     1
#define CTRL_B        2
#define _BRACEMATCH   CTRL_B
#define CTRL_C     3
#define CTRL_D     4
#define CTRL_E        5
#define _EGASWITCH    CTRL_E
#define CTRL_F     6
#define CTRL_G     7
#define CTRL_H     8
#define CTRL_I     9
#define CTRL_J     10
#define CTRL_K     11
#define CTRL_L     12
#define CTRL_M     13
#define CTRL_N     14
#define CTRL_O     15
#define CTRL_P     16
#define CTRL_Q     17
#define CTRL_R     18
#define CTRL_S     19
#define CTRL_T     20
#define CTRL_U     21
#define CTRL_V     22
#define CTRL_W        23
#define _WORDWRAP     CTRL_W
#define CTRL_X        24
#define _DOSTRAP      CTRL_X
#define CTRL_Y     25
#define CTRL_Z     26

#define TAB       9
#define BACKTAB   143
#define BACKSPACE 8
#define _REEDIT   167


#define ALT_A  158
#define ALT_B        176
#define _BOOKMARK    ALT_B
#define ALT_C        174
#define _CHG_COLOR   ALT_C
#define ALT_D  160
#define ALT_E  146
#define ALT_F  161
#define ALT_G        162
#define _GOLINE      ALT_G
#define ALT_H        163
#define _HELP        ALT_H
#define ALT_I  151
#define ALT_J  164
#define ALT_K  165
#define ALT_L  166
#define ALT_M        178
#define _RMARGIN     ALT_M
#define ALT_N  177
#define ALT_O        152
#define _OPTIONS     ALT_O
#define ALT_P        153
#define _PROGRAM     ALT_P
#define ALT_Q        144
#define _QUOTE       ALT_Q
#define ALT_R        147
#define _REFRESH     ALT_R
#define ALT_S  159
#define ALT_T        148
#define _SETTABS     ALT_T
#define ALT_U        150
#define _UNDO        ALT_U
#define ALT_V        175
#define _VERSION     ALT_V
#define ALT_W        145
#define _WRITEBUF    ALT_W
#define ALT_X        173
#define _UNIX        ALT_X
#define ALT_Y  149
#define ALT_Z  172


#define ALT_1      248
#define _CLWINDOW  ALT_1
#define ALT_2      249
#define _SPLIT     ALT_2
#define ALT_3      250
#define _PR_MEMORY ALT_3
#define ALT_4      251
#define _SPLITV    ALT_4
#define ALT_5  252
#define ALT_6  253
#define ALT_7      254
#define _SEVENBIT  ALT_7
#define ALT_8  255
#define ALT_9      128
#define _GROW_WIN  ALT_9
#define ALT_0      129
#define _SHRINK_WIN ALT_0
#define ALT_MINUS  130
#define _UNXPLODE  ALT_MINUS
#define ALT_PLUS   131
#define _EXPLODE   ALT_PLUS

#define KEYMACRO   127
#define KEYPREFIX  155
#define BADCOMMAND 0

#define KEYMAGIC   123456L      /* magic number for keymap file */
