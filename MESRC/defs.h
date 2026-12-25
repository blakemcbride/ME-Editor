/***************************************************************************\
 * DEFS.H - this is the header file describing the main data structures &  *
 *          global variables for the WPScribe word processor.              *
 *                                                                         *
 * (C) Copyright 1984   Marc Adler      All Rights Reserved                *
\***************************************************************************/


#ifdef UNIX
/* The system headers have to come before the names below are redefined */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>

/* Memory-model and calling-convention keywords of the DOS compilers */
#define pascal
#define cdecl
#define far
#define near

#define O_BINARY   0
#define iscsym(c)  (isalnum(c) || (c) == '_')

/* The editor often copies strings onto themselves, and "refresh" is also   */
/* the name of a function in curses, as is "keyname".                       */
#define strcpy     me_strcpy
#define memcpy     memmove
#define refresh    me_refresh
#define keyname    me_keyname
#define accept     me_accept      /* and these are in the C library */
#define err        me_err

#ifndef MAXCHARS
#define MAXCHARS   1024         /* must agree with COMPSRC/int.h */
#endif

extern char *me_strcpy(char *, char *);
extern char *me_strncpy0(char *, char *, int);
extern char *me_path(char *, char *, int);
extern char *FileFindNext(void), *me_getcwd(void);
extern int   FileFindFirst(char *), me_mkdir(char *), copy_file(char *, char *);
extern char *MemBig(long);
extern unsigned long BIOSGetTime(void);
extern void  CheckBreak(void), ScreenFlush(void);
extern int   stricmp(char *, char *), strcmpi(char *, char *);
extern int   strnicmp(char *, char *, int);
extern char *strupr(char *), *strlwr(char *);
extern char *itoa(int, char *, int), *ltoa(long, char *, int);
extern long  filelength(int);

#elif MSC
#include <string.h>
#include <memory.h>
#elif TC
#include <string.h>
#include <mem.h>
#else
#define pascal
#endif

/* Typedefs for machine independence */
typedef unsigned char   BYTE;
typedef unsigned char   BOOLEAN;
typedef unsigned int    WORD;
typedef unsigned long   DWORD;

typedef long            LINENUMBER;
typedef unsigned int    COLNUMBER;


#ifdef VM
#include "memem.h"
typedef  HANDLE  LINEHANDLE;
#else
#define MEM_DEREF(s, h)         s = (h)
#define MEM_DEREF_LINE(s, h)    s = ((LINE *) (h))
#endif /* VM */

/************************ DEFINES *************************/

#ifdef UNIX
#define MAXPATTERN  8192        /* size of a compiled search pattern */
extern char *CompilePattern(char *, char *);
#else
#define MAXPATTERN  256
#endif

#define NO        0
#define YES       1
#define FALSE     0
#define TRUE      1

#define SAVE      0
#define RESTORE   1

#define EOL       ((char *) 0)
#define ERR       (-1)
#ifndef MAXCHARS
#define MAXCHARS  120   /* maximum number of characters in a line */
#endif /* MAXCHARS */

#define MAXPICKBUF  11
#define MAXTABS     257
#define MAXWINDOWS  24
#define MAXBOOKMKS  26
#define MAXPOSITIONS 26         /* which save_position() can remember      */
#define MAXMARKS    (MAXBOOKMKS + MAXPOSITIONS)  /* they come behind 'z'   */
#define MAX_SCREENLINES  128

/* The following are return codes from getarg() */
#define GETARG_USENEW   YES


#define GETARG_USEOLD   2

/* modes which the word processor can be in */
#define PROGMODE        01
#define GRAPHICS_MODE   02
#define INSERT_MODE     04

/* types for symtab.sym_type */
#define MACRO   1
#define FTNOTE  2
#define KEYMAC  3
#define ENDNOTE 4

/* modes for a buffer id  - kept in the 'buf_id' field */
#define BUF_PICKBUF     0x4000
#define BUF_SYSBUF      0x2000
#define IS_SYSBUF(id)   (id & (BUF_PICKBUF | BUF_SYSBUF))

