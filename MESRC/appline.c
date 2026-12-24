/****************************************************************/
/* appline.c - main routines which puts text into the buffers,  */
/*              initializes buffer space                        */
/*                                                              */
/* (C) Copyright  1986  Marc Adler   All Rights reserved        */
/****************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"
#include "keys.h"

#ifdef OS2
#include <os2.h>
#include "backup.h"
#endif


#ifdef PALMERBAD
#define IS_WRITING_TO_SCREEN  ((!putting) || ShowPrompts > 1)
#else
#define IS_WRITING_TO_SCREEN  ((!putting&&!Is_Interpreting&&!IsUndoing) || ShowPrompts > 1)
#endif
#define IS_WIN_VISIBLE  (CurrBuffer->window && CurrBuffer->window->win_visible)

char EightBitAccept = NO;
extern char putting;
extern BOOLEAN IsUndoing;


/* Inject a new line "new" after "old" in the buffer. 'Old' can be NULL */
/* in the event that we are inserting into an empty buffer (but this    */
/* case should be taken care of by the case 'b->firstline == NULL')??   */
HANDLE pascal inject(new, old, b)
  HANDLE   new, old;
  BUFINFO  *b;
{
  LINE *lNew, *lOld;
  MEM_DEREF_LINE(lNew, new);

  MEM_LOCK(new);

  if (b->firstline == NULL)
  {
    b->firstline = b->lastline = new;
    lNew->next = lNew->prev = (HANDLE) NULL;
  }

  else
  {
    if (old)
    {
      MEM_DEREF_LINE(lOld, old);
      MEM_LOCK(old);

      lNew->next = lOld->next;
      lOld->next = new;

      if (old != b->lastline)
      {
        /* Make the next line's prev pointer point to 'new' */
        HANDLE hNewNext = lNew->next;
        MEM_DEREF_LINE(LINE *new_next, hNewNext);
        MEM_LOCK(hNewNext);

        new_next->prev = new;

        MEM_UNLOCK(hNewNext);
      }
      else
        b->lastline = new;

      MEM_UNLOCK(old);
    }
    else   /* inserting before the first line in the buffer */
    {
      b->firstline = new;
      lNew->next = (HANDLE) NULL;
    }

    lNew->prev = old;
  }

  b->lastlnum++;
  MEM_UNLOCK(new);
  return(new);
}


/* init_line - allocates buffer space of n bytes */
#ifdef VM
HANDLE pascal init_line(n)
#else
LINE  *pascal init_line(n)
#endif /* VM */
  int n;
{
  register LINE *p;
  HANDLE   hText;

#ifdef VM
  HANDLE h;
  if ((h = MEM_ALLOC(sizeof(LINE))) == (HANDLE) NULL)
  {
memerr:
    err("init_line() - MEM_ALLOC returns NULL");
    die(-1);
  }
  MEM_DEREF_LINE(p, h);
  if ((hText = MEM_ALLOC(n)) == (HANDLE) NULL)
    goto memerr;
  /*
    In the intervening MEM_ALLOC(), the page containing 'p' could have
    been swapped to disk. We must insure that 'p' is in memory for the
    next assignment.
  */
  MEM_DEREF_LINE(p, h);
  p->text = hText;
  p->numtext = n;
  return(h);
#else
  p = (LINE *) emalloc(sizeof(LINE));
  p->text = emalloc(n);
  p->numtext = n;
  return(p);
#endif
}

/* init_insert - links a line before the current line */
#ifdef VM
HANDLE pascal init_insert(newline)
  HANDLE newline;
#else
LINE *pascal init_insert(newline)
  register LINE *newline;         /* line to insert */
#endif /* VM */
{
#ifdef VM
  LINE *p;

  MEM_DEREF_LINE(p, currentline);
  inject(newline, p->prev, CurrBuffer);
  if (currentline == firstline)     /* take care of the links that */
  {                                 /* inject() failed to do       */
    MEM_DEREF_LINE(p, newline);
    p->next = currentline;
    MEM_DEREF_LINE(p, currentline);
    p->prev = firstline = newline;
  }
#else
  inject(newline, currentline->prev, CurrBuffer);
  if (currentline == firstline)     /* take care of the links that */
  {                                 /* inject() failed to do       */
    newline->next = currentline;
    currentline->prev = firstline = newline;
  }
#endif /* VM */
  return(newline);
}

