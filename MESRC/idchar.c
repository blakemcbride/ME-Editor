/******************************************************************/
/* idchar.c - routines to insert and delete chars                 */
/*                                                                */
/* (C) Copyright  1986  Marc Adler  All Rights Reserved           */
/******************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"

#ifdef OS2
#include <os2.h>                       //DON
#include "backup.h"                    //DON
#endif


/************************ ROUTINES TO INSERT TEXT ****************************/

/* InsertMode - called when user presses <INS> - toggles insert mode  */
pascal InsertMode()
{
  insmode = !insmode;       /* change modes if called from dispatch */
  Cursor_msg();             /* show that we changed mode from 'O' to 'I' */
  cursize();                /* change the cursor to a block         */
}

pascal self_insert()
{
  get_text(insmode, LastKeyPressed);
}

pascal InsertString(str, inserting)
  UCHAR *str;
  int  inserting;
{
  while (*str)
    get_text(inserting, *str++);
}


FastInsertString(str)
  char *str;
{
  char *s, *copy;
  int  c, len;

  if (!*str)  return 0;
  /* A hook may be run meanwhile, which overwrites the interpreter's stack */
  str = copy = strsave(str);
  get_text(insmode, *str++);
  
  for (s = str; ; str = ++s)
  {
    for (len = 0;  (c = *s++) && c >= ' ';  len++)
      ;
    *--s = '\0';
    if (str != s)
    {
      char *old = NULL;
      if (!insmode)
      {
        /* The undo wants the text which is overwritten. As when typing, a */
        /* null stands for a character beyond the end of the line.         */
        MEM_DEREF_LINE(LINE *pCL, currentline);
        MEM_DEREF(char *txt, pCL->text);
        int idx = lineidx(currentline, scr_col);
        old = emalloc(len + 1);
        memset(old, '\0', len + 1);
        memcpy(old, txt + idx, min(len, (int) pCL->numchars - idx));
      }
      UndoInsert(CurrBuffer, currlinenum, scr_col, old, len, insmode);
      if (old)
        free(old);
      BufPuts(currentline, scr_col, str, insmode);
      scr_col += len;
    }
    if (c == '\0')
      break;
    else
      get_text(insmode, c);
  }

  free(copy);
  return 1;
}

/************************ ROUTINES TO DELETE TEXT ****************************/

/* DeleteChar - delete character under the cursor */
pascal DeleteChar()
{
  MEM_DEREF_LINE(LINE *pCL, currentline);
  MEM_DEREF(register char *txt, pCL->text);
  register int  pos;
  extern   char ClrToEOL;
  register count = GlobalCount;
  int      changed = NO;

#ifdef OS2
  SyncAsynchWrt(CurrBuffer, HOLD);                   // DON
#endif

#ifdef PALMER
  if (infreespace(currentline,scr_col))  /* make sure we are in a valid position */
#else
  if (scr_col > pCL->numchars+1)  /* make sure we are in a valid position */
#endif
    end_of_line();

  while (count-- > 0)
  {
    MEM_DEREF_LINE(pCL, currentline);   /* it changes when we join lines */
    MEM_DEREF(txt, pCL->text);
    if (!txt[pos = lineidx(currentline,scr_col)])
    {  /* deleting a NULL character (end of line)*/
      if (currentline != lastline) {
#ifdef UNIX
        UndoLoseMarks(CurrBuffer, pCL->next, 1);
#endif
        UndoDelete(CurrBuffer, currlinenum, scr_col, "\n", 1);
        changed = YES;
        /* To join lines, go to the beginning of the next line & then join */
        down();
        beg_of_line();
        join_lines();
      }
    }

    else
    {
      changed = YES;
      UndoDelete(CurrBuffer, currlinenum, scr_col, txt+pos, 1);

      shift_left(txt, 1, pos);            /* get rid of the char at the */
      pCL->numchars--;                    /*  cursor position           */

      /* Erase the characters on the screen by redrawing the rest of the line */
      ClrToEOL = YES;
      strdisp(scr_row-1,
  #ifdef PALMER
              CurrWindow->top_corner.col,
              CurrWindow->bot_corner.col,
              CurrWindow->color, &txt[lineidx(currentline,CurrWindow->left)]);
  #else
                 CurrWindow->top_corner.col + (scr_col-CurrWindow->left),
                   CurrWindow->bot_corner.col,
                        CurrWindow->color, &txt[pos]);
  #endif
      ClrToEOL = NO;
    }
  }

  if (changed)              /* there is nothing after the end of the file */
    CurrBuffer->buf_modified = YES;