#define TEXT       (currentline->text)
#define NUMCHARS   (currentline->numchars)
#define NUMTEXT    (currentline->numtext)

/* states that the editor could be in */
extern unsigned EditorStateMap;
#define SET_STATE(x)    EditorStateMap |= (x)
#define CLEAR_STATE(x)  EditorStateMap &= ~(x)
#define IS_STATE(x)     (EditorStateMap & (x))

#define INSERTING       0x0001
#define PASTING         0x0002
#define IN_HELP         0x0004
#define EXITING         0x4000
#define STARTING_UP     0x8000

/* TTY control macros */
#define  EREOL(attr,maxcol)   clrline(attr,maxcol)
#define  ERASE          scrnclr()
#define  Rev_VIDEO_OFF  Highlite=0
#define  REV_VIDEO      Highlite=1
#define  RESTORE_CURSOR cursor_goto(scr_row, scr_col)
#define  BELL           putchar(7)

/* Interesting events which might trigger macro "hooks" */
#define MAXHOOKS                32

#define EVENT_CHAR_INSERTED     0
#define EVENT_EXITING           1
#define EVENT_BAD_KEY           2
#define EVENT_CTRL_BREAK        3
#define EVENT_HELP              4
#define EVENT_BAD_PROMPT_CHAR   5
#define EVENT_USER_IDLE         6
#define EVENT_START_NOFILE      7
#define EVENT_PRECOMMAND        8
#define EVENT_POSTCOMMAND       9
#define EVENT_SLEEPING          10
#define EVENT_LBUTTONCLICK      11
#define EVENT_RBUTTONCLICK      12
#define EVENT_MBUTTONCLICK      13
#define EVENT_STATUSHELP        30
#define EVENT_IDLE              31

/***************************************************************************/
/*                                                                         */
/*                     UNDO INFORMATION                                    */
/*                                                                         */
/***************************************************************************/

/* DEFINITION OF A QUEUE */
typedef struct _queue
{
  char *qdata;
  int  qhead,
       qtail;
  int  maxelements;
  int  nelements;
  int  element_width;
  WORD flags;
#define QUEUE_REALLOC  0x0002
} QUEUE;

QUEUE *QueueAlloc();
int   QueueAddData();
BYTE *QueueGetData();
BYTE *QueuePeekData();


#define MAXUNDO  64

typedef struct undorec
{
  int undo_cmd;
#define NO_CMD     -1
#define U_GOTO     'G'
#define U_INSERT   'I'
#define U_DELETE   'D'
#define U_REPLACE  'R'
#define U_INSLINE  'L'

  LINENUMBER undo_linenum;   /* Position where the operation occured */
  COLNUMBER  undo_column;

  long   undo_serial; /* Where the chars start in all text ever saved */
  int    undo_numchars;
  int    undo_tabs;   /* The tab stops then, as undo_column depends on them */
  int    undo_sealed; /* TRUE if later changes must not join this record */

} UNDOREC;

typedef struct undoinfo
{
  UNDOREC *undo_stack;    /* The undo stack */
  int      undo_max;      /* max depth of the undo stack  */
  int      undo_index;		/* Current index into the stack */
  QUEUE    *undoBuf;
  long     total;         /* # of chars ever saved in undoBuf ...        */
  long     lowest;        /* ... and the first one which is still there  */
  int      cmd_records;   /* # of records of the current command ...     */
  long     cmd_chars;     /* ... and of chars which it has saved         */
  WORD     flags;
#define DEFINING_CMD           0x0100
#define IS_DEFINING_CMD(b)     ((b)->undo_info->flags &   DEFINING_CMD)
#define SET_DEFINING_CMD(b)    ((b)->undo_info->flags |=  DEFINING_CMD)
#define CLR_DEFINING_CMD(b)    ((b)->undo_info->flags &= ~DEFINING_CMD)
} UNDOINFO;

