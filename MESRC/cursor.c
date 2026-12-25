/****************************************/
/* cursor.c -                           */
/* routines to handle cursor movements  */
/*                                      */
/* (C) Copyright 1986  Marc Adler       */
/*              All Rights Reserved     */
/****************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"


/* abs_cursor_goto - position cursor at (row, col) without testing windows */
pascal abs_cursor_goto(row, col)
  register int row, col;
{
  if (col <= 0) col = 1;
  scrnpos(row-1, col-1);
}

/* cursor_goto - position cursor at (row, col) with offset at current window */
pascal cursor_goto(row, col)
  register int row, col;
{
  extern unsigned MouseHandle;

#ifdef PALMER
#ifdef NOTDEF
  if (Is_Interpreting)
  {
    /* Palmer likes to make the cursor disappear when executing a macro.
       This isn't so great for interactive macros.
    */
    abs_cursor_goto(screen.length+2,0);
    goto end;
  } 
#endif
#endif

  /* This is to guard against the case where RESTORE_CURSOR is called */
  /*  from message() & err() when there is an ME startup error.       */
  
  if (!CurrWindow)
  {
    abs_cursor_goto(row, col);
    return;
  }

#ifdef PALMER
  /* Check if we are in free space, and if so, show the 'virtual' cursor */
  if (GoFreeSpace && infreespace(currentline,col))
  {
    freespace_curson();
    scr_col = col;
  }
  else
  {
    freespace_cursoff();
    scr_col = col = linecol(currentline, lineidx(currentline, col));
  }
#endif

#ifdef PALMER
  if (CurrBuffer->window && (CurrBuffer->window->win_visible)) 
  {
#endif
  if (col <= 0)         /* safety first!!! */
    scr_col = col = 1;
  if (col > CurrWindow->right)
    horizontal_scroll(1);
  else if (col < CurrWindow->left)
    horizontal_scroll(0);

  scrnpos(row = row - 1, col = col - CurrWindow->left + CurrWindow->top_corner.col);
#ifdef NOTDEF
  if (MouseHandle)
    MOUSE_SetPos(col * 8, row * 8);
#endif
#ifdef PALMER
  }
end: 
  ;
#endif
}

/* set_scr_col - sets the cursor column to col */
pascal set_scr_col(col)
  COLNUMBER col;
{
  cursor_goto(scr_row, scr_col = col);
#ifdef PALMER
  fix_cursor(); 
#endif
}


/* up - does the <UP> command */
pascal up()
{
  register WINDOW *w = CurrBuffer->window;
  LINE *pLine;

  if (currentline == firstline)
  {
    if (!w || scr_row == w->top_corner.row)  /* at the top of the screen */
    {
      gen_int_return(NO);
      return(NO);
    }
    scr_row--;
    goto a;
  }

  UndoGoto(CurrBuffer, currlinenum, scr_col);

  /* See if we should scroll the screen */
  if (w && --scr_row < w->top_corner.row)
  { /* we're past top of screen */
    scr_row = w->top_corner.row;            /* reset scr_row to TOP     */
    if (w->win_visible && w->top != CurrBuffer->firstline)
    {
      vscroll(w->top_corner.col, w->top_corner.row-1,
              w->bot_corner.col, w->bot_corner.row-1, -1);

      MEM_DEREF_LINE(pLine, w->top);
      print(w->top = pLine->prev, w->top_corner.row - 1, w);
      if (w->bottom && !is_on_screen(w->bottom))     /* If the bottom line scrolled off  */
      {
        MEM_DEREF_LINE(pLine, w->bottom);
        w->bottom = pLine->prev;        /* the screen, reset it to the prev */
      }
    }
  }
  currlinenum--;
#ifdef VM
  MEM_DEREF_LINE(pLine, currentline);
  currentline = pLine->prev;
#else
  currentline = currentline->prev;
#endif /* VM */
  fix_cursor();
a:gen_int_return(YES);
  return(YES);
}

