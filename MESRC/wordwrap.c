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
  register int col;
  int  startcol = scr_col;
  int  newcol;
#ifdef UNIX
  char *buf;
  int  first;
#else
  char buf[256];
#endif
  char *currtext;
  LINE *pCl;

  if (scr_col < RightMargin)
    return;

  MEM_DEREF_LINE(pCl, currentline);
  MEM_DEREF(currtext, pCl->text);

  /* Move backwards until we are at the first word before the margin */
  for (col = linecol(currentline, lineidx(currentline, RightMargin));
         col && !isspace(currtext[lineidx(currentline, col)]);  col--)  ;

#ifdef UNIX
  /* If the first word reaches over the margin, there is no blank to wrap at */
  /* before it. Then take the last blank before the word after it, as soon   */
  /* as that one is begun.                                                   */
  for (first = 0;  isspace(currtext[first]);  first++)  ;
  if (!col || lineidx(currentline, col) < first)
  {
    for (col = RightMargin;
         col < startcol && !isspace(currtext[lineidx(currentline, col)]);
         col++)  ;
    while (col < startcol && isspace(currtext[lineidx(currentline, col+1)]))
      col++;
    if (col >= startcol - 1)
      return;
  }
#endif

  /* If we were sucessful, we make a copy of the overflow text, move the */
  /* cursor back over the trailing blanks, and delete to the end of the  */
  /* line. Then we push the overflow text back on the input stack, along */
  /* with a <RETURN>. This has the effect of making a new line.          */
  if (col)
  {
    /* Only copy 255 max. Increase the size of buf[] if people complain! */
#ifdef UNIX
    buf = strsave(currtext + lineidx(currentline,col+1));
#else
    strncpy(buf, currtext + lineidx(currentline,col+1), sizeof(buf)-1);
#endif
    newcol = startcol - col;
#ifdef PALMER
    while (--col && isspace(currtext[lineidx(currentline, col-1)])) ;
#else
    while (--col && currtext[col] == ' ')  ;
#endif
    set_scr_col(col + 2);           /* scr_col is now at the first space   */
    DeleteToEndOfLine();            /* Wipe out the right side of the line */
    get_text(YES, '\r');            /* Split the line at the wrapped word  */
    beg_of_line();                  /* Go to bol in case auto-indent is on */
    InsertString(buf, NO);          /* Put the wrapped word into the line  */
#ifdef UNIX
    free(buf);
#endif
    set_scr_col(newcol);            /* Position the cursor after the word  */
  }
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