extern UNDOREC *UndoDelete();
extern UNDOREC *UndoInsert();
extern unsigned UndoMaxCmds;   /* Max # of cmds that can be undone */
extern unsigned UndoBufLength;

/******************** STRUCTURE DEFINITIONS ******************/

/* The EdFunctions array is the main command-dispatch table for ME */
typedef struct edfunctions
{
  int  keynum;                  /* command "identifier" */
  char *funcname;               /* command name */
  int  (pascal *funcaddr)();    /* ptr to command */
} EDFUNCTIONS;
extern EDFUNCTIONS EdFunctions[];

typedef struct my_iobuf
{
  char *_ptr;   /* where the next char in the read buffer will come from */
  int   _cnt;   /* number of chars left in the read buffer */
  char *_base;  /* the read buffer */
  char  _flag;  /* any status info */
#ifdef UNIX
  int   _file;  /* the file descriptor for this file */
#else
  char  _file;  /* the file descriptor for this file */
#endif
  unsigned _bufsize;
} MY_FILE;

#define my_getc(f)  (--(f)->_cnt >= 0 ? (0xFF & *(f)->_ptr++) : my_filbuf(f))
#define MY_EOF 0xFF

/* The LINE structure contains per-line information */
typedef struct buf
{
#ifdef VM
  HANDLE text;          /* holds the actual text */
  HANDLE prev;          /* pointer to previous line */
  HANDLE next;          /* pointer to next line */
#else
  BYTE *text;           /* holds the actual text */
  struct buf *prev;     /* pointer to previous line */
  struct buf *next;     /* pointer to next line */
#endif /* VM */
  COLNUMBER numchars;   /* number of characters in line */
  int  numtext;         /* how many MAXCHARS blocks is text */
  WORD flags;           /* for future use - holds any marks */
#define LINE_MARKED        0x0001
#define IS_LINE_MARKED(p)  ((p)->flags & LINE_MARKED)
#define LINE_ALLOCED       0x0002
#define IS_LINE_ALLOCED(p) ((p)->flags & LINE_ALLOCED)
#define LINE_HAS_TABS      0x0010
#define DOES_LINE_HAVE_TABS(p) ((p)->flags &  LINE_HAS_TABS)
#define SET_LINE_HAS_TABS(p)   ((p)->flags |= LINE_HAS_TABS)
} LINE;

#ifndef VM
typedef  LINE   *LINEHHANDLE;
#endif


typedef struct mark     /* keeps track of where a marker is */
{
  char marktype;        /* NORMAL or RECT type mark   */
  char nummarks;        /* 0 if this mark is not set  */
  struct markpoint
  {
    HANDLE     mked_line;
    COLNUMBER  mked_col; /* column of marker within line */
    LINENUMBER linenum;  /* line number of marked line */
  } startmark, endmark;
} MARK;

typedef struct linemark
{
  LINENUMBER linesmarked;
  LINENUMBER firstlnum, lastlnum;
  HANDLE     firstmarked, lastmarked;
} LINEMARK;

typedef struct _bufinfo
{
  struct _bufinfo *next_buf;
#ifdef VM
  HANDLE firstline,
         lastline,
         currentline;
#else
  LINE   *firstline,
         *lastline,
         *currentline;
#endif /* VM */
  char   *filename;
  struct _window *window;
  LINENUMBER currlinenum,
         lastlnum;
  COLNUMBER save_col;           /* scr_col while it is not current, or 0 */
#ifdef OS2
  WORD   asy_lst_line_chnged;   /* <--(DON) */
#endif
  int    buf_id;
  BOOLEAN buf_modified;
  unsigned long changes;     /* of the text or marks. See show_changes(). */
  char   reference_count;    /* # of windows it occupies */
  LINEMARK linemark;
  MARK   mark;
  struct markpoint bookmarks[MAXMARKS];
  struct undoinfo *undo_info;	/* This struct is def'n in UNDO.C */
#ifdef UNIX
  WORD   file_flags;            /* how the file on disk looks */
#define FILE_IS_CRLF     0x0001 /* all lines end in CR LF, not only LF */
#define FILE_NO_FINAL_NL 0x0002 /* the last line has no line end */
#define FILE_EMPTY_LINE  0x0004 /* there was one line, and nothing in it */
  long   disk_size,             /* what the file was like when we read or */
         disk_sec, disk_nsec;   /*   wrote it; the size is -1 if none     */
  struct lostmark               /* bookmarks of deleted lines, for undo:  */
  {
    BOOLEAN is_lost;
    int     add;                /* 1 if the line starts after the char    */
    long    serial;             /* which char of the undo text it is      */
  } lostmarks[MAXMARKS];
#endif
} BUFINFO;