/* down - does the <DOWN> command */
pascal down()
{
  register WINDOW *w = CurrBuffer->window;
  LINE *pLine;

  if (currentline == lastline)
  {
    gen_int_return(NO);
    return(NO);
  }

  UndoGoto(CurrBuffer, currlinenum, scr_col);

  if (w && ++scr_row > w->bot_corner.row)     /* past the bottom of screen */
  {
    scr_row--;
    w->top = getnext(currentline, (LINENUMBER) -(scr_row-w->top_corner.row-1));
    if (w->win_visible)
    {
      vscroll(w->top_corner.col, w->top_corner.row-1,
              w->bot_corner.col, w->bot_corner.row-1,
              1);
      MEM_DEREF_LINE(pLine, w->bottom);
      if (pLine && pLine->next)
        print(w->bottom = pLine->next, w->bot_corner.row - 1, w);
    }
    scr_row = w->bot_corner.row;
  }
  currlinenum++;
#ifdef VM
  MEM_DEREF_LINE(pLine, currentline);
  currentline = pLine->next;
#else
  currentline = currentline->next;
#endif /* VM */
  fix_cursor();
  gen_int_return(YES);
  return(YES);
}

/* right - does the <RIGHT> command */
pascal right()
{
  MEM_DEREF_LINE(LINE *pCL, currentline);

  UndoGoto(CurrBuffer, currlinenum, scr_col);

#ifdef PALMER
  /* The first statement will not let the cursor move to the next column
     when we are typing text at the end of a line. Comment this out.
  */
/*if (infreespace(currentline,scr_col+1))*/
  if (!GoFreeSpace && scr_col >= linecol(currentline, pCL->numchars))
#else
  if (!GoFreeSpace && scr_col >= pCL->numchars + 1)
#endif
  {
    if (down())                 /* the last line has no next one to go to */
    {
      beg_of_line();
      gen_int_return(YES);
    }
  }
#ifdef PALMER
  else if (scr_col > linecol(currentline, pCL->numchars))
#else
  else if (scr_col > pCL->numchars + 1)
#endif
  {
    ++scr_col;
    gen_int_return(!(currentline == lastline));
  }
  else
  {
    next_col();
    gen_int_return(YES);
  }

  RESTORE_CURSOR;
}

/* next_col - goes behind the character at the cursor, but not to another line */
pascal next_col()
{
  scr_col = linecol(currentline, lineidx(currentline, scr_col) + 1);
  RESTORE_CURSOR;
}

/* left - does the <LEFT> command */
pascal left()
{
  UndoGoto(CurrBuffer, currlinenum, scr_col);

#ifdef PALMER
  if (scr_col == 1)
#else
  if (--scr_col < 1)                         /* past the left margin */
#endif
  {
    if (currlinenum > 1)
    {
      up();                                  /* go to the end of the */
      end_of_line();                         /* previous line of text*/
    }
  }
  else
  {
#ifdef PALMER
    --scr_col;
    fix_cursor(); 
#endif
    gen_int_return(YES);
  }
  RESTORE_CURSOR;
}


/* beg_of_line - does the <BEG OF LINE> command */
pascal beg_of_line()
{
  UndoGoto(CurrBuffer, currlinenum, scr_col);

  set_scr_col(1);
}

/* end_of_line - does the <END OF LINE> command */
pascal end_of_line()
{
  MEM_DEREF_LINE(LINE *pCL, currentline);

  UndoGoto(CurrBuffer, currlinenum, scr_col);

#ifdef PALMER
  set_scr_col(linecol(currentline, pCL->numchars));
#else
  set_scr_col(pCL->numchars + 1);
#endif
}

