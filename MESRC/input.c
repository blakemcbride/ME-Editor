/************************************************************************/
/* input.c  -  routines to get input from the keyboard (or input file)  */
/*             and routines to make periodic backups of keystrokes.     */
/*                                                                      */
/* (C) Copyright 1986  Marc Adler    All Rights Reserved                */
/*                                                                      */
/************************************************************************/

#include <stdio.h>
#include <fcntl.h>
#ifdef UNIX
#include <sys/types.h>
#include <sys/stat.h>
#else
#ifndef TC
#include <sys\types.h>
#endif
#include <sys\stat.h>
#endif
#include "defs.h"
#include "keys.h"

int  keycnt = 0;
int  savelength = 1000; /* after how many keystrokes should we save */

#define GETBUFSIZE 100
short *getbuf;   /* for putting back chars on the input stack */
#define ARGKEY   0x100     /* belongs to an argument of a command in a macro */
#define ARGEND   0x200     /* the '\r' behind such an argument               */
#define MACROKEY 0x400     /* put back by the macro function ungetc()        */
int  MAXBP;      /* max memory allocated to getbuf */
int  bp = -1;    /* current position in getbuf     */

int  LastKeyPressed;
char KeyIsArg = NO;             /* was the last key a character of an argument? */
char KeyIsMacros = NO;          /* did it come from ungetc() in a macro? */
char GetRawInput = NO;

extern char CAPTURING;    /* TRUE if capture keystrokes for a macro */
char CAPTURING = NO;
char BrkFound  = NO;
char IdleKbdLoop = YES;

/* init_getbuf - alloc's an area to receive push-backed characters */
pascal init_getbuf()
{
  getbuf = (short *) emalloc((MAXBP = GETBUFSIZE) * sizeof(short));
}

static put_back(c)
  int  c;
{
  if (++bp >= MAXBP)                    /* out of stack space  */
    getbuf = (short *) RE_ALLOC((char *) getbuf, &MAXBP, sizeof(short));
  getbuf[bp] = c;                       /* and push the char   */
}

/* nungetc - pushes on char onto the input stack */
pascal nungetc(c)
  int  c;
{
  put_back(c & 0xFF);
}

/* UngetMacroKey - the same for the macro function ungetc() */
pascal UngetMacroKey(c)
  int  c;
{
  put_back((c & 0xFF) | MACROKEY);
}

/* UngetKey - puts back the key which ngetc() has just returned */
pascal UngetKey(c)
  int  c;
{
  put_back((c & 0xFF) | (KeyIsArg ? ARGKEY : 0));
}

/* nungets - pushes a string back onto the input stack */
pascal nungets(s)
  register UCHAR *s;
{
  register UCHAR *t;

  for (t = s + strlen(s) - 1;  t >= s;  nungetc(*t--))  ;
}

/* PushArg - puts back an argument of a command, as if the user typed it */
pascal PushArg(s)
  UCHAR *s;
{
  int i;

  put_back(ARGEND | '\r');
  for (i = strlen(s) - 1;  i >= 0;  i--)
    put_back(ARGKEY | (s[i] & 0xFF));
}

/* EndArg - what we needed has been read, so drop the '\r' behind it, and */
/*   also what is left of the argument if 'all' is YES                    */
pascal EndArg(all)
  int  all;
{
  while (all && bp >= 0 && (getbuf[bp] & ARGKEY))
    bp--;
  if (bp >= 0 && (getbuf[bp] & ARGEND))
    bp--;
}

/* DropArgs - drops the arguments above 'base' which the command did not read. */
/*   What it, or a macro called by it, has put back lies above them and stays. */
pascal DropArgs(base)
  int  base;
{
  int i, j;

  for (i = j = base + 1;  i <= bp;  i++)
    if (!(getbuf[i] & (ARGKEY | ARGEND)))
      getbuf[j++] = getbuf[i];
  if (j <= bp)
    bp = j - 1;
}

