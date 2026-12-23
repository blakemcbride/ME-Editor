/****************************************************************************/
/* BRACES.C - brace and paren matching routines for programmers             */
/*                                                                          */
/* (C) Copyright  1986   Marc Adler    All Rights Reserved                  */
/*                                                                          */
/* HISTORY -                                                                */
/* 5/2/87 - added gen_int_return() so the outcome can be xmitted to macros  */
/*                                                                          */
/****************************************************************************/

#include <stdio.h>
#include "defs.h"


/* brace_match - executed when the user hits <CTRL B>. The cursor must */
/*               reside on either a brace or a paren.                  */
pascal brace_match()
{
  int  c;
  LINENUMBER cln;
  LINE *p;
  char *pos;
  char *errmsg = "Matching brace not found";
#ifdef VM
  HANDLE (*func)();
  HANDLE hLine;
#else
  LINE *(*func)();
#endif /* VM */

  /* Make sure that the cursor is sitting on a brace or paren */
  if ((c = *abs_pos(currentline, scr_col)) == '\0' || !strchr("{}()", c))
  {
    err("The cursor must be on {, }, (, or )");
    return;
  }

  /* Determine the function to call */
  func = (c == '{' || c == '(') ? fwd_brace_match : back_brace_match;

#ifdef VM
  if ((hLine = (*func)(c, &pos, &cln)))
  {
    char *pText;

    MEM_DEREF_LINE(p, hLine);
    MEM_DEREF(pText, p->text);
    UndoGoto(CurrBuffer, currlinenum, scr_col);
    set_new_cl(hLine, cln, pos - pText + 1, YES);
    gen_int_return(YES);
  }
#else
  if ((p = (*func)(c, &pos)))
  {
    UndoGoto(CurrBuffer, currlinenum, scr_col);
    set_new_cl(p, cln, pos, YES);
    gen_int_return(YES);
  }
#endif /* VM */
  else
  {
    err(errmsg);
    gen_int_return(NO);
  }
}


#ifdef VM
HANDLE fwd_brace_match(brace_char, retpos, cln)
#else
LINE *fwd_brace_match(brace_char, retpos, cln)
#endif /* VM */
  int  brace_char;
  unsigned char **retpos;
  LINENUMBER  *cln; 
{
  register LINE *p;
  char *s;
  int  level = 1;
  int  match_char = (brace_char == '{') ? '}' : ')';
  int  ln = currlinenum; 
#ifdef VM
  HANDLE hNext = currentline;
#endif /* VM */

  MEM_DEREF_LINE(p, currentline);
  s = abs_pos(currentline, scr_col + 1);

  for (;; ln++)
  {
    for (  ;  *s;  s++)         /* search the entire line */
      if (*s == brace_char)     /* until we find a match  */
        level++;
      else if (*s == match_char && --level == 0)
        goto bye;

#ifdef VM
    if ((hNext = p->next) == (HANDLE) NULL)  break;  /* goto next line */
    MEM_DEREF_LINE(p, hNext);
    MEM_DEREF(s, p->text);
#else
    if ((p = p->next) == NULL)  break;  /* goto next line */
    s = p->text;
#endif /* VM */
  }

bye:
  *retpos = s;
  *cln = ln; 

#ifdef VM
  return hNext;
#else
  return(p);
#endif /* VM */
}


#ifdef VM
HANDLE back_brace_match(brace_char, retpos, cln)
#else
LINE *back_brace_match(brace_char, retpos, cln)
#endif /* VM */
  int  brace_char;
  unsigned char **retpos;
  LINENUMBER *cln; 
{
  register LINE *p;
  char *s, *pText;
  int  level = 1;
  int  match_char = (brace_char == '}') ? '{' : '(';
  int  ln = currlinenum; 
#ifdef VM
  HANDLE hPrev = currentline;
#endif /* VM */

  MEM_DEREF_LINE(p, currentline);
  s = abs_pos(currentline, scr_col) - 1;
  MEM_DEREF(pText, p->text);

  for (;;  ln--)
  {
    for (  ;  s >= pText;  s--)
      if (*s == brace_char)
        level++;
      else if (*s == match_char && --level == 0)
        goto bye;

#ifdef VM
    if ((hPrev = p->prev) == (HANDLE) NULL)  break;  /* goto next line */
    MEM_DEREF_LINE(p, hPrev);
    MEM_DEREF(pText, p->text);
    s = pText + p->numchars - 1;
#else
    if ((p = p->prev) == NULL)  break;
    s = p->text + p->numchars - 1;
#endif /* VM */
  }

bye:
  *retpos = s;
  *cln = ln; 
#ifdef VM
  return hPrev;
#else
  return(p);
#endif /* VM */
}