/* home - does the <HOME> command */
pascal home()
{
#ifdef VM
  LINENUMBER ln; 
  HANDLE   hLine; 

  if (!WIN_SHOWS_BUFFER())
  {
    go_firstline();
    return;
  }

  UndoGoto(CurrBuffer, currlinenum, scr_col);

  for (ln = 0, hLine = CurrWindow->top;  hLine && hLine != currentline;  ln++)
  {
    MEM_DEREF_LINE(LINE *pLine, hLine);
    hLine = pLine->next; 
  }
  if (!hLine)           /* a macro has put the current line above the top */
  {
    CurrWindow->top = currentline;
    ln = 0;
  }
  set_new_cl(CurrWindow->top, currlinenum - ln, 1, YES);
#else
  LINE *p = CurrWindow->top;
  set_new_cl(p, cl_to_cln(p), p->text, YES);
#endif /* VM */
}

/* go_bottom - does the <BOTTOM> command */
pascal go_bottom()
{
#ifdef VM
  LINENUMBER ln; 
  HANDLE   hLine; 

  UndoGoto(CurrBuffer, currlinenum, scr_col);

  if (!WIN_SHOWS_BUFFER())
  {
    set_new_cl(lastline, lastlnum, 1, YES);
    return;
  }

  for (ln=0, hLine=currentline;  hLine && hLine != CurrWindow->bottom;  ln++)
  {
    MEM_DEREF_LINE(LINE *pLine, hLine);
    hLine = pLine->next; 
  }
  if (!hLine)           /* a macro has put the current line below it */
  {
    CurrWindow->bottom = currentline;
    ln = 0;
  }
  set_new_cl(CurrWindow->bottom, currlinenum + ln, 1, YES);
#else
  LINE *p = CurrWindow->bottom;
  set_new_cl(p, cl_to_cln(p), p->text, YES);
#endif /* VM */
}

/* go_firstline - does the <GOTO FIRSTLINE> command - sets cl to line 1 */
pascal go_firstline()
{
  UndoGoto(CurrBuffer, currlinenum, scr_col);

#ifdef VM
  set_new_cl(firstline, (LINENUMBER) 1, (COLNUMBER) 1, YES);
#else
  set_new_cl(firstline, 1, firstline->text, YES);
#endif /* VM */
}

/* go_lastline - does the <GOTO LASTLINE> command - sets cl to last line */
pascal go_lastline()
{
#ifdef VM
  MEM_DEREF_LINE(LINE *pL, lastline);
  UndoGoto(CurrBuffer, currlinenum, scr_col);
  set_new_cl(lastline, lastlnum, pL->numchars + 1, YES);
#else
  UndoGoto(CurrBuffer, currlinenum, scr_col);
  set_new_cl(lastline, lastlnum, lastline->text + lastline->numchars, YES);
#endif /* VM */
}


pascal GotoNextScreen()
{
  UndoGoto(CurrBuffer, currlinenum, scr_col);

  go_screen(1);
}

pascal GotoPrevScreen()
{
  UndoGoto(CurrBuffer, currlinenum, scr_col);

  go_screen(0);
}


/* go_screen - does the <+SCREEN> and <-SCREEN> commands */
pascal go_screen(dir)
  int dir;  /* 1 for forward, 0 for backwards */
{
#ifdef VM
  HANDLE   cl;
#else
  register LINE *cl;
#endif
  register int    n;
  LINENUMBER cln;
  extern   char   v_scroll;
#ifdef PALMER
  COLNUMBER oldscrcol=scr_col;
#endif

  n = CurrWindow->bot_corner.row - CurrWindow->top_corner.row + 1;
  if (n > v_scroll)  n -= v_scroll; /* adjust # of lines to move */
  if (!dir) n = -n;
  cl = getnext(currentline, (LINENUMBER) n); /* find the line (+-) screenful away   */
#ifdef VM

  if ((cln = currlinenum + n) < 1)
    cln = 1;
  else if (cln > lastlnum)
    cln = lastlnum;
  set_new_cl(cl, cln, 1, NO);                   /* and go to it */
  if (WIN_SHOWS_BUFFER() && !is_on_screen(currentline))
  {
    CurrWindow->top = getnext(currentline, 
                        (LINENUMBER) CurrWindow->top_corner.row - scr_row);
    DrawOneWindow(CurrWindow, YES);
  }
#else
  set_new_cl(cl, cl_to_cln(cl), cl->text, YES);            /* and go to it */
#endif /* VM */

#ifdef PALMER
  cursor_goto(scr_row = is_on_screen(currentline), oldscrcol);
  fix_cursor();
#endif
}


