/*************************************************************************/
/* ed.c - routines for deleting lines                                    */
/*                                                                       */
/* (C) Copyright  1986   Marc Adler    All Rights Reserved               */
/*************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"
#include "keys.h"

#define UNDO_BUF   9    /* the pickbuf to save line */

pascal DeleteLine()
{
  extern int (pascal *LastCommand)();

  if (!block_op(_DELLINE))
  {
    MEM_DEREF_LINE(LINE *pLine, currentline);
    MEM_DEREF(char *szText, pLine->text);

    UndoDelete(CurrBuffer, currlinenum, 1, szText, pLine->numchars);
    UndoInsLine(CurrBuffer, currlinenum, 1, U_DELLINE);

    /*                                  delete prev contents?   copy  buf # */
    pickline(currentline,GlobalCount,(LastCommand != DeleteLine),NO,UNDO_BUF);
  }
}


/* del_line - deletes "line" and returns the new "currentline" */
HANDLE pascal del_line(hLine)
  HANDLE hLine;
{
  LINE   *pLine;
  HANDLE hDelLine = hLine;
  extern HANDLE m_begin, m_end;
  int    was_marked;

  if (hDelLine == (HANDLE) NULL)
    return((HANDLE) NULL);             /* Be safe !!!                      */

  MEM_DEREF_LINE(pLine, hDelLine);
  MEM_LOCK(hDelLine);

  del_bkmk(hDelLine);                  /* is the deleted line book-marked? */
  if (CurrBuffer->mark.startmark.mked_line == hDelLine)
    CurrBuffer->mark.nummarks = 0;
  if (m_begin == hDelLine)             /* leave no pointers to this line   */
    m_begin = (HANDLE) NULL;
  if (m_end == hDelLine)
    m_end = (HANDLE) NULL;
  was_marked = IS_LINE_MARKED(pLine);

  if (hDelLine == firstline)           /* deleted the first line of file   */
  {
    firstline = hLine = pLine->next;   /* reset firstline to the 2nd line  */
    if (hLine != (HANDLE) NULL) {      /* there are still lines left       */
      MEM_DEREF_LINE(LINE *pn, firstline);
      pn->prev = (HANDLE) NULL;
      currlinenum = 1;
    }
    else                               /* deleted all lines - start fresh  */
    {
      if (CurrBuffer->window == CurrWindow)
      {
        scr_row = CurrWindow->top_corner.row;
        scr_col = 1;
      }
      else
        scr_row = scr_col = 1;

      CurrBuffer->currlinenum = CurrBuffer->lastlnum = 
        currlinenum = lastlnum = 1;
      CurrWindow->top = CurrWindow->bottom =
        CurrBuffer->firstline = CurrBuffer->lastline =
             firstline = currentline = lastline = init_line(64);
      MEM_DEREF_LINE(pLine, currentline);
      pLine->prev = pLine->next = (HANDLE) NULL;
      initlinemark(CurrBuffer);
      forget_line(hDelLine, firstline);

      return(firstline);
    }
  }

  else if (hDelLine == lastline)    /* deleted the last line of the file */
  {
    MEM_DEREF_LINE(LINE *pp, pLine->prev);
    pp->next = (HANDLE) NULL;
    hLine = lastline = pLine->prev;
    currlinenum = max(currlinenum-1, 1);
  }

  else                              /* deleting between two existing lines */
  {
    MEM_DEREF_LINE(LINE *pp, pLine->prev);
    MEM_DEREF_LINE(LINE *pn, pLine->next);
    pp->next = pLine->next;  /* adjust the pointers                 */
    pn->prev = pLine->prev;
    hLine = pLine->next;
  }

  CurrBuffer->lastlnum = --lastlnum;                      /* there is one less line in the file  */
  forget_line(hDelLine, hLine);
  if (was_marked)
    recalc_linemarks();
  MEM_FREE(pLine->text);
  MEM_FREE(hDelLine);

  CurrBuffer->buf_modified = YES;
  CurrBuffer->firstline = firstline;
  CurrBuffer->lastline  = lastline;
  MEM_UNLOCK(hDelLine);
  return(hLine);
}


/* forget_line - makes the windows refer to newline instead of oldline */
pascal forget_line(oldline, newline)
  HANDLE oldline, newline;
{
  register WINDOW *w;

  for (w = WindowList;  w;  w = w->next_window)
  {
    if (w->top == oldline)
      w->top = newline;
    if (w->bottom == oldline)
      w->bottom = newline;
    if (w->savecl == oldline)
      w->savecl = (HANDLE) NULL;        /* see sync_both() */
  }
}


/* free_buf - returns a buffer to storage */
pascal free_buf(hLine)
  HANDLE hLine;
{
  register LINE *pLine;
  HANDLE        hNext;
  extern HANDLE m_begin, m_end;

  for (  ;  hLine;  hLine = hNext) 
  {
    MEM_DEREF_LINE(pLine, hLine);
    hNext = pLine->next;
    if (hLine == m_begin)
      m_begin = (HANDLE) NULL;
    if (hLine == m_end)
      m_end = (HANDLE) NULL;
    forget_line(hLine, (HANDLE) NULL);
    if (pLine->text)
      MEM_FREE(pLine->text);
    MEM_FREE(hLine);
  }
}

pascal undo_lines()
{
  put(UNDO_BUF, 1);
}

