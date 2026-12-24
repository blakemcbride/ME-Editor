/*****************************************************************/
/* world.c - handles split screening and swapping environments   */
/*                                                               */
/* (C) Copyright 1986   Marc Adler    All Rights Reserved        */
/*****************************************************************/

#include <stdio.h>
#include "defs.h"

#ifdef OS2
#include <os2.h>
#include "backup.h"     
#endif

#ifdef OS2
/*** MACROS FOR ASYNCHRONOUS BACKUPS ***/
#define HOLD_OFF_BACKUPS  Suspend_Backups();
#define RESTORE_BACKUPS   Continue_Backups();
#else
#define HOLD_OFF_BACKUPS  
#define RESTORE_BACKUPS   
#endif /* OS2 */



/* modes for go_window() */
#define ABOVE  0
#define BELOW  1


/* need_line - gives a buffer a current line, and a first one, if it has none. */
/*   This is a pick buffer which is empty, or whose lines have been replaced.  */
pascal need_line(b)
  BUFINFO *b;
{
  if (b->currentline != (HANDLE) NULL)
    return;
  if (b->firstline == (HANDLE) NULL)
  {
    b->firstline = b->lastline = init_line(64);
    b->lastlnum = 1;
  }
  b->currentline = b->firstline;
  b->currlinenum = 1;
  b->save_col    = 1;
}


/* save_world - save the state of all the important global variables */
pascal save_world(mode)
  int  mode;
{
  BUFINFO *b = CurrBuffer;
  WINDOW  *w;

  if (b == NULL)
    return;

  w = CurrBuffer->window;

  if (mode == SAVE) {
    if (w)
    {
      w->cursor.row = scr_row;
      w->cursor.col = scr_col;
      w->savecln    = currlinenum;
      w->savecl     = currentline;
    }
    b->save_col    = scr_col;   /* for when it has no window */
    b->lastlnum    = lastlnum;
    b->firstline   = firstline;
    b->lastline    = lastline;
    b->currlinenum = currlinenum;
    b->currentline = currentline;
  }
  else {       /* mode is RESTORE */
    need_line(b);
    if (w)
    {
      scr_row   = w->cursor.row;
      scr_col   = w->cursor.col;
    }
    else
      scr_col   = (b->save_col) ? b->save_col : 1;
    currlinenum = b->currlinenum;
    lastlnum    = b->lastlnum;
    currentline = b->currentline;
    firstline   = b->firstline;
    lastline    = b->lastline;
    currfile    = b->filename;
  }
}

/*********************** split screen routines *************************/

char SplittingVertically = NO;

/* UserSplitVertically */
pascal UserSplitVertically()
{
  SplittingVertically = YES;
  split_world();
  SplittingVertically = NO;
}

/* split_world - performed when user types <SPLIT WINDOW> */
pascal split_world()
{
  char buf[MAXCHARS];

  if (getarg(buf, "file in other window? (<CR> for this file)", MAXCHARS))
  {
    unxplode_win();
    new_currfile(buf);
  }
}

/* sync_window - a macro can choose a buffer without choosing its window. This */
/*   makes the current window one which shows the current buffer. If there is  */
/*   none, the buffer of the current window becomes the current one.          */
pascal sync_window()
{
  WINDOW *w;

  if (!CurrWindow || !CurrWindow->buffer || !CurrBuffer ||
                                      CurrWindow->buffer == CurrBuffer)
    return;

  w = CurrBuffer->window;
  if (!w || !find_window(w->win_id) || w->buffer != CurrBuffer)
    for (w = WindowList;  w && w->buffer != CurrBuffer;  w = w->next_window)  ;
  if (w)
  {
    unxplode_win();
    CurrBuffer->window = CurrWindow = w;
  }
  else
  {
    CurrWindow->buffer->window = CurrWindow;
    set_currbuf(CurrWindow->buffer->buf_id);
  }
}

/* exit_split - performed when the user types <CLOSE WINDOW> */
pascal exit_split()
{
  WINDOW  *oldwindow;
  BUFINFO *oldbuf;
  int     is_pickbuf;

  sync_window();
  oldwindow  = CurrWindow;
  oldbuf     = CurrBuffer;
  is_pickbuf = (oldbuf->buf_id < 0 || IS_SYSBUF(oldbuf->buf_id));

  if (!check_split()) return;  /* make sure there's more than one window */

  /* If the current window is exploded, then unexplode it first */
  unxplode_win();

  if (!ObscureWindow(CurrWindow, NO))
  {
    err("Can't delete this window. Another window must be adjacent to it.");
    return;
  }

  /* Decrement the buffer's reference count. If there is no other window */
  /* with that buffer in it, then write the buffer out to disk.          */
  if (--CurrBuffer->reference_count < 1 && !is_pickbuf)
  {
    if (!write_file(YES, firstline))
    { 
      CurrBuffer->reference_count++; 
      return;
    } 
    flush_savebuf();
  }

  /* Set the new Current Window and the new Current Buffer. Do this here  */
  /* before any of the info associated with old window/buffer are free()d */
  /* Save first, as the other window may show the same buffer, and its    */
  /* old current line may have been deleted.                              */
  save_world(SAVE);
  CurrWindow = OtherWindow(oldwindow);
  SetWindowVisibility(VISIBLE);
  CurrBuffer = CurrWindow->buffer;
  CurrBuffer->window = CurrWindow;
  save_world(RESTORE);
  if (CurrBuffer == oldbuf || CurrBuffer->reference_count > 1)
    sync_both();                  /* go to the line this window was at    */

  /* Unlink the old buffer and the old window from their respective lists */
  if (oldbuf->reference_count < 1)  /* delete the buffer AND the window   */
    delete_buffer(oldbuf->buf_id);  /* del_buffer deletes the window too! */
  else
    KillWindow(oldwindow);          /* just delete the window, not the buf*/

  refresh();
  DrawAllWindows();
  Show_All_Status_Lines();
}