/* fix_cursor - make sure cursor ends up in a valid place after moving it */
pascal fix_cursor()
{
#ifdef VM
  LINE *pCl;
  char *pText;
#endif /* VM */

  /* Fix the cursor if we're before the left margin, after  */
  /* the right margin, or in the middle of a tab.           */
#ifdef PALMER

  if (scr_col < 1)
    beg_of_line();
  else if (!infreespace(currentline, scr_col))
    scr_col = linecol(currentline, lineidx(currentline, scr_col));
  else if (!GoFreeSpace)
  {
    MEM_DEREF_LINE(pCl, currentline);
    if (scr_col > linecol(currentline, pCl->numchars))
      end_of_line();
  }

#else

  if (scr_col < 1)
    set_scr_col(1);
  else if (!GoFreeSpace &&
          (MEM_DEREF_LINE(pCl,currentline)) && (MEM_DEREF(pText,pCl->text)) &&
          (!pText[scr_col-1] || scr_col > pCl->numchars + 1))
    end_of_line();

#endif /* PALMER */

  RESTORE_CURSOR;
}


/* nextword - moves forward from pos until we find next word */
pascal nextword()
{
  register char *pos;
#ifdef VM
  HANDLE newcl;
  LINE   *pNewCl;
  char   *pText;
#else
  register LINE *newcl;
#endif /* VM */
  LINENUMBER    newcln;   /* saves pos if no more words */

#ifdef VM
   MEM_DEREF_LINE(LINE *pCL, currentline);
#endif /* VM */

  pos = abs_pos(currentline, scr_col);
  newcln = currlinenum;
  newcl = currentline;
#ifdef VM
  MEM_DEREF_LINE(pNewCl, newcl);
#endif /* VM */

  UndoGoto(CurrBuffer, currlinenum, scr_col);

#ifdef NOTDEF
  if ((pos = span_alnum(pos)) == EOL)
#else
  if ((pos = MoveToDelimiter(pos)) == EOL)
#endif
  {
#ifdef VM
    if ((newcl = pCL->next) == NULL)
#else
    if ((newcl = currentline->next) == NULL)
#endif /* VM */
    {
a:    gen_int_return(NO);
      return;
    }
    else {
#ifdef VM
      MEM_DEREF_LINE(pNewCl, newcl);
      MEM_DEREF(pos, pNewCl->text);  newcln++;
#else
      pos = newcl->text;  newcln++;
#endif /* VM */
    }
  }

#ifdef NOTDEF
  while ((pos = span_notalnum(pos)) == EOL)
#else
  while ((pos = MovePastDelimiter(pos)) == EOL)
#endif
  {
#ifdef VM
    MEM_DEREF_LINE(pNewCl, newcl);
    if ((newcl = pNewCl->next) == NULL)
      goto a;
    else {
      MEM_DEREF_LINE(pNewCl, newcl);
      MEM_DEREF(pos, pNewCl->text);  newcln++;
    }
#else
    if ((newcl = newcl->next) == NULL)
      goto a;
    else {
      pos = newcl->text;  newcln++;
    }
#endif /* VM */
  }

  /* update screen */
#ifdef VM
  MEM_DEREF(pText, pNewCl->text);
  set_new_cl(newcl, newcln, pos - pText + 1, YES);
#else
  set_new_cl(newcl, newcln, pos, YES);
#endif /* VM */
  gen_int_return(YES);
}

