/****************************************************************/
/* status.c - routines to manage the status line                */
/*              (messages and prompts)                          */
/*                                                              */
/* (C) Copyright 1986  Marc Adler     All Rights Reserved       */
/*                                                              */
/* HISTORY                                                      */
/* 7/6/87 - The horizontal divider between windows is now a     */
/*          status line. Added the routines Show_All_St_Lines(),*/
/*          _Cursor_msg().                                      */
/*                                                              */
/****************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"
#include "int.h"

char ShowPrompts = YES;     /* Turned off when executing a macro.     */
char OnStatusLine = NO;     /* Turned ON so ngetc() doesn't do backup */
int  PromptInsmode = -1;    /* insmode before the prompt, -1 if there is none */
BYTE StatusHelpKey = ALT_H;
                            /*   in the middle of status line input.  */
extern char KeyIsArg;
extern char putting;
extern char WordWrapOn;
extern char EightBitAccept;
extern char ClrToEOL;

#define stat_print(s) ClrToEOL++,\
                      strdisp(CurrWindow->bot_corner.row,\
                              CurrWindow->top_corner.col,\
                              CurrWindow->bot_corner.col,\
                              CurrWindow->color,s),\
                      ClrToEOL--


/* Show_All_Status_Lines - display the status lines for all visible windows */
pascal Show_All_Status_Lines()
{
  register WINDOW *w;
  
  for (w = WindowList;  w;  w = w->next_window)
    if (w->win_visible)
      _Cursor_msg(w);
}

/* Cursor_msg - print file info of the current window on user-line */
pascal Cursor_msg()
{
  _Cursor_msg(CurrWindow);
  print_shift_status(TRUE);
}

pascal CursorMsg_and_Restore()
{
  /* 
     If we're in HELP or a similar full-screen op, don't show *all*
     of the status lines, as the screen will get messed up.
  */
  if (!IS_STATE(IN_HELP))
    Show_All_Status_Lines();
  RESTORE_CURSOR;
}

pascal _Cursor_msg(w)
  register WINDOW *w;
{
  char buf[MAXCHARS];
  COLNUMBER col;
  LINENUMBER cln, lln;
  register BUFINFO *b = w->buffer;

  /* If we are in the middle of a <PUT> operation, don't write anything */
  /* The same goes for a pop-up window made by create_window().         */
#ifdef PALMER
  /*
    If we don't print the status line when interpreting, then when we
    execute macros which interactively split the window (like SRCHLIST),
    there will be no dividing line between the windows.
  */
  if (putting || IS_CHILD_WIN(w) /*|| Is_Interpreting*/) 
#else
  if (putting || IS_CHILD_WIN(w))
#endif
    return;

  /* If we are printing the current window's status line, then we must  */
  /* fetch the current col, line num, and last line num from the global */
  /* variables since the buffer-specific copies may not be updated yet. */
  if (w == CurrWindow)
  {
    col = scr_col;
    cln = currlinenum;
    lln = lastlnum;
  }
  else
  {
    col = w->cursor.col;
    cln = b->currlinenum;
    lln = b->lastlnum;
  }

  /* Format the status line for output */
  if (WINDOW_WIDTH(w) < screen.width)
    sprintf(buf, "file:%.900s", CAPTURING ? "RECORDING KEYS" : b->filename);
  else
    sprintf(buf, "col:%3d  line %4ld of %4ld  mode:%c%c%d%c%c file:%.900s",
           col, cln, lln,
           (insmode) ? 'I' : 'O',
           b->buf_modified ? '*' : ' ',
           CurrPickNum,
           WordWrapOn ? 'W' : ' ',
           EightBitAccept ? '8' : ' ',
           CAPTURING ? "RECORDING KEYS" : b->filename);

  /* Blast the status line to the screen */
  REV_VIDEO;
  ClrToEOL++;
  strdisp(w->bot_corner.row, w->top_corner.col,
                     w->bot_corner.col + (w->bot_corner.col < screen.width-1),
                     w->color, buf);
  ClrToEOL--;
  Rev_VIDEO_OFF;
}


/* message - print a message on user-line */
pascal message(msg, restore)
  char *msg;
  int  restore;       /* YES if the cursor should return to prev location */
{
  int  bott_row = /*(CurrWindow) ? CurrWindow->bot_corner.row+1 :*/ screen.length+1;

  if (!ShowPrompts) return;

  if (!restore && Hear_Bell) SoundBeep();
  abs_cursor_goto(bott_row, 1);
  REV_VIDEO;
  ClrToEOL++;
  strdisp(bott_row-1, 0, screen.width-1,
                                (CurrWindow) ? CurrWindow->color : 0x07, msg);
  ClrToEOL--;
  Rev_VIDEO_OFF;
  if (restore)
    /* If 'er' param is OFF, we should leave the msg and restore the cursor */
    /* CursorMsg_and_Restore(); */
    RESTORE_CURSOR;
  else
    abs_cursor_goto(bott_row, strlen(msg)+1);
}

