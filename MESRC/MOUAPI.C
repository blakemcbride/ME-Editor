#include <stdio.h>
#include "keys.h"
#include "defs.h"
#include "mouse.h"

unsigned long get_time();

/***************************************************************************/
/*                                                                         */
/*                    MOUSE INTERFACE ROUTINES                             */
/*                                                                         */
/***************************************************************************/

#define CLICK_INTERVAL  (18 / 3)	/* 1/3 second = 6 clock ticks */

unsigned MouseHandle = 0;

InitMouse()
{
  unsigned status;
  struct PtrLoc loc;

  MouOpen(NULL, &MouseHandle);
  if (MouseHandle)
  {
    MouSetDevStatus(&status, MouseHandle);
    loc.ColPos = 0;
    loc.RowPos = 0;
    MouSetPtrPos(&loc, MouseHandle);
  }
}

MouseTerminate()
{
  if (MouseHandle)
    MOUSE_HideCursor();
}


int MouseGetc()
{
  struct EventInfo event;
  static lastrow = 0;                     /* position at last call */
  static COLNUMBER lastcol = 0;
  static unsigned lastmask = 0;
  static unsigned bSelecting = NO; 
  int    c = 0, i;
  HANDLE new_cl; 

  MouReadEventQue(&event, (unsigned far *) NULL, MouseHandle);
  event.Row++;

  /* See if the left button's status has changed */
  if ((lastmask & BUTTON1_DOWN) != (event.Mask & BUTTON1_DOWN))
    MouseProcessButton(&event,BUTTON1_DOWN,EVENT_LBUTTONCLICK,markline,&bSelecting);

  if ((lastmask & BUTTON2_DOWN) != (event.Mask & BUTTON2_DOWN))
    if (!MouseProcessButton(&event,BUTTON2_DOWN,EVENT_RBUTTONCLICK,NULL,&bSelecting))
      clear_linemarks();

  if ((lastmask & BUTTON3_DOWN) != (event.Mask & BUTTON3_DOWN))
    MouseProcessButton(&event,BUTTON3_DOWN,EVENT_MBUTTONCLICK,NULL,&bSelecting);


  if ((event.Mask & (MOVE_WITH_NO_BUTTONS|MOVE_WITH_BUTTON1|MOVE_WITH_BUTTON2))
      && CurrWindow) 
  {

    /* Scroll down if the mouse is below the bottom */
    if (event.Row >= CurrWindow->bot_corner.row)
    {
      MOUSE_HideCursor();
      if (event.Col > lastcol)
      { 
        go_bottom();
        down();
      }
      else
      {
        home();
        up(); 
      } 
    }

#ifdef NOTDEF
    /* Scroll up if the mouse is at the top */
    else if (event.Row <= CurrWindow->top_corner.row &&
             currlinenum > 1)
      up();
#endif

    /* Scroll right if the mouse is at the right edge */
    if (event.Col >= CurrWindow->bot_corner.col)
    {
      MOUSE_HideCursor();
      right();
    }

    /* Scroll left if the mouse is at the left edge */
    else if (event.Col <= CurrWindow->top_corner.col &&
             CurrWindow->left > 1)
    {
      MOUSE_HideCursor();
      left();
    }

    else
    {
      /* Watch out for the side effects in the next two stmts. We */
      /*  should NOT relax aliasing in the compiler.              */
      if (bSelecting)
      { 
        for (i = abs(event.Row - lastrow);  i;  i--)
          nungetc((event.Row > lastrow) ? _DOWN : _UP);
        for (i = abs(event.Col - lastcol);  i;  i--)
          nungetc((event.Col > lastcol) ? _RIGHT : _LEFT);
      } 
    } 


    if ((bSelecting & BUTTON1_DOWN))
    { 
      /*
         We mark the current line if either we just pressed the left
         button or we held the left button down & moved vertically.
      */
      if ((lastmask & BUTTON1_DOWN) == NO || event.Row != lastrow)
      { 
        MOUSE_HideCursor();
        markline();
      } 
    } 

    fix_cursor();               /* Make sure the cursor's in a good place. */
    Cursor_msg();               /* Update the status line */
#ifdef NOTDEF
    MOUSE_ShowCursor();
#endif
  }

  lastrow  = event.Row;
  lastcol  = event.Col;
/*
  lastrow  = scr_row;
  lastcol  = scr_col - CurrWindow->left;
*/
  lastmask = event.Mask;

  return c;
}