#ifdef VM
  MakePageDirty(currentline);
  MakePageDirty(pCL->text);
#endif /* VM */

#ifdef OS2
  SyncAsynchWrt(CurrBuffer, RELEASE);                  //DON
#endif
}


/* Backspace - delete the character to the left of the cursor */
pascal Backspace()
{
  register count = GlobalCount;
  int      savecount = GlobalCount;

  GlobalCount = 1;  /* for DeleteChar() */

  while (count-- > 0)
  {
    if (scr_col > 1) {
      left();
#ifdef PALMER
      if (!infreespace(currentline, scr_col))  /* else nothing was there */
#else
      MEM_DEREF_LINE(LINE *pCL, currentline);
      if (scr_col <= pCL->numchars)
#endif
        DeleteChar();                                  /* and delete it    */
    }
    else           /* if cursor at left margin, join line to previous line */
    {
      if (currentline == firstline)
        break;
#ifdef UNIX
      UndoLoseMarks(CurrBuffer, currentline, 1);
#endif
      join_lines();
      UndoDelete(CurrBuffer, currlinenum, scr_col, "\n", 1);
    }
  }
  GlobalCount = savecount;              /* it holds for the whole macro */
}


/* del_word - deletes a word */
pascal del_word()
{
  register char *end;
  register int  i;
  char     *curpos;
  register count = GlobalCount;

  GlobalCount = 1;  /* for DeleteChar() */

  UndoGoto(CurrBuffer, currlinenum, scr_col);

  while (count-- > 0)
  {
    curpos = abs_pos(currentline, scr_col);
    /* go to the first character of the next word */
    if ((end = MoveToDelimiter(curpos)) == EOL  ||
        (end = MovePastDelimiter(end)) == EOL)
      DeleteToEndOfLine();
    else
      for (i = end - curpos;  i--;  DeleteChar())  ;
  }
}


/* DeleteToEndOfLine - deletes from the cursor position to the end of line */
pascal DeleteToEndOfLine()
{
  MEM_DEREF_LINE(LINE *pCL, currentline);
  MEM_DEREF(char *pText, pCL->text);
  int idx = lineidx(currentline,scr_col);
  int len = pCL->numchars - idx;

  if (len > 0)
  {
    range_del_char(currentline, currlinenum, idx+1, pCL->numchars, NO);
    EREOL(CurrWindow->color, CurrWindow->bot_corner.col);
  }
}


/* join_lines - joins the currentline and the previous line */
pascal join_lines()
{
  int oldn;
  MEM_DEREF_LINE(LINE *pCL, currentline);
#ifdef VM
  HANDLE prv = pCL->prev;
  char   *s, *t;
#else
  register LINE *prv = pCL->prev;
#endif /* VM */

  if (prv)
  { /* We're not at the first line */
    MEM_DEREF_LINE(LINE *pPrev, prv);
#ifdef PALMER
    oldn = linecol(prv,pPrev->numchars);
#else
    oldn = pPrev->numchars;
#endif
    /* allocate more space if the amount of chars in the new line is */
    /* greater than the amount of space the line can hold.           */
    text_extend(pPrev, pCL->numchars);

#ifdef VM
    strcat(MEM_DEREF(s,pPrev->text), MEM_DEREF(t,pCL->text));
#else
    strcat(pPrev->text, pCL->text);
#endif /* VM */

    pPrev->numchars += pCL->numchars;
    pPrev->flags |= pCL->flags & LINE_HAS_TABS;
    currentline = del_line(currentline);

    /* Refresh the screen */
    DRAW_TO_EOW();
    if (prv != lastline) {
      if (is_on_screen(prv) < scr_row)
        up();
    }
    else
      scr_row = is_on_screen(prv);
    print(currentline, scr_row - 1, CurrWindow);
#ifdef PALMER
    set_scr_col(oldn);
#else
    set_scr_col(oldn+1);
#endif
  }
}


/* shift_left - slide the text leftwards from pos by n characters */
pascal shift_left(line, n, pos)
  UCHAR *line;
  int  n, pos;
{
  register char *s, *t;
  s = line+pos; t = s+n;
  while (*s++ = *t++) ;
}

