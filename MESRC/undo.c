/*****************************************************************************/
/*  UNDO.C                                                                   */
/*    This module implements ME's undo facility.                             */
/*                                                                           */
/*  (C) Copyright 1989  Magma Systems/Marc Adler  All Rights Reserved        */
/*  This software is for personal, non-commercial use only unless a valid    */
/*  run-time license is obtained from Magma Systems.                         */
/*****************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"

#define UNDO 1


extern UNDOREC *UndoNextRecord();
extern UNDOREC *UndoCurrRecord();
extern UNDOREC *UndoNewRecord();
#ifdef UNDO
static UndoGrowStack(), UndoSaveText();
#ifdef UNIX
static UndoDropMoves();
#endif
#endif

BOOLEAN  IsUndoing = NO;
BOOLEAN  UndoEnable = YES;
UNDOINFO UndoInfo;
#ifdef UNIX
/* Lines can be much longer than under DOS, and memory is not a problem */
unsigned UndoMaxCmds = 1024;      /* Max # of cmds that can be undone */
unsigned UndoBufLength = 1024*1024;
#define MOSTUNDOCMDS   1000000    /* what the user may ask for. Commands   */
#define MOSTUNDOBUF 1000000000    /*   and text which need more still fit. */
#else
unsigned UndoMaxCmds = MAXUNDO;   /* Max # of cmds that can be undone */
unsigned UndoBufLength = 4096;
#define MOSTUNDOCMDS   1000
#define MOSTUNDOBUF   32000
#endif


/*
  UndoCreate - creates a new undo record which will be handed back
  to a buffer.
*/
UNDOINFO *UndoCreate(buffer)
  BUFINFO *buffer;
{
#ifdef UNDO
  UNDOINFO *uinfo;
  int      i;

  /* These come from the user, and the memory must not be too large */
  UndoMaxCmds   = min(max(UndoMaxCmds, 2), MOSTUNDOCMDS);
  UndoBufLength = min(max(UndoBufLength, 256), MOSTUNDOBUF);

  uinfo = (UNDOINFO *) emalloc(sizeof(UNDOINFO));

  uinfo->undo_stack  = (UNDOREC *) emalloc(sizeof(UNDOREC) * UndoMaxCmds);
  /* Clear out the undo queue */
  for (i = 0;  i < UndoMaxCmds;  i++)
    uinfo->undo_stack[i].undo_cmd = NO_CMD;

  uinfo->undo_max   = UndoMaxCmds;
  uinfo->undo_index = -1;
  uinfo->undoBuf    = QueueAlloc(1, UndoBufLength, 0x0000);
  uinfo->total      = uinfo->lowest    = 0;
  uinfo->cmd_chars  = 0;
  uinfo->cmd_records = 0;
  return buffer->undo_info = uinfo;
#endif /* UNDO */
}

UndoTerminate(buffer)
  BUFINFO *buffer;
{
#ifdef UNDO
  if (buffer->undo_info)
  {
    QueueFree(buffer->undo_info->undoBuf);
    free((char *) buffer->undo_info->undo_stack);
    free((char *) buffer->undo_info);
  }
#endif /* UNDO */
}

UNDOREC *UndoNextRecord(buffer)
  BUFINFO *buffer;
{
#ifdef UNDO
  UNDOINFO *uinfo;

  if (buffer == NULL || (uinfo = buffer->undo_info) == NULL)
    return NULL;

#ifdef UNIX
  /* One command must fit, or it could be undone only in part */
  if (IS_DEFINING_CMD(buffer) && ++uinfo->cmd_records >= uinfo->undo_max)
    UndoGrowStack(uinfo);
#endif

  /* Increment the queue pointer, and wrap around if at the end */
  if (++uinfo->undo_index >= uinfo->undo_max)
    uinfo->undo_index = 0;
  return &uinfo->undo_stack[uinfo->undo_index];
#endif /* UNDO */
}

UNDOREC *UndoCurrRecord(buffer)
  BUFINFO *buffer;
{
#ifdef UNDO
  UNDOINFO *uinfo;

  if (buffer == NULL || (uinfo = buffer->undo_info) == NULL || uinfo->undo_index == -1)
    return NULL;
  return &uinfo->undo_stack[uinfo->undo_index];
#endif /* UNDO */
}

