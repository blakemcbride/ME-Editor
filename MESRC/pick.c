/*****************************************************************/
/* pick.c - moving text to and from the buffers and highlighting */
/*           and other marked operations (write, delete, copy)   */
/*                                                               */
/* (C) Copyright  1986   Marc Adler   All Rights Reserved        */
/*****************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"
#include "keys.h"

#define DEFAULT_PK     0        /* the number of the default pick buffer */

#define NORMAL         0        /* type of pick operations */
#define RECT           1
#define PUSH           2

BUFINFO *PickBuffer[MAXPICKBUF];/* The Pick Buffers !!!    */

HANDLE     m_begin, m_end;
COLNUMBER  bcol, ecol;          /* and the columns they start & end */
LINENUMBER m_begin_ln;
char mark_type[MAXPICKBUF];
BOOLEAN putting = NO;

BOOLEAN DoMarkHighlight = YES;
BOOLEAN DoMarkCmd = YES;

extern unsigned char tab_filler; /* what a tab becomes if it must go */
extern BOOLEAN AskForPutChoice; /* Prompt the user on a normal put? */


pascal Cut()
{
  if (CurrBuffer->linemark.linesmarked)
    block_op(_PICK_CLEAR);
  else
    pickline(currentline, GlobalCount, YES, NO, CurrPickNum);
}

pascal CutAndAppend()
{
  if (CurrBuffer->linemark.linesmarked)
    block_op(_PICK_NOCLE);
  else
    pickline(currentline, GlobalCount, NO, NO, CurrPickNum);
}

pascal Copy()
{
  if (CurrBuffer->linemark.linesmarked)
    block_op(_COPY);
  else
    pickline(currentline, GlobalCount, YES, YES, CurrPickNum);
}

pascal DuplLine()
{
  Copy();
  Paste();
  down();
}

pascal Paste()
{
  put(CurrPickNum, GlobalCount);
}

pascal WritePickbuf()
{
  if (CurrBuffer->linemark.linesmarked)
    block_op(_WRITEBUF);
  else
    write_file(NO, PickBuffer[CurrPickNum]->firstline);
}



/* pickline - puts 'count' lines into the pick buffer - clears the buffer */
/*            beforehand if dflag is YES - deletes the picked lines if    */
/*            copyflag is NO, leaves them alone otherwise                 */
pascal pickline(line, count, dflag, copyflag, which)
  HANDLE line;
  int dflag, count, copyflag, which;
{
  HANDLE           cl = line;
  LINENUMBER       cln = currlinenum;
  int              was_last;

  if (is_own_pickbuf(which))
    return;

  /* Clear any old lines out of the pick buffer if we <PICK & CLEAR> */
  clear_pickbuf(which, dflag);

  while ((count--) > 0 && cl != NULL)
  {
    MEM_DEREF_LINE(LINE *pLine, cl);
    pickchars(which, cl, 1, pLine->numchars);
    if (copyflag)
      cl = pLine->next;
    else
    {
      UndoDelLine(CurrBuffer, cln, cl);
      /* If we're deleting the last (or only) line, decr the currlinenum */
      was_last = (cl == lastline);
      if (was_last && cl != firstline)
        cln--;
      cl = del_line(cl);
      if (was_last)             /* cl is now above the deleted line */
        break;
    }
  }

  if (!copyflag)
  {
    END_OF_WIN_BAD();
    set_new_cl(currentline = cl, cln, (COLNUMBER) 1, YES);
  }
  mark_type[which] = NORMAL;
}


/* chg_picknum - prompts the user to change the default pick buffer */
pascal chg_picknum()
{
  char n = '0';

  CurrPickNum =
   (!getarg(&n, "Which buffer 0-9 (default 0) ?", 1) || !n) ? 0 : n - '0';
  if (CurrPickNum < 0 || CurrPickNum > 9)  CurrPickNum = 0;
}

/* is_own_pickbuf - a pick buffer can't be cut from, or put into, itself */
pascal is_own_pickbuf(which)
  int which;
{
  if (PickBuffer[which] != CurrBuffer)
    return(NO);
  err("You are editing that pick buffer now");
  return(YES);
}

/* clear_pickbuf - frees previous contents of pick buffer */
pascal clear_pickbuf(which, dflag)
  int which, dflag;
{
  register BUFINFO *pb;

  if (dflag) {           /* clear pickbuf[which] before use */
    pb = PickBuffer[which];
    free_buf(pb->firstline);
    pb->firstline = pb->lastline = pb->currentline = (HANDLE) NULL;
    pb->lastlnum = 0;
    pb->mark.nummarks = 0;             /* the marked line is gone */
  }
}