pascal prev_word()
{
  register char *pos;
#ifdef VM
  HANDLE newcl = currentline;
  LINE   *pNewCL;
#else
  register LINE *newcl = currentline;
#endif /* VM */
  LINENUMBER newcln = currlinenum;
  int moved  = NO;  /* TRUE if we backed up past the EOL before scanning */
  extern char *WordDelimiters;
  char   *pText;

  MEM_DEREF_LINE(LINE *pCL, currentline);

  UndoGoto(CurrBuffer, currlinenum, scr_col);
 
  pos = abs_pos(currentline, scr_col);

  /* In case we're at or past the end of line, move to the last character*/
#ifdef PALMER
  if (!*pos || infreespace(currentline,scr_col))
#else
  if (!*pos || scr_col > pCL->numchars + 1)
#endif
  {
    end_of_line();
    pos = abs_pos(currentline, scr_col);
    MEM_DEREF(pText, pCL->text);
    if (pos > pText)            /* there is nothing before an empty line */
      pos--;
    moved = YES;
  }

  /* If we're already at the start of a word, move into the blank area */
  MEM_DEREF(pText, pCL->text);
  if (!moved && pos > pText && WordDelimiters[*(pos-1)])  pos--;

  /* Make sure that we don't get trapped at the beginning of the line */
  if (pos <= pText && !moved)
  {
#ifdef VM
    if ((newcl = pCL->prev) == (HANDLE) NULL)
#else
    if ((newcl = newcl->prev) == NULL)
#endif /* VM */
    {
a:    gen_int_return(NO);
      return;
    }
    else {
#ifdef VM
      MEM_DEREF_LINE(pNewCL, newcl);
      MEM_DEREF(pText, pNewCL->text);
      pos = cmax(pText + pNewCL->numchars - 1, pText);
#else
      pos = cmax(newcl->text + newcl->numchars - 1, newcl->text);
#endif /* VM */
      newcln--;
    }
  }

#ifdef VM
  MEM_DEREF_LINE(pNewCL, newcl);
  MEM_DEREF(pText, pNewCL->text);

  /* Move back past whitespace and word delimiters */
#ifdef NOTDEF
  while (!*pos || (pos = back_notalnum(pos, pText)) == EOL)
#else
  while (!*pos || (pos = BackPastDelimiter(pos, pText)) == EOL)
#endif
  {
    if ((newcl = pNewCL->prev) == NULL)
      goto a;
    else {
      MEM_DEREF_LINE(pNewCL, newcl);
      MEM_DEREF(pText, pNewCL->text);
      pos = cmax(pText + pNewCL->numchars - 1, pText);
      newcln--;
    }
  }
#else
  while (!*pos || (pos = back_notalnum(pos, newcl->text)) == EOL)
    if ((newcl = newcl->prev) == NULL)
      goto a;
    else {
      pos = cmax(newcl->text + newcl->numchars - 1, newcl->text);
      newcln--;
    }
#endif /* VM */

#ifdef VM
#ifdef NOTDEF
  if ((pos = back_alnum(pos, pText)) == EOL)
#else
  if ((pos = BackToDelimiter(pos, pText)) == EOL)
#endif
    pos = pText;
#else
  if ((pos = back_alnum(pos, newcl->text)) == EOL)
    pos = newcl->text;
#endif /* VM */
  else
    pos++;

#ifdef VM
  set_new_cl(newcl, newcln, pos - pText + 1, YES);
#else
  set_new_cl(newcl, newcln, pos, YES);
#endif /* VM */

  gen_int_return(YES);
}