UNDOREC *UndoNewRecord(buffer, cmd, linenum, col, nchars)
  BUFINFO *buffer;
  int    cmd;
  LINENUMBER linenum;
  COLNUMBER  col;   /* the point of the insertion/replacement */
  int    nchars;    /* # of chars we are overwriting/inserting */
{
#ifdef UNDO
  UNDOREC *u;

  if ((u = UndoNextRecord(buffer)) == NULL)   /* pick buffers have no undo */
    return NULL;
  u->undo_linenum = linenum;
  u->undo_column  = col;
  u->undo_cmd     = cmd;
  u->undo_numchars = nchars;
  u->undo_serial  = buffer->undo_info->total;
  u->undo_sealed  = NO;
  u->undo_tabs    = TabsNumber();
  if (IS_DEFINING_CMD(buffer))
    u->undo_cmd |= DEFINING_CMD;
  return u;
#endif /* UNDO */
}


#ifdef UNDO
/* UndoGrowStack - doubles the number of records. The oldest comes first. */
static UndoGrowStack(uinfo)
  UNDOINFO *uinfo;
{
  int     i, oldmax = uinfo->undo_max;
  UNDOREC *new_stack = (UNDOREC *) emalloc(sizeof(UNDOREC) * oldmax * 2);

  for (i = 0;  i < oldmax;  i++)
    new_stack[i] = uinfo->undo_stack[(uinfo->undo_index + 1 + i) % oldmax];
  for ( ;  i < oldmax * 2;  i++)
    new_stack[i].undo_cmd = NO_CMD;
  free((char *) uinfo->undo_stack);
  uinfo->undo_stack = new_stack;
  uinfo->undo_max   = oldmax * 2;
  uinfo->undo_index = oldmax - 1;
}

/* UndoTextIndex - finds out where a saved char is in the circular buffer */
static int UndoTextIndex(uinfo, serial)
  UNDOINFO *uinfo;
  long     serial;
{
  QUEUE *q = uinfo->undoBuf;
  long  i  = (q->qhead - (uinfo->total - serial)) % q->maxelements;
  return (i < 0) ? i + q->maxelements : i;
}

/* UndoSaveText - keeps chars for a record which has had 'nbefore' of them */
static UndoSaveText(buffer, u, szText, nchars, nbefore)
  BUFINFO *buffer;
  UNDOREC *u;
  char    *szText;
  int     nchars, nbefore;
{
  UNDOINFO *uinfo = buffer->undo_info;
  QUEUE    *q     = uinfo->undoBuf;

#ifdef UNIX
  /* The text of one command must fit. If not, get a bigger buffer. */
  long need = nchars + ((IS_DEFINING_CMD(buffer) && uinfo->cmd_chars > nbefore)
                                           ? uinfo->cmd_chars : nbefore);
  if (need > q->maxelements)
  {
    QUEUE *bigger = QueueAlloc(1, (int) (need * 2), 0x0000);
    long  s;

    for (s = uinfo->lowest;  s < uinfo->total;  s++)
      QueueAddData(bigger, q->qdata + UndoTextIndex(uinfo, s), 1);
    QueueFree(q);
    q = uinfo->undoBuf = bigger;
  }
#endif

  QueueAddData(q, szText, nchars);
  uinfo->total     += nchars;
  uinfo->cmd_chars += nchars;
  if (uinfo->lowest < uinfo->total - q->maxelements)
    uinfo->lowest = uinfo->total - q->maxelements;
}
#endif /* UNDO */

/* UndoSeal - later changes will not become a part of the last record */
UndoSeal(buffer)
  BUFINFO *buffer;
{
#ifdef UNDO
  UNDOREC *u = UndoCurrRecord(buffer);

  if (u != NULL && !IsUndoing)
    u->undo_sealed = YES;
#endif /* UNDO */
}

#ifdef UNIX
/* UndoLoseMarks - called before a line is deleted. Notes which bookmarks it  */
/*   has, and where its text will be among the saved text. If 'add' is 1 then */
/*   what is saved next is the line break before the line.                    */
UndoLoseMarks(buffer, hLine, add)
  BUFINFO *buffer;
  HANDLE  hLine;
  int     add;
{
  int c;

  if (!UndoEnable || IsUndoing || buffer->undo_info == NULL)
    return;
  for (c = 0;  c < MAXMARKS;  c++)
    if (hLine && buffer->bookmarks[c].mked_line == hLine)
    {
      buffer->lostmarks[c].is_lost = YES;
      buffer->lostmarks[c].add     = add;
      buffer->lostmarks[c].serial  = buffer->undo_info->total;
    }
}

