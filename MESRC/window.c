/****************************************************************/
/* window.c - routines to manage the windows                    */
/*                                                              */
/* (C) Copyright 1986  Marc Adler     All Rights Reserved       */
/*                                                              */
/* HISTORY                                                      */
/*                                                              */
/* 7/12/87 - added code to let the user resize windows manually */
/*                                                              */
/****************************************************************/

#include <stdio.h>
#include "defs.h"
#include "keys.h"

#define FORALLWINDOWS(w)   for (w = WindowList;  w;  w = w->next_window)

WINDOW *CurrWindow = NULL;
WINDOW *WindowList = NULL;

unsigned TotalWindows = 0;


WINDOW *pascal init_window()
{
  return WindowCreate(1, 0, screen.length, screen.width - 1);
}

WINDOW *pascal WindowCreate(row1, col1, row2, col2)
{
  register WINDOW *w;

  w = (WINDOW *) emalloc(sizeof(WINDOW));

  w->left = 1;
  w->right = col2 - col1 + 1;
  w->top_corner.row = row1;
  w->top_corner.col = col1;
  w->bot_corner.row = row2;
  w->bot_corner.col = col2;
  w->cursor.col     = 1;
  w->cursor.row     = 1;

  w->win_visible = YES;
  w->buffer = NULL;
  w->color = Color;

  /* Link the window onto the END of the window list. This way, 
       DrawAllWindows() draws the most recently created windows last.
       So, all temp windows created by create_window() are not overwritten
       by their parent windows.
  */
  if (!WindowList)
    WindowList = w;
  else
  {
    WINDOW *p;
    for (p = WindowList;  p->next_window;  p = p->next_window)  ;
    p->next_window = w;
  }
  NumWindows++;
  w->win_id = ++TotalWindows;
  memset(w->image, ERR, sizeof(w->image));
  return w;
}

/* AttachBufferToNewWindow - links a buffer to a newly created window. Also, */
/* sets the current buffer to this one (along with the current window).   */
pascal AttachBufferToNewWindow(b)
  BUFINFO *b;
{
  register WINDOW *w, *split_w;
  extern char SplittingVertically;

  /* Make sure that all windows have their "true" dimensions. This draws */
  /* them, so it has to come before there is one without a buffer.       */
  if (CurrWindow)
    unxplode_win();

  w = init_window();
  split_w = CurrWindow;

  while (!NewWindowSize(split_w, w, SplittingVertically))
  {
    if ((split_w = split_w->next_window) == NULL)
      split_w = WindowList;

    /* If we went around in a full circle without finding a window to */
    /* split, then we can't show the new window.                      */
    if (split_w == CurrWindow)
    {
      UnlinkWindow(w);
      err("Window too small to create");
      return NO;
    }
  }

  return (AttachBufferToWindow(w, b));
}

pascal AttachBufferToWindow(w, b)
  register WINDOW  *w;
  register BUFINFO *b;
{
  BUFINFO *oldb = w->buffer;
  WINDOW  *w2;

  if (oldb != b)
  {
    b->reference_count++;               /* Another window for the buffer */
    if (oldb)                           /* and one less for the old one  */
    {
      oldb->reference_count--;
      if (oldb->window == w)
      {
        for (w2 = WindowList;  w2 && (w2 == w || w2->buffer != oldb);
             w2 = w2->next_window)  ;
        oldb->window = w2;
      }
    }
  }
  need_line(b);                         /* an empty pick buffer has none */
  b->window = CurrWindow = w;           /* Set the current window */
  w->buffer = CurrBuffer = b;           /* Set the current buffer */
  w->top    = b->firstline;             /* Set the top line of the window */
  w->win_visible = YES;

  return w->win_id;
}

/* find_window - returns a pointer to a window with the id */
WINDOW *pascal find_window(id)
  int id;
{
  register WINDOW *w;

  for (w = WindowList;  w && w->win_id != id;  w = w->next_window)  ;
  return (w);     /* b is either NULL or the correct buffer */
}