MouseProcessButton(event, button_down_mask, hook_event, clickfunc, bSelecting)
  struct   EventInfo *event;
  unsigned button_down_mask;
  int      hook_event;
  int      (pascal *clickfunc)();
  unsigned *bSelecting; 
{
  HANDLE new_cl; 

  if (event->Mask & button_down_mask)
  { 
    /* We pressed the button. Move the editing cursor to that pos. */
    set_new_cl(new_cl = getnext(currentline, (LINENUMBER) event->Row - scr_row),
               currlinenum + (event->Row - scr_row), 
               lineidx(new_cl, event->Col+CurrWindow->left) + 1, YES);
    event->Col = scr_col - CurrWindow->left;

    /* Wait for the user to click or drag the mouse */ 
    if (WaitForClick(event, button_down_mask, CLICK_INTERVAL) == NO)
    {
      /* We timed out or moved the mouse, so we want to Select blocks */ 
      *bSelecting |= button_down_mask;
      return NO;
    }
    else
    {
      /* We clicked, so just mark the current line */ 
      MOUSE_HideCursor();
      if (HookRun(hook_event))
      { 
        refresh();
        Cursor_msg();               /* Update the status line */
      } 
      else if (clickfunc)
        (*clickfunc)();
#ifdef NOTDEF
      MOUSE_ShowCursor();
#endif
      return YES;
    }
  } 

  /* Process a button-up event */
  else
  {
    *bSelecting &= ~button_down_mask;
    return NO;
  }
}


UFARFUNC MouOpen(name, handle)
  char far *name;
  unsigned far *handle;
{
  if (MOUSE_Init())
  {
    *handle = -1;                   /* if yes, give dummy handle */
    MOUSE_SetSpeed(8, 8);           /* set mickey/pixel ratio to 1:1 */
    MOUSE_SetCursorMode(0, 0x77FF, 0x7700); 
    MOUSE_ShowCursor();
    return 0;                       /* and return no error */
  }
  else
  {
    *handle = 0;
    return(ERROR_MOUSE_NO_DEVICE); /* else, return no mouse err */
  }
}


UFARFUNC MouReadEventQue(event, pfWait, handle)
  struct   EventInfo far *event;	/* ptr to event structure  */
  unsigned far *pfWait;			/* FALSE if we should wait */
  unsigned handle;			/* mouse handle 	   */
{
  static lastrow;                       /* position at last call   */
  static lastcol;
  int    row, col;
  int    button;

  event->Time = -1L;                    /* put in dummy time figure */
  event->Mask = 0;                      /* first, blank button info */

  MOUSE_GetStatus(&button, &col, &row);
  row /= 8;  col /= 8;			/* convert Mickeys to screen */

  if (row - lastrow || col - lastcol)   /* if we moved */
  {
    if (button & 1)                 	/* if the left button is down   */
      event->Mask |= MOVE_WITH_BUTTON1; /*   then set appropriate bit   */
    if (button & 2)                 	/* if the right button down     */
      event->Mask |= MOVE_WITH_BUTTON2; /*   then set appropriate bit   */
    else if (!(button & 1))         	/* if no buttons, but motion    */
      event->Mask |= MOVE_WITH_NO_BUTTONS;  /* then set apporpriate bit */
  }

  if (button & 1)                   	/* if the left button is down	*/
    event->Mask |= BUTTON1_DOWN;    	/*   then set appropriate bit	*/
  if (button & 2)                   	/* if the right button down  	*/
    event->Mask |= BUTTON2_DOWN;    	/*   then set appropriate bit	*/

  event->Row = lastrow = row;    	/* return row    */
  event->Col = lastcol = col;    	/* return column */

  return 0;                         	/* return no error */
}


UFARFUNC MouSetDevStatus(status, handle)
  unsigned far *status;
  unsigned handle;
{
}

UFARFUNC MouGetNumQueEl(info, handle)
  struct   QueInfo far *info;
  unsigned handle;
{
  info->Events = 1;
}

UFARFUNC MouSetPtrPos(loc, handle)
  struct   PtrLoc far *loc;
  unsigned handle;
{
  MOUSE_SetPos(loc->ColPos, loc->RowPos);
}