/**********************************************/
/* put - insert the pick buffer into the file */
/*     - added different kinds of putting     */
/*       1) insert buffer before currentline  */
/*       2) overlay buffer on top of currline */
/*       3) push existing text rightwards     */
/**********************************************/
pascal put(which, count)
  int which;  int count;
{
  HANDLE  p;
  LINE    *pLine;
  LINE *pCL;
  char *s, put_type, normal_push;
  COLNUMBER  old_scrcol = scr_col;
  LINENUMBER savecln = currlinenum;
  int  mk_type = mark_type[which];
  int  first_bad_row;

  if (is_own_pickbuf(which))
    return;

  if (!AskForPutChoice && mk_type != RECT)
  {
    put_type = (mk_type == NORMAL) ? 'i' : 'p';
    goto i;
  }

  if (!getarg(&put_type, "insert above(i), overlay(o) or push(p) : ", 1))
    return;

  if ((put_type = tolower(put_type)))
  {
    if (!strchr("ipo", put_type)) {
      err("illegal choice");            /* user typed a bad option    */
      return;
    }
  }
  else
    put_type = 'i';                     /* a <CR> defaults to insert  */
i:
  first_bad_row = scr_row;
  putting = YES;                      /* let system know we're putting */
  normal_push = (put_type == 'p' && mk_type != RECT);

  while (count-- > 0)
    for (p = PickBuffer[which]->firstline;  p;  p = pLine->next)
    {
      MEM_DEREF_LINE(pLine, p);
      if (put_type == 'i')        /* inserting */
      {
        UndoInsLine(CurrBuffer, currlinenum, 1, U_INSLINE);
        currentline = init_insert(init_line(pLine->numtext)); /* fix pointers */
        MEM_DEREF_LINE(pCL, currentline);
        MEM_DEREF(s, pCL->text);
        MakePageDirty(currentline);
        MakePageDirty(pCL->text);
        fill_with_char(pCL, s+pCL->numchars, s+scr_col-2, ' ');
        MEM_DEREF(s, pLine->text);
        BufPuts(currentline, scr_col, s, NO);
        lastlnum++;
        currentline = pCL->next;
      }
      else                      /* overlay or pushing */
      {
        MEM_DEREF(s, pLine->text);
        InsertString(s, put_type == 'p'); /* insert if put_type is 'p' */
        if (!normal_push)
          if (currentline == lastline)
            split_line(currentline);
          else
          {
            MEM_DEREF_LINE(pCL, currentline);
            currentline = pCL->next;
            currlinenum++;                 /* undo needs the right line */
          }
      } /* else */
      if (!normal_push)   scr_col = old_scrcol;
    } /* for */

  /* update the screen to reflect the changes */
  putting = NO;
  p = getnext(firstline, savecln-1);
  set_new_cl(p, savecln, lineidx(p,old_scrcol)+1, NO);

  set_image_bad(CurrWindow, first_bad_row, CurrWindow->bot_corner.row);
  refresh();
  CurrBuffer->buf_modified = YES;
}


/**************** marker routines *******************/

pascal MarkStream()
{
  put_marker(NO);
}

pascal MarkRect()
{
  put_marker(YES);
}


#define MARKERCHAR   0xB0

pascal Block_Cmd(cmd, rect)
  int  cmd;
  int  rect;
{
  register MARK *m   = &CurrBuffer->mark;

  m->marktype = (rect) ? RECT : NORMAL;

  if (m->nummarks)                   /* this is the 2nd mark              */
  {
    sort_marker();                   /* make sure region is defined right */
    nungetc(cmd);
    call_marked_cmd();
  }
}

pascal init_marker()
{
  MARK *m;

  if (!CurrBuffer)  return;

  m = &CurrBuffer->mark;
  if (m->nummarks)
  {
    m->nummarks = 0;    /* do this so DrawAllWindows() will drop the */
    DrawAllWindows();       /*   highlighting from the marked line.  */
  }
  m->nummarks = 0;
  m_begin = m_end = (HANDLE) NULL;      /* as these lines may go away */
  if (CurrBuffer->linemark.linesmarked)
    clear_linemarks();
}