/* UndoFindMarks - gives the lines which an undo has restored their bookmarks */
static UndoFindMarks(uinfo, urec)
  UNDOINFO *uinfo;
  UNDOREC  *urec;
{
  struct lostmark *lost = CurrBuffer->lostmarks;
  LINENUMBER line;
  long s;
  int  c;

  for (c = 0;  c < MAXMARKS;  c++)
    if (lost[c].is_lost && lost[c].serial >= urec->undo_serial &&
                    lost[c].serial < urec->undo_serial + urec->undo_numchars)
    {
      line = urec->undo_linenum + lost[c].add;
      for (s = urec->undo_serial;  s < lost[c].serial;  s++)
        if (uinfo->undoBuf->qdata[UndoTextIndex(uinfo, s)] == '\n')
          line++;
      CurrBuffer->bookmarks[c].mked_line =
                                    getnext(CurrBuffer->firstline, line-1);
      lost[c].is_lost = NO;
    }
}
#endif

/* UndoDelLine - this is called before a whole line is deleted. It is kept  */
/*   as if the text and the line break were deleted. So consecutive lines   */
/*   share a record.                                                        */
UndoDelLine(buffer, linenum, hLine)
  BUFINFO *buffer;
  LINENUMBER linenum;
  HANDLE  hLine;
{
  LINE      *pLine, *pPrev;
  char      *szText;
  COLNUMBER col = 1;

  MEM_DEREF_LINE(pLine, hLine);
  if (!pLine->next && pLine->prev)     /* the last line: the break which */
  {                                    /* goes away is the one before it */
    MEM_DEREF_LINE(pPrev, pLine->prev);
    col = linecol(pLine->prev, pPrev->numchars);
#ifdef UNIX
    UndoLoseMarks(buffer, hLine, 1);
#endif
    UndoDelete(buffer, --linenum, col, "\n", 1);
  }
#ifdef UNIX
  else
    UndoLoseMarks(buffer, hLine, 0);
#endif

  MEM_DEREF_LINE(pLine, hLine);
  MEM_DEREF(szText, pLine->text);
  if (pLine->numchars)
    UndoDelete(buffer, linenum, col, szText, pLine->numchars);
  if (pLine->next)
    UndoDelete(buffer, linenum, col, "\n", 1);
}

/* UndoInsLines - this is called when 'nlines' whole lines were inserted */
UndoInsLines(buffer, linenum, nlines)
  BUFINFO *buffer;
  LINENUMBER linenum;
  int     nlines;
{
#ifdef UNDO
  buffer->changes++;
  if (UndoEnable && !IsUndoing && nlines > 0)
    UndoNewRecord(buffer, U_INSLINE, linenum, 1, nlines);
#endif /* UNDO */
}


UndoGoto(buffer, linenum, col)
  BUFINFO *buffer;
  LINENUMBER linenum;
  COLNUMBER  col;
{
#ifdef UNDO
#ifdef UNIX
  /* A movement by itself is not undone; it only ends the last change. In a */
  /* command which goes on to change the text, it says where to return to.  */
  if (UndoEnable && !IsUndoing && buffer && buffer->undo_info &&
                                           !IS_DEFINING_CMD(buffer))
    UndoSeal(buffer);
  else
#endif
  if (UndoEnable && !IsUndoing)
    UndoNewRecord(buffer, U_GOTO, linenum, col, 0);
#endif /* UNDO */
}

/* UndoDelete - this is called when we delete chars */
UNDOREC *UndoDelete(buffer, linenum, col, szText, nchars)
  BUFINFO *buffer;
  LINENUMBER linenum;
  COLNUMBER  col;        /* the point of the insertion/replacement */
  char   *szText;        /* abs address of deleted chars, NULL if inserting */
  int    nchars;         /* # of chars we are overwriting/inserting */
{
#ifdef UNDO
  UNDOREC *u;

  buffer->changes++;
  if (!UndoEnable || IsUndoing)
    return NULL;

  u = UndoInsert(buffer, linenum, col, szText, nchars, U_DELETE);
  if (u == NULL)
    return NULL;
  u->undo_cmd = U_DELETE;
  if (IS_DEFINING_CMD(buffer))
    u->undo_cmd |= DEFINING_CMD;
  return u;
#endif /* UNDO */
}