/* err - print message on user-line and wait for response */
pascal err(msg)
  char *msg;
{
  char buf[MAXCHARS];
  int  c;

  if (!ShowPrompts) return;

  strncpy(buf, msg, sizeof(buf) - 40);
  buf[sizeof(buf) - 40] = '\0';
  if (ErrorWait)
    strcat(buf, " -- type anything to continue");
#ifdef NOTDEF         /* If bells are not annoying to you, undef this part. */
  else
    SoundBeep();      /* At least warn the user that he goofed with a BELL. */
#endif
  message(buf, !ErrorWait);  /* If not waiting, return cursor to position.  */
  KbdFlush();         /* Flush keystrokes */
  while (!(c = kb()));/* Make the user hit a key to continue processing.    */
  if (!ErrorWait)     /* If we shouldn't wait, then the key that the user   */
  {
#ifdef NOTDEF
    if (c == '\r')  c = '\n';
#endif
    nungetc(c);       /*  presses is considered to be the next command.     */
    if (CAPTURING)  capture(c);
  }
  if (currfile)       /* If we are here cause of a startup execerror, don't */
  {                   /*  repaint the status line.                          */
    CursorMsg_and_Restore();
  }
}


/***************************** prompting routines ***************************/

/* choice - prompt the user for a yes/no answer and return 1 for yes */
int pascal choice(msg)
  char *msg;
{
  register int  c;
#ifdef PALMER
  static char lastchoice = 'n';
#endif

  OnStatusLine++;       /* disable auto backup */
  GetRawInput++;
  message(msg, NO);     /* print the prompting message */
  c = ngetc();          /* get a keystroke */
  EndArg(NO);
#ifdef PALMER
  if (c == '\r') c = lastchoice;
#endif
  CursorMsg_and_Restore();
  GetRawInput--;
  OnStatusLine--;       /* re-enable auto backup */
#ifdef PALMER
  lastchoice = c;
#endif
  return (c == 'y' || c == 'Y');
}


/* getarg - prompts the user for a response */
pascal getarg(arg, msg, num)
  char *arg, *msg;
  int  num;              /* get num chars at the most */
{
  int  i;

  message(msg, NO);
  REV_VIDEO;             /* turn on the highlighting */
  OnStatusLine++;        /* disable auto backup      */
  i = accept(arg, num);  /* get the user input       */
  OnStatusLine--;        /* re-enable auto backup    */
  Rev_VIDEO_OFF;         /* turn off the highlighting*/
  if (CurrWindow)        /* need this test, so getarg called from usage() */
    CursorMsg_and_Restore(); /* doesn't blow up when there's no CurrWindow */
  return(i);             /* return the number of characters accepted or 0 */
}