/* insert_line - done when user presses <F2> */
pascal insert_line()
{
  register count = GlobalCount;

#ifdef OS2
  SyncAsynchWrt (CurrBuffer, HOLD);                   // DON
#endif

  UndoInsert(CurrBuffer, currlinenum, 1, "\n", count, YES);

  while (count-- > 0)
  {
    currentline = init_insert(init_line(8));
    MakePageDirty(currentline);
    lastlnum++;
  }

  if (IS_WRITING_TO_SCREEN) DRAW_TO_EOW();

  if (IS_WRITING_TO_SCREEN && auto_indent)
    autoindent();
  else
    beg_of_line();
  CurrBuffer->buf_modified = YES;
#ifdef OS2
  SyncAsynchWrt(CurrBuffer, RELEASE);                  //DON
#endif
}


/* get_text - main routine which inserts a character into the buffer. This */
/* routine will read and insert chars until a command key is pressed.      */
pascal get_text(iflag, c)
  register int iflag;      /* YES if we are INSERTING, NO if OVERSTRIKING  */
{
  extern BOOLEAN IsUndoing;
  register char *s;                     /* put chars at proper column      */
  int  show_it = (IS_WRITING_TO_SCREEN && IS_WIN_VISIBLE); /* YES if we should echo the input */
  int  maxsize;
  extern int  RightMargin;
  extern char WordWrapOn;
  int  numchars;
  LINE *pCL;
  char *currtext;
  extern char ClrToEOL;
  HANDLE hLine;                         /* where we are before the hook */
  BUFINFO *buffer;
  COLNUMBER col;

#ifdef OS2
  SyncAsynchWrt(CurrBuffer, HOLD);                    // (DON)
#endif

  MEM_DEREF_LINE(pCL, currentline);
  MEM_DEREF(currtext, pCL->text);

  /* Don't fill with blanks if we are just creating a new line */
  if (c != '\r' && c != '\n' && scr_col > linecol(currentline,pCL->numchars))
  {
    COLNUMBER endcol = linecol(currentline, pCL->numchars);
    UndoInsert(CurrBuffer, currlinenum, endcol, NULL, scr_col - endcol, YES);
    fill_with_char(pCL, currtext + pCL->numchars, 
    currtext+pCL->numchars+scr_col-linecol(currentline, pCL->numchars)-1, ' ');
  }

  s = abs_pos(currentline, scr_col);    /* absolute address of cursor pos  */

  if (c == '\r' || c == '\n')           /* a CR - split the current line   */
  {
#ifdef OS2
    if (CurrBuffer->buf_id & BUF_SYSBUF)
      ProcessWrite(currtext);
#endif
    split_line(currentline);
    goto show;
  }

  UndoInsert(CurrBuffer, currlinenum, scr_col, s, 1, (iflag || c == '\t'));

  BufPutc(currentline, scr_col, c, 1, (iflag || c == '\t'));

  /* The line must be in order before the hook, which may end in an error */
  MEM_DEREF(currtext, pCL->text);
  maxsize = pCL->numtext;
  if ((pCL->numchars = strlen(currtext)) >= maxsize-1)
    BufRealloc(pCL, maxsize);
  CurrBuffer->buf_modified = YES;
  hLine = currentline;
  buffer = CurrBuffer;
  col = scr_col;
  HookRun(EVENT_CHAR_INSERTED);

  /* The hook may have deleted the line or the buffer, or gone elsewhere */
  if (CurrBuffer != buffer || currentline != hLine)
  {
#ifdef OS2
    SyncAsynchWrt(CurrBuffer, RELEASE);
#endif
    return;
  }
  MEM_DEREF_LINE(pCL, currentline);     /* and it may have changed the text */
  MEM_DEREF(currtext, pCL->text);
  s = abs_pos(currentline, col);

  if (c == '\t' && !UseRealTabs && *s == '\t')   /* a tab character? */
  {
    *s = tab_filler;                    /* fill buffer with tab character */
    fill_TAB_FILL(s+1);
  }
  else
  {
    if (show_it)                        /* echo the char on the screen */
    { 
      ClrToEOL++;
      strdisp(scr_row-1,
             CurrWindow->top_corner.col,
             CurrWindow->bot_corner.col,
             CurrWindow->color, currtext+lineidx(currentline,CurrWindow->left));
      ClrToEOL--;
      IsUndoing++;  /* Turn undo recording off so right() won't gen a record */
      right();      /* Too much cursor movement during InsertString() - MAA */
      IsUndoing--;
    } 
    else 
    {
      if (c == '\t')              /* Insure that a TAB sets the correct col,*/
      {                           /*    especially in a macro.              */
        IsUndoing++;
        right();
        IsUndoing--;
      }
      else
        scr_col++;                /* Advance the cursor one column. */
    }
  }

  /* This is the easiest way to update NUMCHARS, since we don't know */
  /* if we're overstriking in the middle of the line, or at the end, */
  /* or even inserting.                                              */
  maxsize = pCL->numtext;
  MEM_DEREF(currtext, pCL->text);
  if ((pCL->numchars = strlen(currtext)) >= maxsize-1) /* not enough room?*/
    BufRealloc(pCL, maxsize);
  if (WordWrapOn && show_it && scr_col > RightMargin)
    do_wordwrap();

show:
  MakePageDirty(currentline);
  MakePageDirty(pCL->text);
  CurrBuffer->buf_modified = YES;
#ifdef OS2
  SyncAsynchWrt(CurrBuffer, RELEASE);                    //DON
#endif
}