/* UndoInsert - this is called when we overstrike or insert chars */
UNDOREC *UndoInsert(buffer, linenum, col, szText, nchars, bInserting)
  BUFINFO *buffer;
  LINENUMBER linenum;
  COLNUMBER  col;        /* the point of the insertion/replacement */
  char   *szText;        /* abs address of deleted chars, NULL if inserting */
  int    nchars;         /* # of chars we are overwriting/inserting */
  int    bInserting;     /* TRUE if we are inserting, FALSE if overstriking */
{
#ifdef UNDO
  UNDOREC *u;
  int     cmd = (bInserting == U_DELETE) ? U_DELETE : 
                (bInserting) ? U_INSERT : U_REPLACE;

  buffer->changes++;
  if (!UndoEnable || IsUndoing)
    return NULL;

  if (UndoCollapse(buffer, cmd, linenum, col, szText, nchars))
    return UndoCurrRecord(buffer);

  u = UndoNewRecord(buffer, cmd, linenum, col, nchars);
  if (u && (cmd == U_DELETE || cmd == U_REPLACE) && szText)
    UndoSaveText(buffer, u, szText, nchars, 0);
  return u;
#endif /* UNDO */
}

UndoInsLine(buffer, linenum, col, cmd)
  BUFINFO *buffer;
  LINENUMBER linenum;
  COLNUMBER  col;
  int cmd;            /* U_INSLINE */
{
#ifdef UNDO
  UNDOREC *u;

  buffer->changes++;
  if (!UndoEnable || IsUndoing)
    return;

  u = UndoCurrRecord(buffer);
  if (u && (u->undo_cmd & ~DEFINING_CMD) == cmd && !u->undo_sealed
        && u->undo_linenum == linenum)
    /* Collapse consective InsertLine's */
    u->undo_numchars++;
  else
    UndoNewRecord(buffer, cmd, linenum, col, 1);
#endif /* UNDO */
}


UndoStartCommand(buffer)
  BUFINFO *buffer;
{
#ifdef UNDO
  if (buffer && buffer->undo_info)
  {
    SET_DEFINING_CMD(buffer);
    buffer->undo_info->cmd_records = 0;
    buffer->undo_info->cmd_chars   = 0;
  }
#endif /* UNDO */
}

#ifdef UNIX
/* UndoDropMoves - forgets the current command if it only moved the cursor. */
/*   An undo should take back a change, and movements would soon push the   */
/*   changes out of the history.                                            */
static UndoDropMoves(buffer)
  BUFINFO *buffer;
{
  UNDOINFO *uinfo = buffer->undo_info;
  int      i, n = uinfo->cmd_records;

  if (n == 0 || n >= uinfo->undo_max)
    return;
  for (i = 0;  i < n;  i++)
    if ((uinfo->undo_stack[(uinfo->undo_index - i + uinfo->undo_max)
                  % uinfo->undo_max].undo_cmd & ~DEFINING_CMD) != U_GOTO)
      return;
  for (i = 0;  i < n;  i++)
  {
    uinfo->undo_stack[uinfo->undo_index].undo_cmd = NO_CMD;
    if (--uinfo->undo_index < 0)
      uinfo->undo_index = uinfo->undo_max - 1;
  }
  uinfo->cmd_records = 0;
  UndoSeal(buffer);
}
#endif

UndoEndCommand(buffer)
  BUFINFO *buffer;
{
#ifdef UNDO
  UNDOREC *urec;

  if (buffer && buffer->undo_info)
  {
#ifdef UNIX
    UndoDropMoves(buffer);
#endif
    CLR_DEFINING_CMD(buffer);
    if ((urec = UndoCurrRecord(buffer)) != NULL && urec->undo_cmd != NO_CMD)
      urec->undo_cmd &= ~DEFINING_CMD;
  }
#endif /* UNDO */
}