/* accept - get user input from status line - perform one-line editing */
pascal accept(arg, num)
  char *arg;            /* the buffer which receives the input    */
  int  num;             /* number of characters to accept at most */
{
  register int  c;
  register char *s, *b, *e;
  int  orig_row, orig_col;
  int  row, col;
  char old_insmode = insmode;
  char use_default_value = NO;
  int  retcode = YES;
  unsigned color = (CurrWindow) ? CurrWindow->color : 0x07;
  int  q = QueueHead();
  int  limit;
  int  old_prompt = PromptInsmode;

  GetRawInput++;
  if (PromptInsmode < 0)
    PromptInsmode = insmode;

  /* An arg length with a negative is a signal to use the string in */
  if (num < 0)            /* 'arg' as a default value for the input.*/
  {
    num = -num;                 /* get the correct number of chars  */
    use_default_value = YES;
  }
  else
    setmem(arg, num, 0);        /* clear out the input buffer to 0s */

  /* Leave room for the null at the end, unless we want only a character */
  limit = (num > 2) ? num - 1 : num;

  insmode = NO;
  cursize();

  scrnwhr(&row, &col);          /* save the original position     */
  orig_row = row;    orig_col = col;

  /* If we're prompting for a search pattern & the user responds, */
  /* we back up and erase the old pattern from the status line.   */
  if (use_default_value)
  {
    if (!*arg)                  /* If the default arg has nothing in it */
    {                           /*  or if we choose to type over it     */
noarg:
      setmem(arg, num, 0);      /*   then clear out the arg with nulls. */
      goto edit;
    }

    /* If the user hit <ENTER>, then use the default value in arg */
    if ((c = ngetc()) == '\r' && !KeyIsArg)
    {
      retcode = GETARG_USEOLD;
      goto bye;
    }


    UngetKey(c);

    /* If the user started typing something, then erase the previous arg */
    if (ShowPrompts)
    {
      scrnpos(orig_row, col = (orig_col -= strlen(arg)+1));
      REV_VIDEO;
      EREOL(color, screen.width-1);
    }
    goto noarg;
  }


edit:
  for (s = arg;  s < arg+limit && ((c = ngetc()) != '\r' || KeyIsArg);
                                                          scrnpos(row, col)) 
  {
    if (KeyIsArg)                     /* no key, but part of the text */
      goto typed;

    if (c == CTRL_D || c == ESC)      /* ^D means cancel command */
    {
      retcode = NO;
      goto bye;
    }

    if (c == BACKSPACE || c == _LEFT)
    {
      if (s > arg) {        /* if at start, ignore, else back up */
        col--;
        s--;
        if (c == BACKSPACE)
          goto delete_it;
      }
    }
    else if (c == _DELCHAR)
    {
delete_it:
      if (*s)                   /* if we're over a valid character, */
      {                         /*  then delete the sucker.         */
        shift_left(s, 1, 0);    
        scrnpos(orig_row, orig_col);
        EREOL(color, screen.width-1);
        strdisp(orig_row, orig_col, screen.width-1, color, arg);
      }
    }
    else if (c == _RIGHT)
    {
      if (*s)
      {
        s++;
        col++;
      }
    }
    else if (c == HOMEKEY)
    {
      s = arg;
      col = orig_col;
    }
    else if (c == END)
    {
      while (*s)  s++, col++;
    }
    else if (c == _INSCHAR)
    {
      insmode = !insmode;    /* toggle insert mode                */
      cursize();             /* change the size of the cursor     */
    }

    else if ((c == _UP || c == _DOWN) && num == 1)
      ;                       /* an old answer has no room in one letter */

    else if (c == _UP || c == _DOWN)
    {
      q = (c == _UP) ? QueuePrevElement(q) : QueueNextElement(q);
      strncpy(arg, QueueData(q), num);
      if (num > 1)
        arg[num-1] = '\0';
      scrnpos(orig_row, orig_col);
      EREOL(color, screen.width-1);
      strdisp(orig_row, col = orig_col, screen.width-1, color, arg);
      nungetc(END);     /* force cursor to move to the end */
      goto edit;
    }

    else if (c == StatusHelpKey)
    {
      char tmp[2];
      DATUM *d;
      extern int stacksp;
      int   save_stacksp = stacksp;

      if (num > 1)
        push(STRING, 0, arg);
      else
      {
        tmp[0] = tmp[1] = '\0';
        push(STRING, 0, tmp);
      }

      /*
        Run the status help hook. The hook function must return like this :
          string szArg;
          .....
          return szArg;
      */
      Rev_VIDEO_OFF;
      d = HookRun(EVENT_STATUSHELP);
      stacksp = save_stacksp;

      if (num > 1 && d && d->type == STRING && d->sval && *d->sval)
      {
        strncpy(arg, d->sval, num);
        arg[num-1] = '\0';
      }
      else
        retcode = NO;
      break;
    }

    else                     /* the user typed in a valid character */
    {
      if (c == _QUOTE)       /* user may want to put an ESCAPE    */
        c = ngetc();         /*  into the search string           */
typed:
      if (insmode && *s)     /* inserting? slide the other chars over */
      {
        if ((int) strlen(arg) >= limit)         /* no more room */
          continue;
        byteins(s, 1);
        if (ShowPrompts)
          strdisp(orig_row, orig_col, screen.width-1, color, arg);
      }
      if (ShowPrompts)
      {
        tty_outc(c, color);
        col++;
      }
      *s++ = c;
    }
  } /* for */

  if (s == arg+limit)       /* full, so the end of an argument was not read */
    EndArg(num > 1);

bye:
  if (c == '\r' && retcode != GETARG_USEOLD && num > 1)
    QueueAddCmd(arg);
  GetRawInput--;
  insmode = old_insmode;
  PromptInsmode = old_prompt;
  cursize();
  return(retcode);
}


