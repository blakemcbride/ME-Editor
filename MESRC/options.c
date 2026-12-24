/****************************************************************/
/* options.c - inits and changes various wpscribe options       */
/*                                                              */
/* (C) Copyright 1986  Marc Adler   All Rights Reserved         */
/****************************************************************/

#ifdef OS2
#include <os2.h>
#endif

#include <stdio.h>
#include <ctype.h>
#include <fcntl.h>
#include "defs.h"

#ifdef OS2
#include "backup.h"                   //DON
#endif


/*****************************************************************************/
/*                 GLOBAL EDITOR STATE VARIABLES                             */
/*****************************************************************************/

char *Copyright =
 "ME Editor  V 2.20 (C) Copyright 1986,1989  Marc Adler  All Rights Reserved";

char *MEPath = NULL;    /* subdirectory to search first (ME env variable) */

int scr_row;            /* current line of screen which cursor is at */
COLNUMBER scr_col;      /* current column of screen where cursor is  */

#ifdef VM
HANDLE   currentline,
         firstline,
         lastline;
#else
LINE     *currentline,
         *firstline,
         *lastline;
#endif /* VM */

unsigned EditorStateMap;/* bitmap for different editor states       */

char CurrPickNum = 0;   /* pick buffer to use for cutting & pasting */

LINENUMBER currlinenum, lastlnum;

char *currfile;         /* file name of the current file */

char marker_exists;     /* is there a marked line */
MARK marker;
MARK bookmark[26];      /* mark places in text to jump to */

char
insmode     = NO,        /* default to insert mode     */
auto_backup = YES,       /* write out .bak2 file ?     */
MakeBAKfile = YES,       /* create a backup of old file*/
key_save    = NO,        /* save keystrokes ?          */
auto_indent = YES,       /* automatic indentation      */
GoFreeSpace = YES,       /* TRUE if the cursor can move into free space */
ErrorWait   = YES,       /* TRUE if editor should wait for user ack on error */
AskForPutChoice = NO,    /* YES to prompt the user for type of PUT (i,p,o)   */
HighBitsOff = NO,        /* YES if we should strip WordStart high bits  */
EntabLine   = NO,        /* YES if blanks are changed to tabs on output */
Hear_Bell   = NO;

BOOLEAN OptUseMEPATH = YES;
BOOLEAN OptSaveDOSScreen = YES;


unsigned char tab_filler = ' ';  /* character to expand TABS into */
char  h_scroll= 40,      /* # of chars screen moves horizontally  */
      v_scroll= 0;       /* # of lines vertically when cursor off screen */
char  Tab_Increment = 8; /* number of columns between tab stops   */

extern unsigned UndoMaxCmds;
extern unsigned UndoBufLength;
extern BOOLEAN  UndoEnable;

extern int savelength;
extern SCREEN screen;
extern char   NoSnow;
extern char   ShiftAmt;

/* variables used by the interpreter */
char   RetValueSet = NO;
RETVALUE ReturnValue;

#ifdef OS2
unsigned char CPU_ProtectMode;      /* Real or protected mode indicator  DON */
#endif

typedef struct _opt
{
  char *optname;        /* 2 char symbol which option is referred to by */
  char *optptr;         /* pointer to the data */
  char is_numeric;      /* YES if the data is numeric, NO if alphabetic */
#define BOOL1     0
#define NUMERIC1  1
#define NUMERIC2  2
  char row, col;        /* row,col position on options menu (FF if not shown)*/
  char *text;           /* options menu text */
} OPTION;

