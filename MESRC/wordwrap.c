/*************************************************************************/
/* WORDWRAP.C - routines to handle word wrapping & right margin          */
/*                                                                       */
/* (C) Copyright  1986  Marc Adler    All Rights Reserved                */
/*                                                                       */
/*************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"

int  RightMargin = 70;
char WordWrapOn  = NO;


/* do_wordwrap - this is called by get_text() whenever we type past */
/*          the right margin. The word is wrapped to the next line. */
pascal do_wordwrap()
{
  int  i;                       /* the blank at which we wrap. All these are */
  int  first, cursor, offset;   /*   positions in the text, and not columns, */
                                /*   because a tab has several columns       */
  char *buf, *currtext;
  HANDLE hEnd, hLine;
  LINENUMBER lnum;
  LINE *pCl;

  if (scr_col < RightMargin)
    return;

  MEM_DEREF_LINE(pCl, currentline);
  MEM_DEREF(currtext, pCl->text);
  cursor = lineidx(currentline, scr_col);

  /* Move backwards until we are at the first word before the margin */
  for (i = lineidx(currentline, RightMargin);
       i >= 0 && !isspace(currtext[i]);  i--)  ;

  /* If the first word reaches over the margin, there is no blank to wrap at */
  /* before it. Then take the last blank before the word after it, as soon   */
  /* as that one is begun.                                                   */
  for (first = 0;  isspace(currtext[first]);  first++)  ;
  if (i < first)
  {
    for (i = lineidx(currentline, RightMargin);
         i < cursor && !isspace(currtext[i]);  i++)  ;
    while (i < cursor && isspace(currtext[i+1]))
      i++;
    if (i >= cursor - 1)
      return;
  }

  /* We make a copy of the text behind the blank, delete it, and put it into */
  /* a new line. If there is more than fits in that one, it is wrapped again.*/
  offset = cursor - ++i;
  buf = strsave(currtext + i);
  set_scr_col(linecol(currentline, i));
  DeleteToEndOfLine();            /* Wipe out the right side of the line */
  get_text(YES, '\r');            /* Split the line at the wrapped word  */
  beg_of_line();                  /* Go to bol in case auto-indent is on */
  hLine = currentline;
  lnum  = currlinenum;
  InsertString(buf, NO);          /* Put the wrapped word into the line  */
  free(buf);

  /* Put the cursor behind the character which was typed */
  hEnd = currentline;
  MEM_DEREF_LINE(pCl, hLine);
  while (hLine != hEnd && offset >= pCl->numchars)
  {
    offset -= pCl->numchars;
    lnum++;
    MEM_DEREF_LINE(pCl, hLine = pCl->next);
  }
  if (hLine != hEnd)
    set_new_cl(hLine, lnum, linecol(hLine, offset), YES);
  else
    set_scr_col(linecol(currentline, offset));
}

/* set_rmargin - sets the right margin - the user presses <ALT> M */
pascal set_rmargin()
{
  int  n;
  char buf[6];

  if (getarg(buf, "Right Margin : ", 6) && *buf)
    if ((n = atoi(buf)) > 0)
      RightMargin = n;
}

/* toggle_wordwrap - toggles the wordwrap flag - status line says 'W' */
pascal toggle_wordwrap()
{
  WordWrapOn = !WordWrapOn;
}
