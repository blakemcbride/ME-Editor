/****************************************************************/
/* screen.c - routines to manage the screen                     */
/*                                                              */
/* (C) Copyright 1986  Marc Adler     All Rights Reserved       */
/*                                                              */
/****************************************************************/

#include <stdio.h>
#include "defs.h"

SCREEN screen = { 80, 24 };
SCREEN DefaultScreen =   { 80, 24 };
SCREEN AlternateScreen = { 80, 43 };

unsigned Scr_Base=0xB800; /* base of the display (B000 or B800) */
char Backgrd = 00;        /* background color              */
char Foregrd = 07;        /* foreground color              */
char Color   = 07;        /* background and foreground     */
char NumWindows = 0;      /* are we in split screen mode ? */
char both = NO;           /* do both windows contain same file */
int  Highlite = 0;        /* Reverse Video enabled? */
char NoSnow = NO;

extern char ClrToEOL;

/* init_screen - initializes the screen parameters  -- called once from init */
pascal init_screen()
{
  getDisp();        /* PC needs to find out if we're using color or B&W */
  cursize();
#ifdef DOS
  if (IsVGA())
    AlternateScreen.length = 50;
#endif
}


/* WHOLE_NEW_SCREEN - clears the entire screen */
pascal WHOLE_NEW_SCREEN()
{
  abs_cursor_goto(1, 1);
  ERASE;
}


/************************ horizontal scrolling routines **********************/

pascal horizontal_scroll(dir)
  char dir;   /* 0 for left, 1 for right */
{
  register int scroll_amt = h_scroll;
  int width = CurrWindow->right - CurrWindow->left + 1;

  /* Never move by more than the window's width. The cursor would then be */
  /* off the other side, and cursor_goto() would scroll back, forever.    */
  if (scroll_amt > width)
    scroll_amt = width;
  if (scroll_amt < 1)
    scroll_amt = 1;

  if (dir)
    while (scr_col > CurrWindow->right) {
      CurrWindow->left += scroll_amt;   CurrWindow->right += scroll_amt;
    }
  else
    while (scr_col < CurrWindow->left) {
      CurrWindow->left -= scroll_amt;   CurrWindow->right -= scroll_amt;
    }

  if (CurrWindow->left < 1)
  {
    CurrWindow->left = 1;   CurrWindow->right = width;
  }

  DrawOneWindow(CurrWindow, YES);
  Cursor_msg();
  RESTORE_CURSOR;
}


/************************ refresh & window update routines *******************/

/* is_on_screen - returns scr_row if "line" is currently visible on screen */
pascal is_on_screen(line)
#ifdef VM
  HANDLE line;
#else
  LINE *line;
#endif /* VM */
{
  register LINE *p;
  register int i=CurrWindow->top_corner.row, BOTT=CurrWindow->bot_corner.row;

#ifdef VM
  HANDLE hLine;

  for (MEM_DEREF_LINE(p, hLine = CurrWindow->top);  p && hLine && i <= BOTT;
		   MEM_DEREF_LINE(p, hLine = p->next), i++)
    if (hLine == line) return(i);
#else
  for (p = CurrWindow->top;  p && i <= BOTT;  p = p->next, i++)
    if (p == line) return(i);
#endif /* VM */
  return (NO);
}


/* refresh - refreshes the screen */
pascal refresh()
{
  int  on_screen;

  /* The window must not get lines of a buffer which it does not show */
  if (!WIN_SHOWS_BUFFER())
  {
    fix_cursor();
    return;
  }

  /* If the current line is off the screen, we want to set the */
  /* line to appear at the middle row of the current window.   */
  if ((on_screen = scr_row = is_on_screen(currentline)) == NO)
    scr_row = CurrWindow->top_corner.row + (WINDOW_HEIGHT(CurrWindow) >> 1);
  CurrWindow->top = getnext(currentline, 
                            (LINENUMBER) CurrWindow->top_corner.row - scr_row);
  DrawOneWindow(CurrWindow, !on_screen);

  /* Now position the cursor to the row which the currentline is on */
  cursor_goto(scr_row = is_on_screen(currentline), scr_col);
  fix_cursor();
}

/* DrawAllWindows - the main routine to redisplay the screen */
pascal DrawAllWindows()
{
  WINDOW *w;

  /* Starting at the top line of the window, set new_image[] to point */
  /* to the lines from the top line to the top line + window_length.  */
  for (w = WindowList;  w;  w = w->next_window)
    if (w->win_visible)
    {
      DrawOneWindow(w, YES);
      if (!IS_CHILD_WIN(w) && w->bot_corner.col != screen.width-1)
      {
        register int  row;
        for (row = w->top_corner.row-1;  row < w->bot_corner.row;  row++)
         strdisp(row, w->bot_corner.col+1, w->bot_corner.col+1, w->color, "º");
      }
    }

  Show_All_Status_Lines();
  RESTORE_CURSOR;
}