/******************* ROUTINES FOR SIZING A NEW WINDOW ***********************/
/* NewWindowSize - determines the dimensions of new window 'w' by splitting */
/*          the current window in half, either vertically or horizontally.  */
pascal NewWindowSize(win_to_split, new_win, is_vertical)
  WINDOW *win_to_split;
  WINDOW *new_win;
  int    is_vertical;
{
  if (NumWindows == 1)
    return YES;
    
  if (win_to_split == new_win)
    return NO;          /* We can't split ourselve */

  /* The new window always starts at the current window's upper-left point */
  new_win->top_corner.row = win_to_split->top_corner.row;
  new_win->top_corner.col = win_to_split->top_corner.col;

  if (is_vertical)      /* split vertically */
  {
    COLNUMBER old_topcol = win_to_split->top_corner.col;

    new_win->bot_corner.row = win_to_split->bot_corner.row;
    win_to_split->top_corner.col += WINDOW_WIDTH(win_to_split)/2;
    if ((new_win->bot_corner.col = win_to_split->top_corner.col - 2) <= 1 ||
                new_win->top_corner.col > new_win->bot_corner.col)
    {
      win_to_split->top_corner.col = old_topcol;
      return NO;
    }
    h_scroll = min(WINDOW_WIDTH(new_win) >> 1, h_scroll);
  }
  else                  /* split horizontally   */
  {
    int old_toprow = win_to_split->top_corner.row;

    new_win->bot_corner.col = win_to_split->bot_corner.col;
    win_to_split->top_corner.row += WINDOW_HEIGHT(win_to_split)/2;
    if ((new_win->bot_corner.row = win_to_split->top_corner.row - 2) <= 1 ||
                new_win->top_corner.row > new_win->bot_corner.row)
    {
      win_to_split->top_corner.row = old_toprow;
      return NO;
    }
  }

  new_win->right = new_win->left + WINDOW_WIDTH(new_win) - 1;
  win_to_split->right = win_to_split->left + WINDOW_WIDTH(win_to_split) - 1;
  return YES;
}


pascal WindowChangeColor()
{
  char  mode = 'b';
  int   cmd;
  
  for (;;)
  {
    message(
    "Press + or - to change color, 'f' or 'b' to change mode, ESC to exit", NO);
    if ((cmd = ngetc()) == ESC)
      break;
    if (cmd == '-')
    {
      if (mode == 'f')  --Foregrd;
      else              --Backgrd;
    }
    else if (cmd == '+')
    {
      if (mode == 'f')  ++Foregrd;
      else              ++Backgrd;
    }
    else if (cmd == 'f')
      mode = 'f';
    else if (cmd == 'b')
      mode = 'b';
    Color = ((Backgrd & 0x07) << 4) | (Foregrd & 0x0F);
    _wincolor(CurrWindow, Color);
    Foregrd &= 0x0F;    /* make sure that foreground and background */
    Backgrd &= 0x0F;    /*  are between 0 and 15                    */
    DrawOneWindow(CurrWindow, YES);
  }
  Show_All_Status_Lines();
}

pascal _wincolor(w, color)
  WINDOW *w;
  int    color;
{
  w->color = color;
}

/****************************************************************************/

RECT OldExplodedCoords;
COLNUMBER OldExplodedLeft, OldExplodedRight;

/* xplode_window - executes the <EXPLODE> command */
pascal xplode_currwin()
{
  if (!(CurrWindow->win_flags & WIN_EXPLODED)) /* do it only if not exploded */
  {
    explode_win(CurrWindow);
    set_image_bad(CurrWindow, 1, screen.length);  /* needed to get rid of status lines of other wins */
    refresh();
  }
}

pascal explode_win(window)
  WINDOW *window;
{
  register WINDOW *w;

  /*
    If a window is already exploded, unexplode it.
      (this needs to be done cause a macro can get us into this situation...)
  */
  for (w = WindowList;  w;  w = w->next_window)
    if (w->win_flags & WIN_EXPLODED)
    {
      SetWindowRect(w, OldExplodedCoords);
      w->left = OldExplodedLeft;   w->right = OldExplodedRight;
    }

  /* Make all of the windows invisible */
  SetWindowVisibility(INVISIBLE);
  window->win_visible = YES;         /* Make the desired window visible.*/

  window->win_flags |= WIN_EXPLODED;
  OldExplodedCoords = GetWindowRect(window);
  OldExplodedLeft = window->left;  OldExplodedRight = window->right;
  SetWindowRect(window, RectCreate(1, 0, screen.length, screen.width-1));
  window->left = 1;  window->right = screen.width;
}

/* unxplode_win - executed the <UNEXPLODE> command */
pascal unxplode_win()
{
  if (!(CurrWindow->win_flags & WIN_EXPLODED))
    return;
  SetWindowVisibility(VISIBLE);
  SetWindowRect(CurrWindow, OldExplodedCoords);
  CurrWindow->left = OldExplodedLeft;   CurrWindow->right = OldExplodedRight;
  DrawAllWindows();
  refresh();
  Show_All_Status_Lines();
}