pascal GotoNextWindow()
{
  go_window(BELOW);
}

pascal GotoPrevWindow()
{
  go_window(ABOVE);
}

/* go_window - jumps to the prev position in other window */
pascal go_window(mode)
  int  mode;    /* ABOVE or BELOW */
{
  register WINDOW *oldwindow = CurrWindow;

  if (!check_split()) return;         /* there's no other window     */

  /* If the current window is exploded, then unexplode it first */
  unxplode_win();

  /* NOTE - we can't use set_currbuf() in the case where the two windows */
  /* contains the same buffer, cause the old window doesn't get restored */
  save_world(SAVE);                   /* save curr window's values   */

  if (mode == BELOW)
    CurrWindow = OtherWindow(oldwindow);
  else /* ABOVE - the one from which we would come here */
  {
    register WINDOW *w;
    for (w = OtherWindow(oldwindow);  OtherWindow(w) != oldwindow;
                                                         w = OtherWindow(w)) ;
    CurrWindow = w;
  }

  CurrBuffer = CurrWindow->buffer;
  CurrBuffer->window = CurrWindow;
  save_world(RESTORE);                /* restore new window's values */

  if (CurrBuffer->reference_count > 1)
    sync_both();
  refresh();
  Show_All_Status_Lines();
}


pascal new_currfile(fname)
  register char *fname;
{
  register LINE *p;
  WINDOW *oldwindow;
#ifdef UNIX
  BUFINFO *b = NULL;
  MY_FILE *f;
  char    name[MAXCHARS];

  /* A file which is open already must not get a second buffer, as the */
  /* changes in one of them would be lost. "$n" is a pick buffer.      */
  if (*fname && !(fname[0] == '$' && isdigit(fname[1]) && !fname[2]))
  {
    me_strncpy0(name, fname, sizeof(name));
    if ((f = BufferOpenFile(name)) != NULL)     /* which looks in $MEPATH */
      my_close(f);
    if ((b = find_bfname(name)) != NULL && b == CurrBuffer && CurrWindow)
      if (IS_STATE(STARTING_UP))                /* named twice */
        return(YES);
      else
        fname = "";                             /* another window for it */
  }
#endif

  HOLD_OFF_BACKUPS       // (DON)

  if (!*fname) {                   /* we're splitting on same file */
    save_world(SAVE);
    oldwindow  = CurrWindow;
    if (!AttachBufferToNewWindow(CurrBuffer))
    {
      RESTORE_BACKUPS                 // (DON)
      return(NO);
    }
#ifdef VM
    CurrWindow->top = (oldwindow->buffer == CurrBuffer) ? oldwindow->top
                                                        : currentline;
    set_new_cl(CurrWindow->top, cl_to_cln(CurrWindow->top), (COLNUMBER) 1, YES);
#else
    p = CurrWindow->top = oldwindow->top;
    set_new_cl(p, cl_to_cln(p), p->text, YES);
#endif /* VM */
    DrawAllWindows();
  }
  else                         /* spliting on a different file */
#ifdef UNIX
    if (b)
    {
      show_buffer(b->buf_id);           /* go to its window */
      Show_All_Status_Lines();
    }
    else
#endif
#ifdef UNIX
    if (!show_buffer(create_buffer(fname)))
    {
      RESTORE_BACKUPS
      return(NO);
    }
#else
    show_buffer(create_buffer(fname));
#endif

  RESTORE_BACKUPS          // (DON)
  return(YES);
}


pascal check_split()
{
  if (!OtherWindow(CurrWindow)) {
    err("There's no other window");
    return(NO);
  }
  return(YES);
}


/* sync_both - when the same buffer is in both windows, and we change */
/* windows, make sure that any lines deleted or added are reflected.  */
/* Otherwise, let's say we delete the firstline. When popping the     */
/* line information off the stack, we can inadvertantly set firstline */
/* to the old deleted firstline.                                      */
pascal sync_both()
{
  register LINE *p;
  LINENUMBER linenum;
  int saw_cl = NO;
#ifdef VM
  HANDLE hLine;
  MEM_DEREF_LINE(LINE *cl, CurrWindow->savecl);
#else
  LINE *cl = CurrWindow->savecl;
#endif /* VM */

  /* test if the old currentline still exists (ie - hasn't been deleted) */
#ifdef VM
  for (hLine=firstline, linenum=1;  hLine && !saw_cl;  hLine=p->next, linenum++)
    if (hLine == CurrWindow->savecl)  {
      saw_cl = YES;
      currentline = hLine;
      currlinenum = linenum;
      break;
    }
    else
    {
       MEM_DEREF_LINE(p, hLine);
       if (!p)  break;
    }
#else
  for (p = firstline, linenum = 1;  p && !saw_cl;  p = p->next, linenum++)
    if (p == cl)  {
      saw_cl = YES;
      currentline = cl;
      currlinenum = linenum;
    }
#endif /* VM */

  /* If the old currentline was deleted, approximate where to set the    */
  /* new currentline. Use the old currlinenum value to set the new cline.*/
  /* The call to min() is needed if a few lines were deleted at the end. */
  if (!saw_cl) {
    currlinenum = min(CurrWindow->savecln, lastlnum);
    currentline = getnext(firstline, currlinenum-1);
  }

  /* We assume the top line of the window has been deleted or altered.   */
  CurrWindow->top = (HANDLE) NULL;     /* force redisplay of the whole new window */
}