/* put_marker - set up the marker structure */
pascal put_marker(rect)
  register int rect;           /* NO for normal mark, YES for column mark */
{
  register MARK *m   = &CurrBuffer->mark;

  m->marktype = (rect) ? RECT : NORMAL;

  if (m->nummarks)                   /* this is the 2nd mark              */
  {
    sort_marker();                   /* make sure region is defined right */
    if (DoMarkHighlight)
      highlight(rect);               /* highlight the marked text         */
    if (DoMarkCmd)
      call_marked_cmd();
  }
  else {                            /* we put the first of two markers in */
    m->startmark.mked_line = currentline;
    m->startmark.mked_col  = scr_col;
    m->startmark.linenum   = currlinenum;
    m->nummarks            = 1;
    CurrBuffer->changes++;           /* for the other windows */
    tty_outc(MARKERCHAR, CurrWindow->color);  RESTORE_CURSOR;
  }
}

/* sort_marker - sets m_begin, m_end, bcol and ecol & currentline to m_begin */
pascal sort_marker()
{
  register MARK *m   = &CurrBuffer->mark;
  register int  rect = (m->marktype == RECT);   /* a rectangular operation ? */

  /* Lines may have been inserted or deleted since the mark was set */
  m->startmark.linenum = cl_to_cln(m->startmark.mked_line);

  if (m->startmark.linenum <= currlinenum) {
    m_begin = m->startmark.mked_line;  bcol = m->startmark.mked_col;
    m_end   = currentline;             ecol = scr_col;
    m_begin_ln = m->startmark.linenum;
  }
  else {
    m_begin = currentline;             bcol = scr_col;
    m_end   = m->startmark.mked_line;  ecol = m->startmark.mked_col;
    m_begin_ln = currlinenum;
  }

  if (bcol > ecol && (rect || m_begin == m_end)) {
    bcol ^= ecol;  ecol ^= bcol;  bcol ^= ecol;       /* YES! switch them */
  }
  
  m->startmark.linenum   = m_begin_ln;
  m->startmark.mked_line = m_begin;
  m->startmark.mked_col  = bcol;
  m->endmark.mked_line   = m_end;
  m->endmark.mked_col    = ecol;
}


pascal call_marked_cmd()
{
  register MARK *m   = &CurrBuffer->mark;
  LINENUMBER  startln = m->startmark.linenum;

  /* Get the values in global variables to save code generated */
  m_begin = m->startmark.mked_line;    m_end = m->endmark.mked_line;
  bcol    = m->startmark.mked_col;     ecol  = m->endmark.mked_col;

  Marked_dispatch(m->marktype == RECT);   /* Perform the block command  */
  /* The current line may be gone, and init_marker() draws the windows */
  currentline = CurrBuffer->currentline = getnext(firstline, startln-1);
  currlinenum = CurrBuffer->currlinenum = lmin(lastlnum, startln);
  init_marker();                          /* Reset marker_exists to NO  */
  MAKE_WINDOW_BAD();

  set_new_cl(currentline, currlinenum, lineidx(currentline,bcol)+1, YES);
}


/* Marked_dispatch - decode marked-command and go to proper routine */
pascal Marked_dispatch(rect)
  register int rect;
{
  char *markcmd_err="bad command for marked text - type ESC to forget marking";
  char cmd;

b:
  if (!getarg(&cmd,"d(el),p(ick&clear),a(ppend),c(opy),i(ndent),w(rite)",1))
    return;

  switch (isalpha(cmd) ? tolower(cmd) : cmd)
  {
    case 'd'   : block_pick(9, YES, NO, rect);
                 break;
    case 'p'   : block_pick(CurrPickNum, YES, NO,  rect);
                 break;
    case 'a'   : block_pick(CurrPickNum, NO,  NO,  rect);
                 break;
    case 'c'   : block_pick(CurrPickNum, YES, YES, rect);
                 break;
    case _LEFT :
    case _RIGHT: 
    case TAB   :
    case BACKTAB:
                 nungetc(cmd);
                 /* fall into ... */
    case 'i'   : block_indent();
                 break; 
    case 'w'   : block_write(9, rect);
                 break;
    default    : err(markcmd_err);
                 goto b;
  }
}


/********************** COLUMNS AND TABS **************************/

/* The marks are screen columns. The routines which move text work with    */
/* 1-based positions in the text of a line, and these are not the same     */
/* if the line has tabs.                                                   */