UndoCollapse(buffer, cmd, linenum, col, szText, nchars)
  BUFINFO *buffer;
  int    cmd;
  LINENUMBER linenum;
  COLNUMBER  col;        /* the point of the insertion/replacement */
  char   *szText;        /* abs address of deleted chars, NULL if inserting */
  int    nchars;         /* # of chars we are overwriting/inserting */
{
#ifdef UNDO
  UNDOREC *u;
  
  u = UndoCurrRecord(buffer);
  
  if (u != NULL && !u->undo_sealed         &&
      (u->undo_cmd & ~DEFINING_CMD) == cmd &&
       u->undo_tabs == TabsNumber()        &&
       u->undo_linenum == linenum          &&
      (cmd==U_DELETE ? u->undo_column==col : u->undo_column+u->undo_numchars==col)
     )
  {
    if (cmd == U_INSERT)
      u->undo_numchars += nchars;
    else if (szText)      /* U_DELETE or U_REPLACE */
    {
      UndoSaveText(buffer, u, szText, nchars, u->undo_numchars);
      u->undo_numchars += nchars;
    }
    return TRUE;
  }
  else
    return FALSE;
#endif /* UNDO */
}

/*---------------------------------------------------------------------------*/
/*                                                                           */
/*                       ROUTINE TO PERFORM AN UNDO                          */
/*                                                                           */
/*---------------------------------------------------------------------------*/

