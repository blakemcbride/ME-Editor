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
  lm->firstlnum = 0x7FFF;       /* set a bad range initially */
  lm->lastlnum  = 0;
}

/* markline - executed when user presses <ALT> <F7> */
pascal markline()
{
  register LINEMARK *lm = &CurrBuffer->linemark;
  LINE *pCl, *pCl2;
  HANDLE hLine;

  MEM_DEREF_LINE(pCl2 = pCl, currentline);  /* get a ptr to the currentline */

  /* If the line is already marked, unmark it */
  if (IS_LINE_MARKED(pCl))
  {
    /* If there are still lines marked, we must check if the newly  */
    /* unmarked line is either the first or last line marked. If it */
    /* is, then we must reset the border.                           */
    if (--lm->linesmarked > 0)
    {
      if (lm->lastmarked == currentline)
      {
        /* Search backwards until we find the previously marked line */
        HANDLE hPrev;
        LINENUMBER  ln;
        for (MEM_DEREF_LINE(pCl, hPrev = pCl->prev), ln = 1;
             hPrev && !IS_LINE_MARKED(pCl);  
             MEM_DEREF_LINE(pCl, hPrev = pCl->prev), ln--) ;

        if (hPrev)
        {
          lm->lastlnum = currlinenum - ln;
          lm->lastmarked = hPrev;
        }
      }
      else if (lm->firstmarked == currentline)
      {
        /* Search forwards until we find the next marked line */
        HANDLE hNext;
        LINENUMBER ln; 
        for (MEM_DEREF_LINE(pCl, hNext = pCl->next), ln = 1;
             hNext && !IS_LINE_MARKED(pCl);  
             MEM_DEREF_LINE(pCl, hNext = pCl->next), ln++) ;

        if (hNext)
        {
          lm->lastlnum = currlinenum + ln;
          lm->lastmarked = hNext;
        }
      }
    }
  }

  else  /* currentline was not marked - MARK IT!!! */
  {
    lm->linesmarked++;                    /* we have one more line marked */
    if (currlinenum > lm->lastlnum)       /* set the upper range          */
    {
      lm->lastlnum = currlinenum;
      lm->lastmarked = currentline;
    }
    if (currlinenum < lm->firstlnum)      /* set the lower range          */
    {
      lm->firstlnum = currlinenum;
      lm->firstmarked = currentline;
    }
  }

  pCl2->flags ^= LINE_MARKED;          /* toggle the line's marked flag */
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

    /* Set the new last line marked */
    if (currlinenum > lm->lastlnum)
    {
      lm->lastlnum = currlinenum;
      lm->lastmarked = currentline;
    }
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
    if (IS_LINE_MARKED(MEM_DEREF_LINE(p, h)))
      CurrWindow->image[i] = ERR;

  for (h = firstline;  h;  h = p->next)
  {
    MEM_DEREF_LINE(p, h);
    p->flags &= ~LINE_MARKED;
  }

  initlinemark(CurrBuffer);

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
  int      picknum;
  extern   char mark_type[];
  extern   char ClrToEOL;

  /* Make sure that there are marked lines */ 
  if (!lm->linesmarked)  return(NO);

  savecl  = currentline;
  picknum = (block_cmd == _DELLINE) ? UNDO_BUF : CurrPickNum;
  copying = (block_cmd == _COPY || block_cmd == _WRITEBUF);
  mark_type[CurrPickNum] = NORMAL;

  /* Clear the pick buffer out if we are doing anything 'cept PICK+APPND */ 
  if (block_cmd != _PICK_NOCLE)
    clear_pickbuf(picknum, YES);

  /* Traverse all lines from the first marked line till the last marked one.
     For each marked line, put the line into the pick buffer.
  */ 
  MEM_DEREF_LINE(p, lm->lastmarked);
  hEnd = p->next;
  for (h = lm->firstmarked;  h != hEnd;  h = hNext)
  {
    MEM_DEREF_LINE(p, h);
    hNext = p->next;     /* in case p is destroyed by a delete */
    if (IS_LINE_MARKED(p))
    {
      p->flags &= ~LINE_MARKED;
      pickchars(picknum, h, 1, p->numchars);
      if (!copying)  del_line(h);
    }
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