OPTION options[] = {
  "hs", &h_scroll,     NUMERIC1,  4,  0,  "Horizontal scroll (hs)",
  "vs", &v_scroll,     NUMERIC1,  5,  0,  "Vertical scroll difference (vs)",

  "ta", &Tab_Increment,NUMERIC1,  7,  0,  "Tab stop every n columns (ta)",
  "tb", &tab_filler,   NUMERIC1,  8,  0,  "Filler for tabs (tb)",
  "rt", &UseRealTabs,  BOOL1,     9,  0,  "Use real tabs (rt)",
  "bt", &EntabLine,    BOOL1,     10, 0,  "Change blanks to tabs on output (bt)",
  "hb", &HighBitsOff,  BOOL1,     11, 0,  "Strip high bits  (hb)",

  "in", &insmode,      BOOL1,     4,  47, "Insert mode on (in)",
  "fs", &GoFreeSpace,  BOOL1,     5,  47, "Cursor go past eol (fs)",
  "fc", &WantFreespaceCursor, BOOL1, 6,  47, "Fat freespace cursor(fc)",
  "ai", &auto_indent,  BOOL1,     7,  47, "automatic indentation (ai)",
  "sh", &ShiftAmt,     NUMERIC1,  8,  47, "shift amt for blocks (sh)",
  "un", &UndoEnable,   BOOL1,     9,  47, "Undo off or on (un)",

  "bk", &MakeBAKfile,  BOOL1,     13, 0,  "Make a BAK file (bk)",
  "ab", &auto_backup,  BOOL1,     14, 0,  "Auto backup of file (ab)",
  "sv", (char*)&savelength,NUMERIC2,15,0, "# of keystrokes for save (sv)",

  "bl", &Hear_Bell,    BOOL1,     17, 0,  "Sound bell with prompts (bl)",
  "er", &ErrorWait,    BOOL1,     18, 0,  "Wait for keypress after error (er)",
  "pu", &AskForPutChoice, BOOL1,  19, 0,  "Prompt user on <PUT> command (pu)",

  "bg", &Backgrd,      NUMERIC1,  21, 0,  "Background color (bg)",
  "fg", &Foregrd,      NUMERIC1,  22, 0,  "Foreground color (fg)",
  "ns", &NoSnow,       BOOL1,     23, 0,  "Snow on CGA? (ns)",
  "kr", &KbdRate,      NUMERIC1,  21, 47, "Keyboard Rate (0-30) (kr)",
  "kd", &KbdDelay,     NUMERIC1,  22, 47, "Keyboard Delay (0-3) (kd)",

#ifdef OS2
  "bi", &AsyBkIntvl,   NUMERIC1,  11, 47, "Asyn. backup interval (bi)",
  "bb", (char*)&Ask4BufrSz,NUMERIC2,12,47,"Asyn. bkup bufr size (bb)",   
#endif

  "mp", &OptUseMEPATH, BOOL1,     13, 47, "Use MEPATH for reads (mp)",

  /* All vars that shouldn't appear on options menu should go below here */
  "uc", (char*)&UndoMaxCmds,  NUMERIC2,  0xFF,0,  NULL,
  "ul", (char*)&UndoBufLength,NUMERIC2,  0xFF,0,  NULL,
  "ks", &key_save,            BOOL1,     0xFF,0,  NULL,
  "ds", &OptSaveDOSScreen,    BOOL1,     0xFF,0,  NULL,
};
#define OPTSIZE    (sizeof(options) / sizeof(OPTION))

typedef struct _messages
{
  char row, col;
  char *text;
} MESSAGES;

MESSAGES OptionsMessages[] =
{
  1, 34,  "ME OPTIONS MENU",
  2,  4,  "Enter the 2-character parameter, a blank, the value, and press <ENTER>",
  3,  4,  "As an example, 'in y' turns insert mode on.",
  0,  0,  NULL
};

/* Option menu - clears screen, prints current setting & fetches new ones */
pascal option_menu()
{
#ifdef OS2
  TID threadID;    /* variable to hold asynchronous backup thread ID */
#endif

  ERASE;
  print_omenu();
  print_Ovalues();
  fetch_options();
  Color = (Backgrd << 4) | Foregrd;
  SetKbdSpeed();
  DrawAllWindows();          /* redraw the screen */

#ifdef OS2
  InitAsynBkupThd(&threadID);  /* initialize or set asynchronous backup parms */
#endif
}

pascal print_omenu()
{
  register OPTION *p;

  strdisp(0, 4, 80, Color, Copyright);
  print_messages(OptionsMessages);

  for (p = options;  p < options + OPTSIZE;  p++)
    if (p->row != 0xFF)
      strdisp(p->row, p->col, 80, Color, p->text);
}

print_messages(msgs)
  register MESSAGES *msgs;
{
  for (  ;  msgs->text;  msgs++)
    strdisp(msgs->row, msgs->col, 80, Color, msgs->text);
}  