int pascal DoUndo()
{
#ifdef UNDO
  UNDOINFO *uinfo;
  UNDOREC  *urec;
  int      uindex, start_uindex, end_uindex;
  int      i, cmd;
  char     *s;
  char     charbuf[257];
  int      oldhead;
  int      len, start, nbreaks;
  int      tabs_now = TabsNumber(), other_tabs = NO;
#ifdef UNIX
  HANDLE   hStart;
  int      moves;
#endif


  if ((uinfo = CurrBuffer->undo_info) == NULL)
    return;

  end_uindex = uindex = uinfo->undo_index;

  if (uindex < 0 || uinfo->undo_stack[uindex].undo_cmd == NO_CMD)
  {
    err("No commands to undo");
    return;
  }

  /* The text of an old command may have been overwritten by newer ones. */
  /* Restoring what is there now would damage the file.                  */
  for (;;)
  {
    urec = &uinfo->undo_stack[uindex];
    cmd  = urec->undo_cmd & ~DEFINING_CMD;
    if ((cmd == U_DELETE || cmd == U_REPLACE) && urec->undo_numchars > 0 &&
                                    urec->undo_serial < uinfo->lowest)
    {
      err("Can't undo any further: the text is no longer kept");
      return;
    }
    if (--uindex < 0)
      uindex = uinfo->undo_max - 1;
    urec = &uinfo->undo_stack[uindex];
    if (uindex == end_uindex || urec->undo_cmd == NO_CMD ||
                                    !(urec->undo_cmd & DEFINING_CMD))
      break;
  }
  uindex = end_uindex;

  CurrBuffer->changes++;
  IsUndoing++;
  GlobalCount = 1;       /* the routines which we call here repeat by it */


  /*
    Search backwards along the undo commands until we reach the last record
    of the previous logical command (a record with the DEFING_CMD bit cleared).
    Then move up one record so that we're positioned at the first undo
    record of the current logical command.
  */
  for (;;)
  {
    if (--uindex < 0)
      uindex = uinfo->undo_max - 1;
    urec = &uinfo->undo_stack[uindex];
    if (urec->undo_cmd == NO_CMD || !(urec->undo_cmd & DEFINING_CMD))
      break;
  }
  /* start_index points to the last record of the previos logical cmd */
  start_uindex = uindex;
  uindex = end_uindex;

  for (;;)
  {
    urec = &uinfo->undo_stack[uindex];

    /* Its column is one with the tab stops of that time */
    if (TabsUse(urec->undo_tabs))
      other_tabs = YES;

    /* The text may have been saved since the command */
    if ((urec->undo_cmd & ~DEFINING_CMD) != U_GOTO && urec->undo_numchars > 0)
      CurrBuffer->buf_modified = YES;

    switch (cmd = (urec->undo_cmd & ~DEFINING_CMD))
    {
      case U_GOTO :
        UndoSetPosition(urec);
        break;
        
      case U_DELETE :
        /* We deleted some characters. We must go back and re-insert them */
        UndoSetPosition(urec);
        MAKE_LINE_BAD(scr_row);
  insert_em:
        nbreaks = 0;
#ifdef UNIX
        /* Bookmarks of text which will move down to a new line go with it */
        hStart = currentline;
        MEM_DEREF_LINE(LINE *pStart, hStart);
        moves = lineidx(hStart, urec->undo_column) < pStart->numchars ||
                (urec->undo_column == 1 && urec->undo_numchars > 0 &&
                 uinfo->undoBuf->qdata[UndoTextIndex(uinfo,
                     urec->undo_serial + urec->undo_numchars - 1)] == '\n');
#endif
        oldhead = uinfo->undoBuf->qhead;
        for (i = urec->undo_numchars;  i > 0;  i -= sizeof(charbuf)-1)
        {
          int n = min(i, sizeof(charbuf)-1);
          start = UndoTextIndex(uinfo,
                               urec->undo_serial + urec->undo_numchars - i);
          s = QueueGetData(uinfo->undoBuf, charbuf, n, start);
          uinfo->undoBuf->qhead = oldhead;
          s[n] = '\0';

          /* Consecutive deletions share one record, so the text may have */
          /* line breaks anywhere. A null is what an overstrike at the    */
          /* end of a line has replaced.                                  */
          while (s < charbuf + n)
          {
            if (*s == '\0')
              s++;
            else if (*s == '\n')
            {
              split_line(currentline);
              nbreaks++;
              END_OF_WIN_BAD();
              scr_col = 1;
              s++;
            }
            else
            {
              char save;
              len = strcspn(s, "\n");
              save = s[len];
              s[len] = '\0';
              BufPuts(currentline, scr_col, s, YES);
              scr_col = linecol(currentline, lineidx(currentline,scr_col) + len);
              s[len] = save;
              s += len;
            }
          }
        }
#ifdef UNIX
        if (nbreaks && moves)
          for (i = 0;  i < MAXMARKS;  i++)
          {
            struct markpoint *m = &CurrBuffer->bookmarks[i];
            if (m->mked_line == hStart && m->mked_col >= urec->undo_column)
            {
              m->mked_line = currentline;
              m->mked_col += scr_col - urec->undo_column;
            }
          }
        UndoFindMarks(uinfo, urec);
#endif
        /* The text is now off the end of the queue */
        uinfo->undoBuf->qhead = UndoTextIndex(uinfo, urec->undo_serial);
        uinfo->total = urec->undo_serial;
        if (urec->undo_numchars > 0)
          scr_col = urec->undo_column;
        if (nbreaks)
          UndoSetPosition(urec);         /* go to where the text starts */
        else
          currlinenum = cl_to_cln(currentline);
        break;

      case U_REPLACE :
      case U_INSERT :
        /* We inserted some characters. We must go back and delete them */
        UndoSetPosition(urec);
        MAKE_LINE_BAD(scr_row);
        /* Delete the offending characters */
        for (i = urec->undo_numchars;  i--;  DeleteChar())  ;
        if (cmd == U_REPLACE)
          goto insert_em;
        break;
        
      case U_INSLINE :
        UndoSetPosition(urec);
        for (i = urec->undo_numchars;  i--;  )
          currentline = del_line(currentline);
        CurrBuffer->currentline = currentline;
        CurrBuffer->currlinenum = currlinenum;
        END_OF_WIN_BAD();
        break;
    } /* end switch */
    

    /* Dequeue the command */
    urec->undo_cmd = NO_CMD;

    /* Move to the prev undo record in this logical command */
    if (--uindex < 0)
      uindex = uinfo->undo_max - 1;

    /* Get out if we just processed the last record in this logical cmd */
    if (uindex == start_uindex)
      break;
  } 

  if (other_tabs)
  {
    TabsUse(tabs_now);
    if (CurrBuffer->window)
      set_image_bad(CurrBuffer->window, CurrBuffer->window->top_corner.row,
                                        CurrBuffer->window->bot_corner.row);
  }

  if (!Is_Interpreting && CurrBuffer->window && CurrBuffer->window->win_visible)
    refresh();

  IsUndoing--;
  uinfo->undo_index = uindex; /* put the local var back into the global one */
#endif /* UNDO */
}



UndoSetPosition(urec)
  UNDOREC *urec;
{
#ifdef UNDO
  scr_col = urec->undo_column;
  currlinenum = CurrBuffer->currlinenum = lmin(urec->undo_linenum, lastlnum);
  currentline = CurrBuffer->currentline = getnext(CurrBuffer->firstline, 
                                                  urec->undo_linenum-1);
  if (CurrBuffer->window && CurrBuffer->window->win_visible)
  {
    refresh();
    RESTORE_CURSOR;
  }
#endif /* UNDO */
}