typedef struct _point
{
  int row, col;
} POINT;

typedef struct rect
{
  int  row1, col1;
  int  row2, col2;
} RECT;
RECT GetWindowRect(),
     RectUnion(),
     RectCreate();

typedef struct _window
{
  struct  _window  *next_window;
  POINT   top_corner;      /* physical screen corners */
  POINT   bot_corner;
  POINT   cursor;          /* row and column cursor positions */
  COLNUMBER left, right;   /* the column #'s at the sides */
#ifdef VM
  HANDLE  top, bottom;     /* pointers to the lines */
#else
  LINE    *top, *bottom;   /* pointers to the lines */
#endif /* VM */
  BUFINFO *buffer;
#ifdef VM
  HANDLE  savecl;          /* These two vars are needed if we are showing the */
#else
  LINE    *savecl;         /* These two vars are needed if we are showing the */
#endif /* VM */
  LINENUMBER savecln;      /* same buffer in multiple windows. See sync_both. */
  unsigned long shown_changes; /* 'changes' of the buffer when it was drawn */
  char    top_is_first;    /* the top line was the first one of the buffer */
  char    win_visible;
#define INVISIBLE  0
#define VISIBLE    1
  unsigned color;
  unsigned win_flags;
#define WIN_EXPLODED    0x0001
#define WIN_CHILD       0x0002
#define IS_CHILD_WIN(w) ((w)->win_flags & WIN_CHILD)
  unsigned win_id;
  char    image[MAX_SCREENLINES];
/* A macro can choose a buffer which the current window does not show. The  */
/* top and bottom lines of the window are then those of another buffer.     */
#define WIN_SHOWS_BUFFER() (CurrWindow->buffer == CurrBuffer)
#define MAKE_LINE_BAD(row) set_image_bad(CurrWindow,row,row)
#define MAKE_WINDOW_BAD()  set_image_bad(CurrWindow,CurrWindow->top_corner.row,CurrWindow->bot_corner.row)
#define END_OF_WIN_BAD()   set_image_bad(CurrWindow,scr_row,CurrWindow->bot_corner.row)
#define DRAW_TO_EOW()      { END_OF_WIN_BAD();  refresh(); }
} WINDOW;

#ifdef UNIX
extern WORD FileFlags;          /* tells file_write() how to write the lines */
#endif

extern WINDOW *WindowList;
extern WINDOW *CurrWindow;
#define WINDOW_HEIGHT(w)     ((w)->bot_corner.row - (w)->top_corner.row + 1)
#define WINDOW_WIDTH(w)      ((w)->bot_corner.col - (w)->top_corner.col + 1)

extern BUFINFO *BufferList;
extern BUFINFO *CurrBuffer;

extern int scr_row;
extern COLNUMBER scr_col;

typedef struct _image
{
  LINE   *line;
  WINDOW *window;
} IMAGE;

typedef struct _screen {
#ifdef UNIX
  int  width, length;
#else
  unsigned char width, length;     /* how many chars wide (lines long) the screen is */
#endif
} SCREEN;

typedef struct _retvalue
{
  int  rettype;
  union
  {
    int  intret;
    char *strret;
  } u;
} RETVALUE;


