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

BOOLEAN  IsUndoing = NO;
BOOLEAN  UndoEnable = YES;
UNDOINFO UndoInfo;
#ifdef UNIX
/* Lines can be much longer than under DOS, and memory is not a problem */
unsigned UndoMaxCmds = 1024;      /* Max # of cmds that can be undone */
unsigned UndoBufLength = 1024*1024;
#else
unsigned UndoMaxCmds = MAXUNDO;   /* Max # of cmds that can be undone */
unsigned UndoBufLength = 4096;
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

  UndoMaxCmds   = max(UndoMaxCmds, 2);  /* these come from the user */
  UndoBufLength = max(UndoBufLength, 256);

  uinfo = (UNDOINFO *) emalloc(sizeof(UNDOINFO));

  uinfo->undo_stack  = (UNDOREC *) emalloc(sizeof(UNDOREC) * UndoMaxCmds);
  /* Clear out the undo queue */
  for (i = 0;  i < UndoMaxCmds;  i++)
    uinfo->undo_stack[i].undo_cmd = NO_CMD;

  uinfo->undo_max   = UndoMaxCmds;
  uinfo->undo_index = -1;
  uinfo->undoBuf    = QueueAlloc(1, UndoBufLength, 0x0000);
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
  if (IS_DEFINING_CMD(buffer))
    u->undo_cmd |= DEFINING_CMD;
  return u;
#endif /* UNDO */
}


UndoGoto(buffer, linenum, col)
  BUFINFO *buffer;
  LINENUMBER linenum;
  COLNUMBER  col;
{
#ifdef UNDO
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

  if (!UndoEnable || IsUndoing)
    return NULL;

  if (UndoCollapse(buffer, cmd, linenum, col, szText, nchars))
    return UndoCurrRecord(buffer);

  u = UndoNewRecord(buffer, cmd, linenum, col, nchars);
  if (u && (cmd == U_DELETE || cmd == U_REPLACE) && szText)
    u->iCharIndex = QueueAddData(buffer->undo_info->undoBuf, szText, nchars);
  return u;
#endif /* UNDO */
}

UndoInsLine(buffer, linenum, col, cmd)
  BUFINFO *buffer;
  LINENUMBER linenum;
  COLNUMBER  col;
  int cmd;            /* either U_INSLINE or U_DELLINE */
{
#ifdef UNDO
  UNDOREC *u;

  if (!UndoEnable || IsUndoing)
    return;

  u = UndoCurrRecord(buffer);
  if (u && u->undo_cmd == cmd && u->undo_linenum == linenum)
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
    SET_DEFINING_CMD(buffer);
#endif /* UNDO */
}

UndoEndCommand(buffer)
  BUFINFO *buffer;
{
#ifdef UNDO
  UNDOREC *urec;

  if (buffer && buffer->undo_info)
  {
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
  
  if (u != NULL                            &&
      (u->undo_cmd & ~DEFINING_CMD) == cmd &&
       u->undo_linenum == linenum          &&
      (cmd==U_DELETE ? u->undo_column==col : u->undo_column+u->undo_numchars==col)
     )
  {
    if (cmd == U_INSERT)
      u->undo_numchars += nchars;
    else if (szText)      /* U_DELETE or U_REPLACE */
    {
      QUEUE *q = buffer->undo_info->undoBuf;
      QueueAddData(q, szText, nchars);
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
  int      len, start;


  if ((uinfo = CurrBuffer->undo_info) == NULL)
    return;

  end_uindex = uindex = uinfo->undo_index;

  if (uindex < 0 || uinfo->undo_stack[uindex].undo_cmd == NO_CMD)
  {
    err("No commands to undo");
    return;
  }

  IsUndoing++;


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
        for (i = urec->undo_numchars;  i > 0;  i -= sizeof(charbuf)-1)
        {
          int n = min(i, sizeof(charbuf)-1);
          start = (urec->iCharIndex + urec->undo_numchars - i)
                                          % uinfo->undoBuf->maxelements;
          s = QueueGetData(uinfo->undoBuf, charbuf, n, start);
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
        /* The text is now off the end of the queue */
        uinfo->undoBuf->qhead = urec->iCharIndex;
        if (urec->undo_numchars > 0)
          scr_col = urec->undo_column;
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
      case U_DELLINE :
        UndoSetPosition(urec);
        for (i = urec->undo_numchars;  i--;  )
          if (cmd == U_INSLINE)
            DeleteLine();
          else if (urec->undo_linenum > lastlnum)
          {
            /* It was the last line of the file, so put it after the end */
            end_of_line();
            split_line(currentline);
            scr_col = 1;
          }
          else
            insert_line();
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