/* text_pos - gives the position of the character which is at column col */
COLNUMBER pascal text_pos(line, col)
  HANDLE line;
  COLNUMBER col;
{
  MEM_DEREF_LINE(LINE *pLine, line);
  COLNUMBER endcol = linecol(line, pLine->numchars);

  if (col > endcol)                    /* in the free space */
    return pLine->numchars + (col - endcol) + 1;
  return lineidx(line, col) + 1;
}

/* rect_expand_tabs - changes tabs to blanks where a rectangle needs it */
/*   These are the tabs which are at least partly in the rectangle. If  */
/*   the rectangle will be deleted, they are also the tabs after it     */
/*   which would get another width.                                     */
pascal rect_expand_tabs(line, cln, deleting)
  HANDLE line;
  LINENUMBER cln;
  int deleting;
{
  MEM_DEREF_LINE(LINE *pLine, line);
  char *pText;
  COLNUMBER idx, col, next, width = ecol - bcol + 1;

  if (!UseRealTabs || !DOES_LINE_HAVE_TABS(pLine))
    return;

  for (idx = 0, col = 1;  idx < pLine->numchars;  idx++, col = next)
  {
    MEM_DEREF(pText, pLine->text);
    if (pText[idx] != '\t')
    {
      next = col + 1;
      continue;
    }

    next = jap_ntabstop(col);
    if (next <= bcol)
      continue;
    if (col > ecol &&
        (!deleting || jap_ntabstop(col - width) == next - width))
      continue;

    UndoDelete(CurrBuffer, cln, col, "\t", 1);
    UndoInsert(CurrBuffer, cln, col, NULL, next - col, YES);
    pText[idx] = tab_filler;
    BufPutc(line, col, tab_filler, next - col - 1, YES);
    idx += next - col - 1;
  }
}


/********************** MARKED DELETION ROUTINES ******************/

pascal block_delete()
{
  HANDLE  p, mbegin_next;

  LINE    *pLine;
  LINENUMBER  cln = m_begin_ln;

  /* If we are marking a portion of 1 line, do the rectangular delete proc */
  if (m_begin == m_end)
  {
    range_del_char(m_begin, cln, text_pos(m_begin, bcol),
                                 text_pos(m_begin, ecol), NO);
    return;
  }

  /* Save a pointer to the 2nd marked line in case m_begin is wiped out */
  MEM_DEREF_LINE(pLine, m_begin);
  mbegin_next = pLine->next;

  if (bcol == 1)       /* delete entire 1st marked line */
    PickDelLine(m_begin, cln);       /* the next line gets this number */
  else                /* delete the last part of the 1st marked line */
    range_del_char(m_begin, cln++, text_pos(m_begin, bcol),
                                   pLine->numchars, NO);

  /* delete the rest of the lines until the last marked line */
  for (p = mbegin_next;  p && p != m_end;  p = PickDelLine(p, cln))  ;

  /* now delete the last marked line - the whole line or just part of it */
  if (p == (HANDLE) NULL)
    return;
  MEM_DEREF_LINE(pLine, p);
  if (text_pos(p, ecol) >= pLine->numchars)
    PickDelLine(p, cln);
  else
    range_del_char(p, cln, 1, text_pos(p, ecol), NO);
}


/* rect_marked_delete - delete or blank out a rectangular area */
pascal rect_block_delete(blank)
  int blank;    /* do we delete the text, or blank it out */
{
  MEM_DEREF_LINE(LINE *pLine, m_begin);
  HANDLE   p;
  LINENUMBER  cln = m_begin_ln;

  for (p = m_begin;  p;  p = pLine->next)
  {
    MEM_DEREF_LINE(pLine, p);
    rect_expand_tabs(p, cln, !blank);
    range_del_char(p, cln++, text_pos(p, bcol), text_pos(p, ecol), blank);
    if (p == m_end) break;
  }
}