/***************** GLOBAL VARIABLE DEFINITIONS ******************/

extern int
    TEXTBLOCK,          /* a block of space allocated to a line */
    indentval;          /* column that indented line starts */

#ifdef VM
extern
HANDLE   currentline,
         firstline,
         lastline;
#else
extern
LINE     *currentline,
         *firstline,
         *lastline;
#endif

extern
BUFINFO  *PickBuffer[MAXPICKBUF];

extern char CurrPickNum;
extern char ShowPrompts;
extern char BufModified[];     /* YES if the buffer has been modified */
extern unsigned char CPU_ProtectMode;

extern LINENUMBER currlinenum, lastlnum;

extern char *currfile;         /* file name of the current file */
extern char *Copyright;        /* Copyright message as per US Govt */
extern char *MEPath;           /* The path to find all ME files */

extern MARK marker;
extern char marker_exists;     /* is there a marked line */

extern char
Hear_Bell,               /* should bell sound when user is prompted */
ErrorWait,               /* should we wait for keypress after an error?   */
show_status_line,        /* show status line for slow baud rates          */
insmode,                 /* default to insert mode     */
auto_backup,             /* write out .bak2 file ?     */
auto_indent,             /* automatic indentation      */
key_save,                /* save keystrokes ?          */
h_scroll,                /* of chars screen moves horizontally */
v_scroll,                /* of lines vertically when cursor off screen    */
GoFreeSpace,             /* YES if cursor can move past last char of line */
WantFreespaceCursor,     /* YES if we have a thicker cursor in free space */
debug;                   /* debugging switch for software testing         */

extern unsigned char tab_filler;         /* character to expand TABS into */
extern char UseRealTabs;
extern char inserting;
extern int  LastKeyPressed;/* the last raw key pressed (before decoding)  */
extern LINENUMBER  GlobalCount;  /* the repeat count for the current command*/
extern char GetRawInput;
extern char OnStatusLine; /* TRUE if user is being prompted for something */
extern char KbdRate,      /* Typeamatic repeat rate for AT keyboards      */
            KbdDelay;     /* Delay before starting a repeat */
extern char IdleKbdLoop;  /* TRUE if we idle-wait for keyboard input */

extern
char NumWindows,          /* are we in split screen mode ? */
     both,                /* do both windows contain same file */
     Backgrd,
     Foregrd,
     Color;

extern int  Highlite;     /* Should the current char be highlighted? */
extern char redo_status_line;   /* YES if status line is bad    */
extern char CAPTURING;    /* YES if are we capturing keystrokes */

/* what a recorded key does, for RecordCommand() */
#define REC_TEXT   0      /* it is put into the text             */
#define REC_CMD    1      /* an editor command                   */
#define REC_MACRO  2      /* a function of the user              */
#define REC_KEYS   3      /* another recording                   */
#define REC_NONE   4      /* nothing                             */

extern WINDOW window[];
extern SCREEN screen;
extern LINE   *dash;          /* line of dashes for window split   */

extern IMAGE  new_image[],    /* ptrs to lines in old screen image */
              old_image[];    /* ptrs to lines in new screen image */

extern int    Is_Interpreting;/* YES if we are doing a program   */
extern RETVALUE ReturnValue;  /* functions return status to interpreter */
extern char   RetValueSet;    /* YES if there is a return value waiting */

extern unsigned MouseHandle;

/************* Function definitions ***************/
#ifndef UNIX

char *strcat(),
     *strchr(),
     *strcpy(),
     *strndx(),
     *getenv();

FILE *fopen();
#else
char *strndx(), *strrndx();
#endif

#define    get_command()   ngetc()


#if defined(MSC) || defined(UNIX)
#define setmem(s, n, c)         memset(s, c, n)
#define movmem(src, dest, n)    memcpy(dest, src, n)
#endif


#if MSC || TC || defined(UNIX)
#include "decls.h"
#endif