pascal next_para()
{
#ifdef VM
  HANDLE hLine = currentline;
  register LINE *p;
#else
  register LINE *p   = currentline;
#endif /* VM */
  LINENUMBER newcln = currlinenum;

  UndoGoto(CurrBuffer, currlinenum, scr_col);

  /* if already at the start of a paragraph, move down a line */

#ifdef VM
  if (is_all_blanks(hLine))
  {
    MEM_DEREF_LINE(p, hLine);
    hLine = p->next;  newcln++;
  }
#else
  if (is_all_blanks(p))
  {
    p = p->next;  newcln++;
  }
#endif /* VM */

#ifdef VM
  for (  ;  hLine && !is_all_blanks(hLine);  MEM_DEREF_LINE(p,hLine), hLine=p->next)
    newcln++;                  /* get to next blank line, if any */
  if (hLine == NULL) goto bad;
#else
  for (  ;  p && !is_all_blanks(p);  p = p->next)
    newcln++;                  /* get to next blank line, if any */
  if (p == NULL) goto bad;
#endif /* VM */

#ifdef VM
  for (  ;  hLine && is_all_blanks(hLine);  MEM_DEREF_LINE(p,hLine), hLine=p->next)
    newcln++;                  /* span all blanks lines */
#else
  for (  ;  p && is_all_blanks(p);  p = p->next)
    newcln++;                  /* span all blanks lines */
#endif /* VM */

#ifdef VM
  if (hLine)
  {
    char *pText;
    COLNUMBER col;

    MEM_DEREF_LINE(p, hLine);
    MEM_DEREF(pText, p->text);
    col = span_blanks(pText) - pText + 1;
    set_new_cl(hLine, newcln, col, YES);
    gen_int_return(YES);
  }
#else
  if (p != NULL)
  {
    set_new_cl(p, newcln, span_blanks(p->text), YES);
    gen_int_return(YES);
  }
#endif /* VM */
  else
bad:
    gen_int_return(NO);
}

pascal prev_para()
{
#ifdef VM
  HANDLE hLine = currentline;
  LINE   *p;
#else
  register LINE *p = currentline;
#endif /* VM */
  LINENUMBER newcln = currlinenum;

  UndoGoto(CurrBuffer, currlinenum, scr_col);

  /* if at top of paragraph, move to the blank */
#ifdef VM
  if (!is_all_blanks(hLine)) {
    MEM_DEREF_LINE(p, hLine);
    hLine = p->prev;  newcln--;
  }
#else
  if (!is_all_blanks(p)) {
    p = p->prev;  newcln--;
  }
#endif /* VM */

#ifdef VM
  for (  ;  hLine && is_all_blanks(hLine);  MEM_DEREF_LINE(p,hLine), hLine=p->prev)
    newcln--;   /* span all blanks lines */
  if (hLine == NULL)
#else
  for (  ;  p && is_all_blanks(p);  p = p->prev)
    newcln--;   /* span all blanks lines */
  if (p == NULL)
#endif /* VM */
  {
    gen_int_return(NO);
    return;  /* no more paragraphs */
  }

#ifdef VM
  for ( ;  hLine && !is_all_blanks(hLine);  MEM_DEREF_LINE(p,hLine), hLine=p->prev)
    newcln--;   /* get to next blank line, if any */
#else
  for ( ;  p && !is_all_blanks(p);  p = p->prev)
    newcln--;   /* get to next blank line, if any */
#endif /* VM */

#ifdef VM
  if (hLine == NULL)
  {
    char *pText;
    MEM_DEREF_LINE(p, firstline);
    MEM_DEREF(pText, p->text);
    set_new_cl(firstline, (LINENUMBER) 1, span_blanks(pText) - pText + 1, YES);
  }
  else
  {
    char *pText;
    MEM_DEREF_LINE(p, hLine);
    MEM_DEREF_LINE(p, hLine = p->next);
    MEM_DEREF(pText, p->text);
    set_new_cl(hLine, newcln+1, span_blanks(pText) - pText + 1, YES);
  }
#else
  if (p == NULL)
    set_new_cl(firstline, 1, span_blanks(firstline->text), YES);
  else
    set_new_cl(p->next, newcln+1, span_blanks(p->next->text), YES);
#endif /* VM */

  gen_int_return(YES);
}


