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

  if (hDelLine == (HANDLE) NULL)
    return((HANDLE) NULL);             /* Be safe !!!                      */

  MEM_DEREF_LINE(pLine, hDelLine);
  MEM_LOCK(hDelLine);

  del_bkmk(hDelLine);                  /* is the deleted line book-marked? */
  if (CurrBuffer->mark.startmark.mked_line == hDelLine)
    CurrBuffer->mark.nummarks = 0;

  if (hDelLine == firstline)           /* deleted the first line of file   */
  {
    firstline = hLine = pLine->next;   /* reset firstline to the 2nd line  */
    if (hLine != (HANDLE) NULL) {      /* there are still lines left       */
      MEM_DEREF_LINE(LINE *pn, firstline);
      pn->prev = NULL;
      currlinenum = 1;
    }
    else                               /* deleted all lines - start fresh  */
    {
      if (CurrBuffer->window == CurrWindow)
      {
        scr_row = CurrWindow->top_corner.row;
        scr_col = CurrWindow->top_corner.col;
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

      return(firstline);
    }
  }

  else if (hDelLine == lastline)    /* deleted the last line of the file */
  {
    MEM_DEREF_LINE(LINE *pp, pLine->prev);
    pp->next = NULL;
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
  MEM_FREE(pLine->text);
  MEM_FREE(hDelLine);

  CurrBuffer->buf_modified = YES;
  CurrBuffer->firstline = firstline;
  CurrBuffer->lastline  = lastline;
  MEM_UNLOCK(hDelLine);
  return(hLine);
}


/* free_buf - returns a buffer to storage */
pascal free_buf(hLine)
  HANDLE hLine;
{
  register LINE *pLine;
  HANDLE        hNext;

  for (  ;  hLine;  hLine = hNext) 
  {
    MEM_DEREF_LINE(pLine, hLine);
    hNext = pLine->next;
    if (pLine->text)
      MEM_FREE(pLine->text);
    MEM_FREE(hLine);
  }
}

pascal undo_lines()
{
  put(UNDO_BUF, 1);
}