/* ngetc - this is the main routine which reads in characters */
pascal ngetc()
{
  int  c;
  extern char KeyTable[];
  extern char OnStatusLine;

  /* See if there are characters in the internal character buffer   */
  KeyIsArg = KeyIsMacros = NO;
  if (bp >= 0)
  {
    KeyIsMacros = ((getbuf[bp] & MACROKEY) != 0);
    KeyIsArg = ((getbuf[bp] & ARGKEY) != 0);
    c = getbuf[bp--] & 0xFF;
  }

  /* Nothing in the push-back buffer - wait till a key is pressed!  */
  else
  {
    while (!(c = kb()))        /* wait until a char is ready        */
      print_shift_status(FALSE);

    LastKeyPressed = c;        /* Record the actual keystroke the   */
                               /* user pressed before we decode it. */

    /* The GetRawInput flag is ON while the editor is prompting a   */
    /* user on the status line. In this case, we must return the    */
    /* actual key that was pressed. Otherwise, decode the sucker!   */

    /* Do auto-backup only if we're not in the middle of a prompt   */
    if (!OnStatusLine && ++keycnt > savelength)
    {
      do_auto_backup();
      keycnt = 0;
    }

    if (CAPTURING)             /* are we defining a macro now?      */
    {
      capture(c);
      if (c == KEYMACRO)  capture(LastKeyPressed);
    }
  }
  return(c);
}

GetLastKey()
{
  return LastKeyPressed;
}

pascal raw_ngetc()
{
  int c;

  GetRawInput++;
  c = ngetc();
  GetRawInput--;
  return c;
}

/* flush_savebuf - called at exit - removes the .BK2 file */
pascal flush_savebuf()
{
  char fname[MAXCHARS + 8];

  if (auto_backup && currfile)                /* get rid of the .bk2 file */
  {
    strcpy(fname, currfile);
#ifndef UNIX    /* where "foo.c" and "foo.h" can both have a backup */
    drop_extension(fname);
#endif
    strcat(fname, ".bk2");
    unlink(fname);
  }
}


#ifndef OS2
/* do_auto_backup - writes file out to a bk2 file */
pascal do_auto_backup()
{
  if (!CurrBuffer->buf_modified || !auto_backup)
    return;

  message("doing auto backup", NO);
  MakeBK2file(CurrBuffer);
  CursorMsg_and_Restore();
}

pascal MakeBK2file(b)
  BUFINFO *b;
{
  char fname[MAXCHARS + 8];
  int  fd;

  strcpy(fname, b->filename);
#ifdef UNIX
  {
    extern HANDLE WriteEndLine;
    WriteEndLine = (HANDLE) NULL;
    FileFlags = b->file_flags;
  }
#else
  drop_extension(fname);
#endif
  strcat(fname, ".bk2");

  if ((fd = open(fname, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY,
                        S_IREAD | S_IWRITE)) >= 0)
  {
    file_write(fd, b->firstline);
    close(fd);
  }
}
#endif /* OS2 */


/* test_keyboard - executed when user presses <ALT> <F10>. This routine */
/*                 reads a character and echos its numeric value.       */
pascal test_keyboard()
{
   int  c;
   char buf[50];

   message("Testing keystrokes - press <ESC> to exit", NO);
   do
   {
     while ((c = kb()) == 0) ;
     sprintf(buf, "The keystroke value is %d", c);
     message(buf, NO);
   } while (c != ESC);
   fix_cursor();
   CursorMsg_and_Restore();
}

#define CAPS_SHIFT      0x40
#define NUM_SHIFT       0x20
#define SCROLL_SHIFT    0x10
#define DELAY           300

pascal print_shift_status(bMust)
{
#ifndef UNIX                    /* there is no way to find out the shift status */
  int  status = getshift();
  char statbuf[4];
  char save_high;
  static unsigned delay = DELAY;
  static char currstatus[4];
  
  if (bMust)
  {
    delay = 0;
  }

  if (--delay <= 0)
  {
    statbuf[0] = (status & CAPS_SHIFT)   ? 'C' : ' ';
    statbuf[1] = (status & SCROLL_SHIFT) ? 'S' : ' ';
    statbuf[2] = (status & NUM_SHIFT)    ? 'N' : ' ';
    statbuf[3] = '\0';
    if (bMust || strcmp(currstatus, statbuf))
    {
      strcpy(currstatus, statbuf);
      save_high = Highlite;
      REV_VIDEO;
      strdisp(screen.length, 77, 79, Color, statbuf);
      Highlite = save_high;
    }
    delay = DELAY;
  }
#endif
}