/* Print_Ovalues - prints the current settings of the wp options */
pascal print_Ovalues()
{
  register OPTION *p;
  char buf[20];

  for (p = options;  p < options + OPTSIZE - 1;  p++)
  {
    if (p->row == 0xFF)
      continue;
    if (p->is_numeric == NUMERIC2)         
      sprintf(buf, "%-8d", * (unsigned *) p->optptr);    
    else if (p->is_numeric == NUMERIC1)
      sprintf(buf, "%-5d", *(p->optptr));      /* print a numeric char */
    else
      sprintf(buf, "%c", *(p->optptr) ? 'Y' : 'N');  /* print boolean  */
    strdisp(p->row, (p->col == 0) ? 40 : 75, 80, Color, buf);
  }
}


/* Fetch_options - read in the input from the user */
pascal fetch_options()
{
  char buf[50];

  SetTempStatusRow(screen.length, SAVE);

  while (getarg(buf, "option (<ESC> to return) : ", 50) && *buf)
    if (isalpha(*buf))
      if (!decode_options(buf))
        err("bad option");
      else
      {
        if (!strcmp(buf, "ta"))     /* decode_options() has cut off the value */
          init_tabs();              /* other options leave the tab stops alone */
        print_Ovalues();
      }

  SetTempStatusRow(0, RESTORE);
}

/* get_default_options - invoked on startup to read the config file */
pascal get_default_options()
{
  MY_FILE *f;
  char buf[MAXCHARS];
  BOOLEAN bHasTabs;

  MEPath = getenv("ME");

  if ((f = sysfile_open("CONFIG.ME", O_RDONLY)) == NULL)  return(NO);

  while (fgetline(f, buf, MAXCHARS, &bHasTabs) >= 0)
    decode_options(buf);

  my_close(f);
  init_tabs();
  return(YES);
}

/* decode_options - does the grunt work for decoding an option & value */
pascal decode_options(line)
  char *line;
{
  char *param, *s, value[80];
  unsigned nval, c;

  *value = '\0';                      /* in case the scan fails        */
  param = line;
  if ((s = span_chars(line)) != EOL)  /* move past the option letters  */
  {
    *s++ = '\0';                      /* make 'word' null-terminated   */
    if ((s = span_blanks(s)) != EOL)  /* move past the blanks, and     */
    {                                 /*  extract the value.           */
      strncpy(value, s, sizeof(value) - 1);
      value[sizeof(value) - 1] = '\0';
    }
  }

  strlwr(param);                      /* make strcmp case-insensitive  */
  c = tolower(*value);
  nval = (c == 'y') ? 1 : atoi(value);

  if (!strcmp(param, "tb") && !isdigit(c))
    nval = (c) ? c : ' ';
    
  return change_option(param, nval);
}

pascal change_option(param, nval)
  char *param;
  unsigned nval;
{
  register OPTION *p;

  if ((p = get_option(param)) == NULL)
    return NO;

  if (p->is_numeric == BOOL1)
  {
    if (nval == 'y')                 /* boolean option ?              */
      nval = 1;
    else if (nval == 'n')
      nval = 0;
    else if (nval > 255)
      nval = 1;
  }
  /* A number which does not fit must not turn into another one. Both colors */
  /*   share a byte.                                                          */
  else if (p->is_numeric == NUMERIC1 && nval >
           ((p->optptr == (char *) &Foregrd || p->optptr == (char *) &Backgrd) ? 15 : 255))
    return NO;

  if (p->is_numeric == NUMERIC2)
#ifdef OS2
    if (!strcmp(param, "bb"))       /* (<--DON) backup buffer special too */
      Ask4BufrSz = ValidateBkupBufrSz(nval) ;
    else
#endif
      * (unsigned *) p->optptr = nval;
  else
    *p->optptr = nval;
  if (p->optptr == &insmode)
    KeepInsmode();

  Color = (Backgrd << 4) | Foregrd;

  /*
    Do some checking...
  */
  h_scroll = max(h_scroll, 1);
  v_scroll = max(v_scroll, 0);
  Tab_Increment = max(Tab_Increment, 2);

  return (YES);
}


OPTION *pascal get_option(param)
  char *param;
{
  register OPTION *p;

  for (p = options;  p < options + OPTSIZE;  p++)  /* search for option */
    if (!strcmp(param, p->optname))
      return p;
  return NULL;
}

p_get_option(param)
  char *param;
{
  register OPTION *p;
  
  if ((p = get_option(param)) == NULL)
    return -1;
  else
    return (p->is_numeric == NUMERIC2) ? (*(unsigned*) p->optptr) : *p->optptr;
}