/* getintarg - fetches an integer argument */
int pascal getintarg(c)
  char c;
{
  int n;

  OnStatusLine++;        /* disable auto backup      */
  nungetc(c);                /* put back digit on input for getnum  */
  message("number : ", NO);
  {
    LINENUMBER l = getnum();    /* get the actual number from the user */
    n = (l > 0x7FFFFFFF) ? -1 : (int) l;
  }
  CursorMsg_and_Restore();
  OnStatusLine--;        /* re-enable auto backup    */
  return(n);
}


/* getnum - get an integer from the terminal */
LINENUMBER pascal getnum()
{
  int  c;
  char num[MAXCHARS];
  register char *s;

  c = ngetc();
  s = num;

  if (isdigit(c)) {
    tty_outc(*s++ = c, CurrWindow->color);
    while ((isdigit(c=ngetc()) && s < num+MAXCHARS-1) || c == DELETE)
      if (c == DELETE)  {
        if (s > num)
        {
          BACK();        /* wipe out the deleted character */
          s--;
        }
      }
      else
        tty_outc(*s++ = c, CurrWindow->color);
  }

  *s = '\0';
  nungetc(c);
  return(atol(num));
}


/*********************************************************************/
/* Interface to the DOS Buffered-Input command. This code is here so */
/* command line editors such as DOSEDIT or (P)CED can be used. What  */
/* this gives you is a built-in history mechanism and synonyms.      */
/*********************************************************************/

#ifdef DOSINPUT

#include <dos.h>

pascal dos_input(arg, num)
  char *arg;
  int  num;
{
  char   buf[MAXCHARS];
  char   *bufp = buf;
  union  REGS r;
  struct SREGS segs;
  
  buf[0] = num;         /* The first byte should have the max # of chars */
  
  segread(&segs);       /* call the DOS input service */
  segs.ds = FP_SEG(bufp);
  r.x.dx = FP_OFF(bufp);
  r.x.ax = 0x0A00;
  intdosx(&r, &r, &segs);
  
  /* Copy the string */
  for (bufp = buf + 2;  (*t++ = *bufp++) != '\r';  )  ;
  *(arg-1) = '\0';
}
#endif /* DOSINPUT */


pascal SetTempStatusRow(newrow, mode)
  int  newrow,
       mode;
{

  static int  saved_row;
  
  if (mode == SAVE)
  {
    saved_row = CurrWindow->bot_corner.row;
    CurrWindow->bot_corner.row = newrow;
  }
  else  /* RESTORE */
    CurrWindow->bot_corner.row = saved_row;
}

/***************************************************************************/
/*                                                                         */
/*  COMMAND QUEUE ROUTINES - implements a simple command history queue     */
/*                                                                         */
/*      Commands for the ME Command Queue :                                */
/*                                                                         */
/*      <UP>          goes to the previous element in the queue            */
/*      <DOWN>        goes to the next element in the queue                */
/*      <CTRL END>    deletes all of the elements from the queue           */
/***************************************************************************/

#define CMDQUEUESIZE    16

typedef struct _cmdqueue
{
  int  qhead,
       qtail;
  int  maxelements;
  int  nelements;
  char **qdata;
} CMDQUEUE;

CMDQUEUE CommandQueue = 
{ 
  0,
  0,
  CMDQUEUESIZE,
  0,
  NULL,
};

void pascal InitCmdQueue()
{
  CommandQueue.qdata = (char **) emalloc(sizeof(char *) * CMDQUEUESIZE);
}

void near pascal QueueAddCmd(cmd)
  char *cmd;
{
  char *oldcmd;

  if ((oldcmd = CommandQueue.qdata[CommandQueue.qhead]) != NULL)
  {
    free(oldcmd);
  }
  CommandQueue.qdata[CommandQueue.qhead] = strsave(cmd);

  if (CommandQueue.nelements < CMDQUEUESIZE)
    CommandQueue.nelements++;

  CommandQueue.qhead = (CommandQueue.qhead + 1) % CMDQUEUESIZE;
  if (CommandQueue.qhead == CommandQueue.qtail)
    CommandQueue.qtail = (CommandQueue.qhead + 1) % CMDQUEUESIZE;
}

int near pascal QueueHead()
{
  return CommandQueue.qhead;
}

int near pascal QueuePrevElement(i)
{
  if (CommandQueue.nelements == 0)
    return 0;
  return (--i < 0) ? CommandQueue.nelements - 1 : i;
}

int near pascal QueueNextElement(i)
{
  if (CommandQueue.nelements == 0)
    return 0;
  return (i + 1) % CommandQueue.nelements;
}

char *near pascal QueueData(i)
{
  char *s = CommandQueue.qdata[i];
  return (s) ? s : "";
}

