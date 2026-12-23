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
extern LINENUMBER m_begin_ln;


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


/* set_indent - changes the leading white space of a line to 'width' columns */
/*   Uses tabs if there were tabs before.                                    */
static set_indent(line, cln, width)
  HANDLE line;
  LINENUMBER cln;
  int    width;
{
  MEM_DEREF_LINE(LINE *pLine, line);
  MEM_DEREF(char *pText, pLine->text);
  char   *s;
  int    oldlen, len = 0, col = 1, next, tabs;

  oldlen = strspn(pText, " \t");
  tabs   = (UseRealTabs && memchr(pText, '\t', oldlen) != NULL);

  s = emalloc(width + 1);
  while (col <= width)
    if (tabs && (next = jap_ntabstop(col)) <= width + 1)
    {
      s[len++] = '\t';
      col = next;
    }
    else
    {
      s[len++] = ' ';
      col++;
    }
  s[len] = '\0';

  /* Put it in the place of the old one */
  if (oldlen > 0)
    UndoDelete(CurrBuffer, cln, 1, pText, oldlen);
  if (len > 0)
    UndoInsert(CurrBuffer, cln, 1, NULL, len, YES);
  shift_left(pText, oldlen, 0);
  pLine->numchars -= oldlen;
  memset(pText + pLine->numchars, '\0', oldlen);
  if (len > 0)
    BufPuts(line, 1, s, YES);
  free(s);

  CurrBuffer->buf_modified = YES;
  MakePageDirty(line);
  MakePageDirty(pLine->text);
}


pascal indent_block(m_begin, m_end, mode)
  HANDLE m_begin, m_end;
  int    mode;
{
  HANDLE p;
  LINE   *pLine;
  int    row, width;
  char   *pText;
  LINENUMBER cln = m_begin_ln;
  
  for (p = m_begin;  p;  p = pLine->next, cln++)
  {
    /* Dereference the line and its text ptr for the benefit of Mr. VM */
    MEM_DEREF_LINE(pLine, p);
    MEM_DEREF(pText, pLine->text);

    if (pLine->numchars)
    {
      width = linecol(p, strspn(pText, " \t")) - 1;
      if (mode == _RIGHT)
        set_indent(p, cln, width + ShiftAmt);
      else if (width > 0)                      /* there is something to cut */
        set_indent(p, cln, max(width - ShiftAmt, 0));
      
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

