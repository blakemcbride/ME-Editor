/*===========================================================================*/
/*                                                                           */
/* File    : INDENT.C                                                        */
/*                                                                           */
/* Purpose : Rotuines for performing block indents                           */
/*                                                                           */
/* History :                                                                 */
/*                                                                           */
/* (C) Copyright 1989 Marc Adler/Magma Systems     All Rights Reserved       */
/*===========================================================================*/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"
#include "keys.h"

char ShiftAmt = 2;

extern HANDLE m_begin, m_end;


pascal block_indent()
{
  int  c;

  marker_exists = NO;       /* so print() doesn't print the MARKER */
  DrawAllWindows();         /* get rid of the highlighting         */
  OnStatusLine++;   //jlh shut down mouse
  message("Press -> to move right, <- to move left, ESC to exit", NO);

  while ((c = raw_ngetc()) != ESC && c != '\r')
  {
    if (c == TAB)           c = _RIGHT;
    else if (c == BACKTAB)  c = _LEFT;

    if (c == _LEFT || c == _RIGHT) 
      indent_block(m_begin, m_end, c);
  }

  OnStatusLine--;   //jlh mouse back on
  CursorMsg_and_Restore();
}


pascal indent_block(m_begin, m_end, mode)
  HANDLE m_begin, m_end;
  int    mode;
{
  HANDLE p;
  LINE   *pLine;
  int    row;
  char   *pText;
  
  for (p = m_begin;  p;  p = pLine->next)
  {
    /* Dereference the line and its text ptr for the benefit of Mr. VM */
    MEM_DEREF_LINE(pLine, p);
    MEM_DEREF(pText, pLine->text);

    if (pLine->numchars)
    {
      /* Shifting the block rightwards */
      if (mode == _RIGHT) 
      { 
        shift_right(pLine, pText, ShiftAmt);
        MEM_DEREF(pText, pLine->text);    /* in case of realloc()  */
        setmem(pText, ShiftAmt, ' ');    /* insert leading blanks */
        pLine->numchars += ShiftAmt; 
      } 

      /* Shifting the block rightwards */
      else  /* mode is _LEFT */
      {
        if (*pText == ' ' && pLine->numchars >= ShiftAmt)
        { 
          shift_left(pText, ShiftAmt, 0);
          pLine->numchars -= ShiftAmt;
          memset(pText + pLine->numchars, '\0', ShiftAmt);
        }
      } 
      
      if (CurrWindow->win_visible && (row = is_on_screen(p)))
      {
        abs_cursor_goto(row, 1);
        EREOL(CurrWindow->color, CurrWindow->bot_corner.col);
        print(p, row-1, CurrWindow);
      }
    }
    if (p == m_end)  break;
  }
}

