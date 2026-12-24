/***************************************************************************/
/* BOOKMARK.C  - routines to handle setting, deleting & going to bookmarks */
/*                                                                         */
/* (C) Copyright 1986  Marc Adler  All Rights Reserved                     */
/*                                                                         */
/***************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"


/* del_bkmk - check the bookmarked lines to see if it matches the deleted */
/*            line 'p'. If it does, remove the line from the bokkmark.    */
pascal del_bkmk(p)
#ifdef VM
  HANDLE p;
#else
  register LINE *p;
#endif /* VM */
{
  register int c;
  for (c = 0;  c < MAXBOOKMKS;  c++)
    if (CurrBuffer->bookmarks[c].mked_line == p)
      CurrBuffer->bookmarks[c].mked_line = (HANDLE) NULL;
}

/* Go_bkmk - move to a bookmarked line 'a' - 'z'. Returns YES if there is one */
pascal go_bkmk(c)
  int c;
{
  c = tolower(c);
  if (!islower(c))
  {
    err("illegal name");
    return(NO);
  }
  if (CurrBuffer->bookmarks[c -= 'a'].mked_line == NULL)
  {
    err("no line exists for that bookmark");
    return(NO);
  }
  return(_go_bookmark(c));
}

pascal _go_bookmark(c)
  int c;
{
  register struct markpoint *m = &CurrBuffer->bookmarks[c];

  if (!m->mked_line)               /* be careful that we marked this */
    return(NO);

  UndoGoto(CurrBuffer, currlinenum, scr_col);

#ifdef VM
  set_new_cl(m->mked_line, cl_to_cln(m->mked_line), m->mked_col, YES);
#else
  currentline = m->mked_line;      /* record the location */
  currlinenum = cl_to_cln(currentline);
  scr_col     = m->mked_col;
  refresh();
#endif
  return(YES);
}

/* <BOOKMARK> marks a line by a lower case letter */
pascal set_bkmk()
{
  char arg, buf[80];

  /* In a macro the letter is followed by a '\r', which must be read too */
  if (!getarg(buf, "name the bookmark 'a' - 'z' : ",
              Is_Interpreting ? sizeof(buf) : 1))
    return;
  arg = tolower(buf[0]);
  if (!islower(arg))
    err("illegal name");
  else
    _set_bookmark(arg-'a');
}

pascal _set_bookmark(i)
  int i;
{
  register struct markpoint *m = &CurrBuffer->bookmarks[i];

#ifdef UNIX
  CurrBuffer->lostmarks[i].is_lost = NO;
#endif
  m->mked_line = currentline;
  m->linenum   = currlinenum;
  m->mked_col  = scr_col;
}