/* range_del_char - deletes or blanks out a part of a line */
pascal range_del_char(line, cln, scol, ecol, blank_it)
  HANDLE line;
  LINENUMBER cln;         /* line number of the line */
  COLNUMBER  scol, ecol;  /* positions in the text, not columns */
  int blank_it;
{
  MEM_DEREF_LINE(LINE *pLine, line);
  MEM_DEREF(char *pText, pLine->text);
  COLNUMBER n = pLine->numchars;
  COLNUMBER col = linecol(line, scol - 1);        /* undo wants a column */

  if (blank_it)
  {
    if (scol > n + 1)    /* the line ends before the area: nothing to blank */
      return;
    /* The old text ends with the line. The blanks after that are new. */
    if (scol <= n)
      UndoInsert(CurrBuffer, cln, col, pText+scol-1, min(ecol,n)-scol+1, NO);
    if (ecol > n)
      UndoInsert(CurrBuffer, cln, linecol(line, n), NULL,
                                             ecol - max(n, scol-1), YES);
    fill_with_char(pLine, pText + scol - 1, pText + ecol - 1, ' ');
    MEM_DEREF(pText, pLine->text);      /* in case we realloc()ed */
  }
  else
  {
    if (scol <= n)   /* starting column not past the end of the line */
    {
      COLNUMBER dellen = (min(ecol,n) - scol + 1);
      UndoDelete(CurrBuffer, cln, col, pText+scol-1, dellen);
      shift_left(pText, dellen, scol-1);
      memset(pText + n - dellen, '\0', dellen);
    }
  }

  pLine->numchars = strlen(pText);
  CurrBuffer->buf_modified = YES;
  MakePageDirty(line);
  MakePageDirty(pLine->text);
}

HANDLE pascal PickDelLine(hLine, cln)
  HANDLE hLine;
  LINENUMBER cln;
{
  UndoDelLine(CurrBuffer, cln, hLine);
  return del_line(hLine);
}

/************************** PICK ROUTINES *****************************/

pascal block_pick(which, dflag, copyflag, rect)
  int which, dflag, copyflag, rect;
{
  HANDLE  p;
  LINE    *pLine;
  char c = 'd';
  int  was_empty;

  if (is_own_pickbuf(which))
    return;

  /* Ask the user if they want to blank or delete the marked rectangle */
  if (rect && !copyflag &&
      !getarg(&c, "delete(d) or blank-out(b) column? (default d) : ", 1))
    return;                         /* nothing has been changed yet */

  mark_type[which] = (rect) ? RECT : NORMAL;
  clear_pickbuf(which, dflag);
  was_empty = (PickBuffer[which]->firstline == (HANDLE) NULL);

  if (rect) {
    rect_pick(which);
    if (!copyflag)
      rect_block_delete((tolower(c) == 'b') ? YES : NO);
    return;
  }

  if (m_begin == m_end)             /* we are doing only one line */
  {
    pickchars(which, m_begin, text_pos(m_begin, bcol), text_pos(m_begin, ecol));
    MEM_DEREF_LINE(pLine, m_begin);
    /* A piece of a line goes into a line, but not together with others */
    if (was_empty &&
        lineidx(m_begin,ecol) - lineidx(m_begin,bcol) < pLine->numchars) 
      mark_type[which] = PUSH;
  }
  else
  {
    /* Pick all characters from line m_begin to line m_end */
    MEM_DEREF_LINE(pLine, m_begin);
    pickchars(which, m_begin, text_pos(m_begin, bcol), pLine->numchars);
    for (p = pLine->next;  p && p != m_end;  p = pLine->next)
    {
      MEM_DEREF_LINE(pLine, p);
      pickchars(which, p, 1, pLine->numchars);
    }
    pickchars(which, m_end, 1, text_pos(m_end, ecol));
  }

  if (!copyflag) block_delete();
}


/* Rect_pick - picks a rectangular region into pick buffer 'which' */
pascal rect_pick(which)
  int which;
{
  HANDLE   p;
  register LINE *pLine;

  /* Pick the columns from the lines from m_begin to m_end */
  for (p = m_begin;  p;  p = pLine->next)
  {
    MEM_DEREF_LINE(pLine, p);
    rect_pickchars(which, p);
    if (p == m_end) break;
  }
}


/* rect_pickchars - puts the marked columns of a line into the pickbuf. */
/*   Tabs become blanks there, as the text can be put at any column.    */
pascal rect_pickchars(which, line)
  int  which;
  HANDLE line;
{
  BUFINFO *pb = PickBuffer[which];
  MEM_DEREF_LINE(LINE *pLine, line);
  LINE   *pNewLine;
  HANDLE p;
  char   *pText, *cltext;
  COLNUMBER col, idx, n = 0;

  p = inject(init_line(ecol - bcol + 2), pb->lastline, pb);

  MEM_DEREF_LINE(pNewLine, p);
  MEM_DEREF(pText,  pNewLine->text);
  MEM_DEREF(cltext, pLine->text);
  for (col = bcol;  col <= ecol;  col++)
  {
    if ((idx = lineidx(line, col)) >= pLine->numchars)
      break;
    pText[n++] = (cltext[idx] == '\t') ? tab_filler : cltext[idx];
  }
  pText[n] = '\0';
  pNewLine->numchars = strlen(pText);
}