/* split_line - splits a line in two when a newline is typed */
pascal split_line(old_line)
#ifdef VM
  HANDLE old_line;
#else
  register LINE *old_line;
#endif /* VM */
{
  register char *spl;
#ifdef VM
  HANDLE new_line;
#else
  register LINE *new_line;
#endif /* VM */
  int show_it = (IS_WRITING_TO_SCREEN && IS_WIN_VISIBLE);
  int ai_flag = NO;
  LINE *pLine;

  if (show_it)      /* show it on the screen? */
    EREOL(CurrWindow->color, CurrWindow->bot_corner.col);

  UndoInsert(CurrBuffer, currlinenum, scr_col, "\n", 1, YES);

#ifdef VM
  MEM_DEREF_LINE(pLine, currentline);
  currentline = inject(new_line = init_line(pLine->numtext),
                                                 old_line, CurrBuffer);
#else
  currentline = inject(new_line = init_line(NUMTEXT), old_line, CurrBuffer);
#endif /* VM */

  currlinenum++;   lastlnum++;
  if (old_line == lastline)
  {
    lastline = currentline;
    if (WIN_SHOWS_BUFFER())
      CurrWindow->bottom = lastline;
  }

  /* If the cursor is at the end of a line ('\0'), no splitting of */
  /* text is necessary, or else we split right before the cursor.  */
  spl = abs_pos(old_line, scr_col);
  if (*spl)
  {
#ifdef VM
    char *old_line_text;
    LINE *pOldLine, *pNewLine;

    MEM_DEREF_LINE(pOldLine, old_line);
    MEM_DEREF(old_line_text, pOldLine->text);
#endif /* VM */

#ifdef NOTDEF
    /* Remove trailing blanks in order to save space */
    if (*spl == ' ' && span_blanks(spl) == EOL)
    {
      *spl = '\0';
#ifdef VM
      pOldLine->numchars = strlen(old_line_text);
#else
      old_line->numchars = strlen(old_line->text);
#endif
    }
#endif

    BufPuts(new_line, 1, spl, NO);

#ifdef VM
    fill_with_char(pOldLine, spl, old_line_text + pOldLine->numchars - 1,'\0');
    MEM_DEREF_LINE(pNewLine, new_line);
    pOldLine->numchars -= pNewLine->numchars;
#else
    fill_with_char(old_line, spl, old_line->text + old_line->numchars - 1,'\0');
    old_line->numchars -= new_line->numchars;
#endif /* VM */

  }
  else          /* starting a brand new line, so possibly auto indent */
    if (!Is_Interpreting && auto_indent)
    {
      autoindent();
      ai_flag = YES;
    }

  if (!ai_flag) beg_of_line();

  if (show_it) {
    if (scr_row < CurrWindow->bot_corner.row) scr_row++;
    DRAW_TO_EOW();
    if (!ai_flag) beg_of_line();
  }
}

/* auto_indent - places the cursor under the first char of prev line */
pascal autoindent()
{
  register char *s;
  char *prevtext;
#ifdef VM
  LINE *cl_prev;
#endif /* VM */

  if (currentline != firstline && !IS_SYSBUF(CurrBuffer->buf_id))
  {
    /* find 1st non-blank char of previous line */
#ifdef VM
    LINE *pCL;
    MEM_DEREF_LINE(pCL, currentline);
    MEM_DEREF_LINE(cl_prev, pCL->prev);
    MEM_DEREF(s, cl_prev->text);
#else
    MEM_DEREF(s, currentline->prev->text);
#endif /* VM */
    for (prevtext = s;  isspace(*s);  s++)  ;
    set_scr_col(linecol(pCL->prev, s - prevtext)); /* set the cursor to that non-blank column */
  }
  else
    set_scr_col(1);
}

pascal QuoteChar()
{
  message("Type the character: ", YES);
  LastKeyPressed = raw_ngetc();
  self_insert();
}

pascal AppendLine()
{
  end_of_line();
  LastKeyPressed = '\r';
  self_insert();
}

pascal ToggleSevenBit()
{
  EightBitAccept = !EightBitAccept;
}

