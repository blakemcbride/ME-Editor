/*************************************************************************/
/* LINEMARK.C - routines for marking lines and operating on them         */
/*                                                                       */
/* (C) Copyright  1986   Marc Adler    All Rights Reserved               */
/*************************************************************************/

#include <stdio.h>
#include "defs.h"
#include "keys.h"

#define UNDO_BUF       9

#define NORMAL         0        /* type of pick operations */
#define RECT           1
#define PUSH           2


/* initlimemark - sets up the lime-mark structure in buffer b */
pascal initlinemark(b)
  BUFINFO *b;
{
  register LINEMARK *lm = &b->linemark;

  lm->linesmarked = 0;
  lm->firstlnum = 0x7FFFFFFFL;       /* set a bad range initially */
  lm->lastlnum  = 0;
}

/* recalc_linemarks - finds out which lines of the current buffer are marked. */
/*   The line numbers change when lines are inserted or deleted.              */
pascal recalc_linemarks()
{
  register LINEMARK *lm = &CurrBuffer->linemark;
  LINENUMBER ln;
  LINE   *p;
  HANDLE h;

  initlinemark(CurrBuffer);
  for (h = firstline, ln = 1;  h;  h = p->next, ln++)
  {
    MEM_DEREF_LINE(p, h);
    if (IS_LINE_MARKED(p))
    {
      if (lm->linesmarked++ == 0)
      {
        lm->firstlnum   = ln;
        lm->firstmarked = h;
      }
      lm->lastlnum   = ln;
      lm->lastmarked = h;
    }
  }
}

/* markline - executed when user presses <ALT> <F7> */
pascal markline()
{
  LINE *pCl;

  MEM_DEREF_LINE(pCl, currentline);     /* get a ptr to the currentline */
  pCl->flags ^= LINE_MARKED;            /* toggle the line's marked flag */
  recalc_linemarks();
  CurrBuffer->changes++;                /* for the other windows */
  print(currentline, scr_row-1, CurrWindow);  /* highlight the line     */
}


/* mark_until_cl - done when the user presses <ALT> <F8> */
pascal mark_until_cl()
{
  register LINEMARK *lm = &CurrBuffer->linemark;
  register LINE   *p;
  int      row;
  LINE *pCl;
  HANDLE h;

  recalc_linemarks();
  if (lm->linesmarked && lm->firstlnum < currlinenum)
  {
    row = scr_row - 1;                  /* The scr row that line p is on */

    /* Search backwards until we find the previously marked line, */
    /* marking all of the lines along the way.                    */
    for (MEM_DEREF_LINE(pCl, h = currentline);
         h && !IS_LINE_MARKED(pCl);
         MEM_DEREF_LINE(pCl, h = pCl->prev))
    {
      pCl->flags |= LINE_MARKED;
      lm->linesmarked++;
      if (row >= CurrWindow->top_corner.row - 1)
        print(h, row--, CurrWindow);    /* highlight the line */
    }

    CurrBuffer->changes++;
    /* Set the new last line marked */
    recalc_linemarks();
  }
}

/* clear_linemarks - erases the marks from all lines in the buffer */
pascal clear_linemarks()
{
  register LINE *p;
  register int    i;
  int wheight = WINDOW_HEIGHT(CurrWindow);

  HANDLE h;

  for (i = 0, h = CurrWindow->top;  i < wheight && h;  i++, h = p->next)
    if ((MEM_DEREF_LINE(p, h), IS_LINE_MARKED(p)))
      CurrWindow->image[i] = ERR;

  for (h = firstline;  h;  h = p->next)
  {
    MEM_DEREF_LINE(p, h);
    p->flags &= ~LINE_MARKED;
  }

  initlinemark(CurrBuffer);
  CurrBuffer->changes++;

  DrawOneWindow(CurrWindow, NO);
}

/* block_op - performs an operation on the set of marked lines */
pascal block_op(block_cmd)
  int block_cmd;
{
  register LINE *p, *e, *nextp;
  register LINEMARK *lm = &CurrBuffer->linemark;
  HANDLE   savecl, h, hEnd, hNext;
  int      i, copying;
  LINENUMBER cln;
  int      picknum;
  extern   char mark_type[];
  extern   char ClrToEOL;

  /* Make sure that there are marked lines */ 
  if (!lm->linesmarked)  return(NO);
  recalc_linemarks();

  savecl  = currentline;
  picknum = (block_cmd == _DELLINE) ? UNDO_BUF : CurrPickNum;
  copying = (block_cmd == _COPY || block_cmd == _WRITEBUF);
  if (is_own_pickbuf(picknum))
    return(YES);
  mark_type[picknum] = NORMAL;

  /* Clear the pick buffer out if we are doing anything 'cept PICK+APPND */ 
  if (block_cmd != _PICK_NOCLE)
    clear_pickbuf(picknum, YES);

  /* Traverse all lines from the first marked line till the last marked one.
     For each marked line, put the line into the pick buffer.
  */ 
  MEM_DEREF_LINE(p, lm->lastmarked);
  hEnd = p->next;
  cln  = lm->firstlnum;
  for (h = lm->firstmarked;  h != hEnd;  h = hNext)
  {
    MEM_DEREF_LINE(p, h);
    hNext = p->next;     /* in case p is destroyed by a delete */
    if (IS_LINE_MARKED(p))
    {
      p->flags &= ~LINE_MARKED;
      pickchars(picknum, h, 1, p->numchars);
      if (!copying)
      {
        UndoDelLine(CurrBuffer, cln, h);
        del_line(h);
        continue;            /* the next line has this number now */
      }
    }
    cln++;
  }

  if (block_cmd == _WRITEBUF)
    write_file(NO, PickBuffer[picknum]->firstline);

  /* Since we may have deleted an arbitrary number of lines, we must
     recalc the currentline and the current line number. We traverse
     the entire buffer trying to locate the old currentline line. If
     it's not there anymore, then set it to the line after the 
     last-marked line. 
  */ 
  if (!copying)
  {
    for (i = 1, h = firstline;  h && h != savecl && h != hEnd;  h=p->next, i++)
      MEM_DEREF_LINE(p, h);
    if (h)
    {
      currentline = h;
      currlinenum = i;
    }
    else
    {
      currentline = (hEnd == (HANDLE) NULL) ? lastline : hEnd;
      currlinenum = cl_to_cln(currentline);
    }
  }

  initlinemark(CurrBuffer);
  ClrToEOL = YES;
  if (!copying)
  {
    MAKE_WINDOW_BAD();
    refresh();
  }
  else
    DrawOneWindow(CurrWindow, YES);
  ClrToEOL = NO;
  return(YES);
}
