#include <stdio.h>
#include "defs.h"

#define NOT_ADJACENT  00
#define ADJ_LEFT    0x01
#define ADJ_RIGHT   0x02
#define ADJ_OVER    0x04
#define ADJ_UNDER   0x08


/* WindowRemove - called mainly in the macro language when we want to */
/*                hide a window given its ID                          */
int WindowRemove(id)
  int  id;
{
  WINDOW *w = find_window(id);
  if (w)
  {
    KillWindow(w);
    DrawAllWindows();
  }
}


/* Remove all windows associated with the deleted buffer */
int pascal KillAllBufferWindows(b)
  BUFINFO *b;
{
  register WINDOW *w, *savenext;
  int killed = NO;

  unxplode_win();

  for (w = WindowList;  w;  w = savenext)
  {
    savenext = w->next_window;  /* in case w is freed and next is erased */
    if (w->buffer == b)         /* The buffer is in window w */
      killed = KillWindow(w);   /* So get rid of the window  */
  }
  return killed;
}

int pascal KillWindow(w)
  WINDOW *w;
{
  WINDOW *nextw;

  if (ObscureWindow(w, YES))    /* If another window is able to take this */
  {
    nextw = w->next_window;     /* Get next win before we free() w.       */
    UnlinkWindow(w);            /* window's place, then unlink the window */
    if (w == CurrWindow)
    {
      if ((CurrWindow = nextw) == NULL)
        CurrWindow = WindowList;
      if (CurrWindow)           /* We are not deleting the only window.   */
      {
        CurrBuffer = CurrWindow->buffer;
        CurrBuffer->window = CurrWindow;
        save_world(RESTORE);
      }
    }
    return YES;
  }

  /* We cannot kill the window associated with the buffer. */
  return NO;
}

int pascal ObscureWindow(cw, kill_it)
  register WINDOW *cw;
  int      kill_it;     /* NO if we only want to check if the window can die */
{
  register WINDOW *w;
  int      obscured_it = NO;
  
  /* If there is only 1 window (as in the case when we do <ESC> CTRL D */
  /*   on our only buffer), then we kill the window regardless.        */
  if (NumWindows <= 1 || IS_CHILD_WIN(cw))
    return YES;

  /* Go through all the windows finding windows which are adjacent to */
  /* the one we want to kill. Once we find an adj. window, resize it. */
  for (w = WindowList;  w;  w = w->next_window)
    if (w != cw && AreWindowsAdjacent(cw, w) != NOT_ADJACENT)
    {
      if (kill_it)
      {
        SetWindowRect(w, RectUnion(GetWindowRect(cw), GetWindowRect(w)));
        w->right = w->left + WINDOW_WIDTH(w) - 1;
      }
      return YES;
/*    obscured_it++;*/
    }
    
  return obscured_it;     /* > 0 if window cw was able to be obscured */
}

pascal UnlinkWindow(killw)
  register WINDOW *killw;
{
  register WINDOW *w;

  if (WindowList == killw) /* Delete the head */
    WindowList = killw->next_window;
  else                     /* Unlink from the Window List */
  {
    for (w = WindowList;  w->next_window != killw;  w = w->next_window) ;
    w->next_window = killw->next_window;
  }
  free(killw);
  NumWindows--;
}


int pascal AreWindowsAdjacent(w1, w2)
  WINDOW *w1, *w2;
{
  if (w1->top_corner.row == w2->top_corner.row &&
              w1->bot_corner.row == w2->bot_corner.row)
  {
    /* Can be left or right adjacent */
    if (w1->bot_corner.col == w2->top_corner.col-2)
      return (ADJ_RIGHT);
    else if (w1->top_corner.col == w2->bot_corner.col+2)
      return (ADJ_LEFT);
  }
  else if (w1->top_corner.col == w2->top_corner.col &&
              w1->bot_corner.col == w2->bot_corner.col)
  {
    /* Can be top or bottom adjacent */
    if (w1->bot_corner.row == w2->top_corner.row-2)
      return (ADJ_UNDER);
    else if (w1->top_corner.row == w2->bot_corner.row+2)
      return (ADJ_OVER);
  }

  return NOT_ADJACENT;
}

RECT RectUnion(r1, r2)
  RECT r1, r2;
{
  RECT r;
  
  r.row1 = min(r1.row1, r2.row1);
  r.row2 = max(r1.row2, r2.row2);
  r.col1 = min(r1.col1, r2.col1);
  r.col2 = max(r1.col2, r2.col2);
  return r;
}

RECT GetWindowRect(w)
  WINDOW *w;
{
  RECT r;
  
  r.row1 = w->top_corner.row;
  r.row2 = w->bot_corner.row;
  r.col1 = w->top_corner.col;
  r.col2 = w->bot_corner.col;
  return r;
}

pascal SetWindowRect(w, r)
  WINDOW *w;
  RECT r;
{
  w->top_corner.row = r.row1;
  w->bot_corner.row = r.row2;
  w->top_corner.col = r.col1;
  w->bot_corner.col = r.col2;
}

RECT RectCreate(row1, col1, row2, col2)
{
  RECT r;
  
  r.row1 = row1;
  r.row2 = row2;
  r.col1 = col1;
  r.col2 = col2;
  return r;
}