/* show_changes - called after each command. Draws the other windows whose */
/*   text has changed, as they may show the same buffer.                    */
pascal show_changes()
{
  WINDOW *w;
  HANDLE hFirst;
  int    drawn = NO, popup = NO;

  if (!CurrWindow || !CurrBuffer || NumWindows < 2)
    return;

  CurrBuffer->lastlnum = lastlnum;      /* for the status lines */
  for (w = WindowList;  w;  w = w->next_window)
  {
    if (!w->buffer || !w->win_visible)
      continue;
    if (IS_CHILD_WIN(w))
      popup = YES;
    hFirst = (w->buffer == CurrBuffer) ? firstline : w->buffer->firstline;
    if (w != CurrWindow && w->shown_changes != w->buffer->changes)
    {
      /* Lines which were inserted above the first one are seen too */
      if (w->top_is_first || w->top == (HANDLE) NULL)
        w->top = hFirst;
      DrawOneWindow(w, YES);
      _Cursor_msg(w);
      drawn = YES;
    }
    w->shown_changes = w->buffer->changes;
    w->top_is_first  = (w->top == hFirst);
  }

  if (drawn && popup)                   /* it may have been drawn over */
    DrawAllWindows();
  if (drawn)
    RESTORE_CURSOR;
}

/* DrawOneWindow - does the repainting of the screen from top to bottom */
pascal DrawOneWindow(w, must)
  WINDOW *w;
  int must;              /* Refresh_part() needs to re-display ALL lines */
{
  register int i;
  register LINE *p;
  int wheight = WINDOW_HEIGHT(w);

#ifdef VM
  HANDLE h;
  HANDLE hLine = w->top;

#if defined(OS2) && defined(RHS)
  bSCRUPDATE--;
#endif

  for (MEM_DEREF_LINE(p, w->top), i = 0;  i < wheight;  i++)
#else
  for (p = w->top, i = 0;  i < wheight;  i++)
#endif /* VM */
  {
    if (must || w->image[i] == (char) ERR) 
    { /* line needs redrawing */
      w->image[i] = 0;
#ifdef VM
      if (hLine)
        print(hLine, i + w->top_corner.row - 1, w);
#else
      if (p)
        print(p, i + w->top_corner.row - 1, w);
#endif /* VM */
      else
      {
        ClrToEOL++;
        strdisp(i + w->top_corner.row - 1, w->top_corner.col,
                                         w->bot_corner.col, w->color, "");
        ClrToEOL--;
      }
    }
    if (p)
    {
#ifdef VM
      w->bottom = hLine;
      MEM_DEREF_LINE(p, hLine = p->next);
#else
      w->bottom = p;
      p = p->next;
#endif /* VM */
    }
  }

#if defined(OS2) && defined(RHS)
  bSCRUPDATE++;
  scrrefresh();
#endif
}


/* set_image_bad - force re_display by setting old to a ficticious address */
pascal set_image_bad(w, row1, row2)
  WINDOW *w;
  register int row1, row2;
{
  row1 = max(w->top_corner.row, row1);	/* insure no negativity */

  while (row1 <= row2)
    w->image[(row1++) - w->top_corner.row] = ERR;
}


pascal set43()
{
  int   len;
  
  if (NumWindows > 1)
  {
    err("You must have only 1 window on the screen to togle EGA mode");
bye:
    Show_All_Status_Lines();
    return;
  }

#ifdef UNIX
  err("The size of the screen is that of the terminal window");
  goto bye;
#endif

  if (!IsEGA())
  {
    err("You do not have an EGA card installed");
    goto bye;
  }

  if (screen.length > 25 || screen.width > 80)
  {
    len = 24;
    if (!DispDrvDisable())
      Toggle43LineMode(25);
    cursize();
  }
  else
  {
    len = AlternateScreen.length - 1;
    if (!DispDrvEnable())
      Toggle43LineMode(len+1);
  }

  screen.length = len;
  if (!IS_STATE(STARTING_UP))
  {
    CurrWindow->bot_corner.row = len;
    CurrWindow->bot_corner.col = screen.width - 1;
    CurrWindow->right = screen.width;
    DrawOneWindow(CurrWindow, YES);
  }
}

SetAltScreen(rows, cols)
{
  if (rows > 0)
    AlternateScreen.length = rows;
  if (cols > 0)
    AlternateScreen.width  = cols;
}