/* Go_linenum - move directly to a particular line number */
pascal go_linenum()
{
#ifdef VM
  HANDLE h;
#endif /* VM */
  LINE *p;
  LINENUMBER i=0, num;
  char arg[15], *s = arg, negative = NO;
  char *bad_linenum_msg = "Illegal line number";

  if (!getarg(arg, "line number : ", 15))
  {
    gen_int_return(NO);
    return;
  }

  /* See if we wanted to go to a bookmark (user typed a letter) */
  if (isalpha(*s)) {
    gen_int_return(go_bkmk(*s));
    return;
  }

  switch (*s) {
        case '$' :  /* $ means to move to the last line of the file */
                    num = lastlnum;
                    if (*++s == '-') {  /* is $ part of a relative arg? */
                      negative = YES;
                      s++;
                    }
                    break;
        case '+' :  num = currlinenum;  s++; break;
        case '-' :  num = currlinenum;  s++; negative = YES; break;
        default  :  if (isdigit(*s))
                      num = 0;
                    else
                      goto badline;
  }

  i = atol(s);
  if (negative) i = -i;  /* had argument like "$-i" */
  if (num+i > lastlnum || num+i < 1)
  {
badline:
    err(bad_linenum_msg);
    gen_int_return(NO);
    return;
  }
  num = num + i;

  UndoGoto(CurrBuffer, currlinenum, scr_col);

#ifdef VM
  h = getnext(currentline, (LINENUMBER) num-currlinenum);
  set_new_cl(h, num, 1, YES);
#else
  p = getnext(currentline, (LINENUMBER) num-currlinenum);
  set_new_cl(p, num, p->text, YES);
#endif /* VM */
  gen_int_return(YES);
}

GotoLine(n)
  LINENUMBER n;
{
  LINE *p;

#ifdef VM
  HANDLE h;
  if ((h = getnext(firstline, n - 1)) != (HANDLE) NULL)
    set_new_cl(h, n, 1, YES);
#else
  if ((p = getnext(firstline, n - 1)) != NULL)
    set_new_cl(p, n, p->text, YES);
#endif /* VM */
}

/*****************************************************************************/
/*       THIS CODE IMPLEMENTS THE SAVE/RESTORE-POSITION MACRO COMMANDS       */
/*                                                                           */
/*  The positions are kept like bookmarks, so that they are right after     */
/*  lines were deleted or inserted, but behind the 26 which have a letter.   */
/*  The n-th position on the stack is always in the n-th of these places, in */
/*  the buffer where it was saved.                                           */
/*****************************************************************************/

int  PositionBuf[MAXPOSITIONS];  /* the id of the buffer which it is in */
int  NumPositions = 0;

pascal save_position()
{
  if (NumPositions >= MAXPOSITIONS)
    return;
  PositionBuf[NumPositions] = CurrBuffer->buf_id;
  _set_bookmark(MAXBOOKMKS + NumPositions++);
}

pascal restore_position(go_there)
  int go_there;     /* YES if we should perform the jump */
{
  int c;
  BUFINFO *b;

  if (NumPositions > 0)
  {
    b = find_buffer(PositionBuf[NumPositions - 1]);
    if (go_there && b && b != CurrBuffer)
      return;                                 /* keep it for its buffer */
    c = MAXBOOKMKS + --NumPositions;          /* pop a position    */
    if (b == NULL)
      return;
    if (go_there)
      _go_bookmark(c);                        /* move to position  */
    setmem(&b->bookmarks[c], sizeof(struct markpoint), 0);
  }
}

pascal clear_positions()
{
  while (NumPositions > 0)    /* call restore_position to do the work */
    restore_position(NO);
}