/* pickchars - puts all chars from start to end into the pickbuf */
/*   These are positions in the text, not columns.                */
pascal pickchars(which, line, colStart, colEnd)
  int  which;
  COLNUMBER colStart, colEnd;
  HANDLE line;
{
  register BUFINFO *pb = PickBuffer[which];
  COLNUMBER  len = colEnd - colStart + 1;
  HANDLE p;
  MEM_DEREF_LINE(LINE *pLine, line);
  LINE   *pNewLine;
  char   *pText, *cltext;

  p = inject(init_line(pLine->numtext), pb->lastline, pb);

  MEM_DEREF_LINE(pNewLine, p);
  MEM_DEREF(pText,  pNewLine->text);
  MEM_DEREF(cltext, pLine->text);

  if (colStart > pLine->numchars || colEnd < colStart)
    len = 0;
  else
    len = min(colEnd, pLine->numchars) - colStart + 1;

  text_extend(pNewLine, len);
  MEM_DEREF(pText, pNewLine->text);     /* in case we realloc'ed */
  strncpy(pText, cltext + colStart - 1, len);
  pText[len] = '\0';
  pNewLine->numchars = strlen(pText);
  if (strchr(pText, '\t'))
    SET_LINE_HAS_TABS(pNewLine);
}


/* mark_write - write a block out to a file */
pascal block_write(which, rect)
  int which, rect;
{
  HANDLE  savep, p;
  LINE    *pLine;
  char    save_type;
  register BUFINFO *pb = PickBuffer[which];

  /* If we have a contiguous set of lines to write (not rectangular),then */
  /* we just need to call the normal write_file() routine. We call it with*/
  /* m_begin as the beginning of the buffer. We temporarily close off the */
  /* buffer at the line after m_end, then restore it.                     */
  if (!rect)
  {
#ifdef UNIX
    extern HANDLE WriteEndLine;
    WriteEndLine = m_end;
    write_file(NO, m_begin);
    WriteEndLine = (HANDLE) NULL;
#else
    MEM_DEREF_LINE(LINE *pMend, m_end);
    savep = pMend->next;
    pMend->next = NULL;
    write_file(NO, m_begin);
    pMend->next = savep;
#endif
    return;
  }

  savep = pb->lastline;       /* save end of current buffer */
  save_type = mark_type[which];
  block_pick(which, NO, YES, rect);
  mark_type[which] = save_type;

  if (savep == (HANDLE) NULL)
    p = pb->firstline;
  else
  {
    MEM_DEREF_LINE(pLine, savep);
    p = pLine->next;
  }

  write_file(NO, p);
  free_buf(p);
  if ((pb->lastline = savep) == NULL)
    pb->firstline = (HANDLE) NULL;
  else
    pLine->next = (HANDLE) NULL;
}


/* highlight the marked text */
pascal highlight(rect)
  int rect;
{
  HANDLE   p;
  LINE     *pLine;
  register int row;

  set_new_cl(m_begin, m_begin_ln, lineidx(m_begin, bcol) + 1, YES);
  REV_VIDEO;
  if (rect || m_begin == m_end)
  {
    rect_highlight();
    goto bye;
  }

  /* Highlight the first line of the marked region */
  MEM_DEREF_LINE(pLine, m_begin);
  range_print(m_begin, row = scr_row, bcol,
                                linecol(m_begin, pLine->numchars) - 1);

  for (p=pLine->next;  p && ++row <= CurrWindow->bot_corner.row;  p=pLine->next)
  {
    MEM_DEREF_LINE(pLine, p);
    if (p == m_end) {                   /* Highlight the last line */
      range_print(p, row, 1, ecol);
      break;
    }
    else
      range_print(p, row, 1, linecol(p, pLine->numchars) - 1);
  }

bye:
  Rev_VIDEO_OFF;
/*
  set_scr_col(ecol);
*/
}

/* highlight the marked text */
pascal rect_highlight()
{
  HANDLE   p;
  register LINE   *pLine;
  register int row = scr_row;

  /* Highlight the text from the current row to (at most) end of the screen */
  for (p = m_begin;  p && row <= CurrWindow->bot_corner.row;  p = pLine->next)
  {
    MEM_DEREF_LINE(pLine, p);
    range_print(p, row++, bcol, ecol);
    if (p == m_end) break;
  }
}