pascal SetWindowVisibility(visibility)
  int  visibility;
{
  register WINDOW *w;

  /* Make ALL windows visible or invisible. */
  for (w = WindowList;  w;  w = w->next_window)
  {
    w->win_visible = (visibility && w->buffer);
    w->win_flags &= ~WIN_EXPLODED;
  }
}


/***************************************************************************/

#define ROW   1
#define COL   2

pascal UserMoveEdge()
{
  int  c;
  int  edgerow, edgecol;

  message("Pick an edge", NO);

  switch (c = ngetc())
  {
    case _DOWN  :
    case _UP    :
                  edgerow = (c == _DOWN) ? CurrWindow->bot_corner.row + 1
                                         : CurrWindow->top_corner.row - 1;
                  if (edgerow <= 1 || edgerow >= screen.length)
                  {
pickerr:            err("Can't pick that edge");
                    Show_All_Status_Lines();
                    return;
                  }
                  WinMoveEdge(ROW, edgerow);
                  break;
                  
    case _LEFT  :
    case _RIGHT :
                  edgecol = (c == _LEFT) ? CurrWindow->top_corner.col - 1
                                         : CurrWindow->bot_corner.col + 1;
                  if (edgecol <= 1 || edgecol >= screen.width - 1)
                    goto pickerr;
                  WinMoveEdge(COL, edgecol);
                  break;
  }
}


pascal WinMoveEdge(which, edge)
  int    which;         /* ROW or COL */
  int    edge;
{
  WINDOW *w;
  int    i = 0, c, incr;
  int    *edge_list[MAXWINDOWS+1];
  
  int    doing_row = (which == ROW);
  int    *upperleft, *bottomright;
  int    negative_key, positive_key;
  char   *move_msg;
  
  move_msg = (doing_row) ?
   "Use the UP and DOWN keys to move the window - press <ENTER> when done":
   "Use the LEFT and RIGHT keys to move the window - press <ENTER> when done";

  negative_key = (doing_row) ? _UP   : _LEFT;
  positive_key = (doing_row) ? _DOWN : _RIGHT;

  /* Make a list of addresses of all the points which must change. A */
  /* point will change if the window's edge is adjacent to the passed edge */
  FORALLWINDOWS(w)
  {
    if (doing_row)
    {
      upperleft = &w->top_corner.row;
      bottomright = &w->bot_corner.row;
    }
    else
    {
      upperleft = &w->top_corner.col;
      bottomright = &w->bot_corner.col;
    }

    if (i >= MAXWINDOWS)
      break;
    if (*upperleft-1 == edge)
      edge_list[i++] = upperleft;
    else if (*bottomright+1 == edge)
      edge_list[i++] = bottomright;
  }
  edge_list[i] = NULL;

  if (i <= 1)
  {
    err("There is no window which shares this edge");
    Show_All_Status_Lines();
    return;
  }

  for (;;)
  {
    message(move_msg, NO);

    if ((c = ngetc()) != negative_key && c != positive_key)
      break;
    incr = (c == negative_key) ? -1 : 1;
    for (i = 0;  edge_list[i];  i++)
      *edge_list[i] += incr;

    /* If the movement has made any of the windows too small, then undo it. */
    FORALLWINDOWS(w)
    {
      int  area = (doing_row) ? WINDOW_HEIGHT(w) : WINDOW_WIDTH(w);
      if (area < 2)
      {
        for (i = 0;  edge_list[i];  i++)        /* Go thru all the points */
          *edge_list[i] -= incr;                /*  and undo the change   */
        break;
      }
    }

    refresh();
    DrawAllWindows();
  }

  /* We must recalc the scrolling variables for all of the windows */
  if (!doing_row)
    FORALLWINDOWS(w)
    {
      h_scroll = min(WINDOW_WIDTH(w) >> 1, h_scroll);
      w->right = w->left + WINDOW_WIDTH(w) - 1;
    }
    
  Show_All_Status_Lines();
}


/*************************************************************************/
/*                     WINDOW DEBUGING ROUTINES                          */
/*************************************************************************/

#ifdef DEBUG
pascal WinDebug()
{
  register WINDOW *w;

  WHOLE_NEW_SCREEN();
  
  printf("ID R1 C1 R2 C2 Vis Flag    Filename\n");
  printf("-- -- -- -- -- --- ----  ------------\n");

  FORALLWINDOWS(w)
  {
  printf("%2d %2d %2d %2d %2d %3d %4d  %s\n",
    w->win_id,
    w->top_corner.row, w->top_corner.col,
    w->bot_corner.row, w->bot_corner.col,
    w->win_visible, w->win_flags,
    w->buffer->filename);
  }

  err("Windows Info");
  DrawAllWindows();
}
#endif