#undef TEST
#ifdef TEST

typedef unsigned HANDLE;

HANDLE MouseHandle;


main()
{
  EVENT event;

  if (MouOpen((char far *) NULL, (unsigned far *) &MouseHandle))
    exit(1); 
    
  for (;;)
  { 
    if (kbhit())  break; 

    GetMouseMessage(&event);

    if (!event.message)
      continue;

    MOUSE_HideCursor();
    
    switch (event.message)
    {
      case EVENT_LBUTTONDOWN :
        printf("LBUTTON_DOWN  <%d,%d> [%x]\n",
		 HIWORD(event.lParam), LOWORD(event.lParam), event.wParam);
        break;

      case EVENT_RBUTTONDOWN :
        printf("RBUTTON_DOWN  <%d,%d> [%x]\n",
		 HIWORD(event.lParam), LOWORD(event.lParam), event.wParam);
        break;

      case EVENT_LBUTTONUP :
        printf("LBUTTON_UP  <%d,%d> [%x]\n",
		 HIWORD(event.lParam), LOWORD(event.lParam), event.wParam);
        break;

      case EVENT_RBUTTONUP :
        printf("RBUTTON_UP  <%d,%d> [%x]\n",
		 HIWORD(event.lParam), LOWORD(event.lParam), event.wParam);
        break;

      case EVENT_MOUSEMOVE :
        printf("MOUSE_MOVE  <%d,%d> [%x]\n",
		 HIWORD(event.lParam), LOWORD(event.lParam), event.wParam);
        break;

      default :
        break;
    }

    MOUSE_ShowCursor();
  } 
}


GetMouseMessage(event)
  EVENT *event;
{
  static unsigned lastmask = 0;
  struct EventInfo ei;	/* ptr to event structure  */
  unsigned pfWait = FALSE;
  
  event->message = 0;

  if (!MouseHandle)
    return 0;
    
  MouReadEventQue((struct EventInfo far *) &ei, (unsigned far *) &pfWait,
			MouseHandle);

  if ((lastmask & BUTTON1_DOWN) != (ei.Mask & BUTTON1_DOWN))
  {
    event->message = (lastmask & BUTTON1_DOWN) ? EVENT_LBUTTONUP 
					       : EVENT_LBUTTONDOWN;
  }

  else if ((lastmask & BUTTON2_DOWN) != (ei.Mask & BUTTON2_DOWN))
  {
    event->message = (lastmask & BUTTON2_DOWN) ? EVENT_RBUTTONUP 
					       : EVENT_RBUTTONDOWN;
  }

  else if (ei.Mask & MOVE_WITH_BUTTON1 ||
  	   ei.Mask & MOVE_WITH_BUTTON2 ||
           ei.Mask & MOVE_WITH_NO_BUTTONS)
  {
    event->message = EVENT_MOUSEMOVE;
  }

  lastmask = ei.Mask;

  if (event->message)
  {
    event->lParam = MAKELONG(ei.Col, ei.Row);
    event->wParam = getshift();
    return TRUE;
  }
  else 
    return FALSE;
}

MouseInit()
{
  if (MouOpen((char far *) NULL, (unsigned far *) &MouseHandle))
  {
    MOUSE_ShowCursor();
  }
}


#endif /* TEST */

#include <dos.h>

WaitForClick(event, button_mask, interval)
  struct EventInfo *event;
  unsigned button_mask; 
{
  unsigned long finaltime = get_time() + interval;

  while (get_time() <= finaltime)
  {
    MouReadEventQue(event, (unsigned far *) NULL, MouseHandle);

    /* See if the button was released. If so, we clicked; return YES */
    if ((event->Mask & button_mask) == 0)
    {
      event->Row++;
      return YES;
    }
    /* If we moved the mouse, then we did ot click */
    if (event->Mask & (MOVE_WITH_NO_BUTTONS|MOVE_WITH_BUTTON1|MOVE_WITH_BUTTON2))
    {
      event->Row++;
      return NO;
    }
  }

  /* We timed out, so we don't have a click */
  return NO;
}

unsigned long get_time()
{
  union REGS r;

  r.h.ah = 0;
  int86(0x1A, &r, &r);
  return ((long) r.x.cx << 16) | r.x.dx;
}
