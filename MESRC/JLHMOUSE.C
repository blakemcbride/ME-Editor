/*===========================================================================*/
/*                                                                           */
/* File    : JLHMOUSE.C                                                      */
/*                                                                           */
/* Purpose : This is Larry Hinsley's idea of what the ME mouse interface     */
/*           should be like. He doesn't show the mouse cursor, but ties      */
/*           the mouse movements into cursor movements. When a button is     */
/*           pressed, he returns a keyboard code to kb(). (Either MOUSE_LEFT,*/
/*           MOUSE_MIDDLE, or MOUSE_RIGHT).                                  */
/*                                                                           */
/* History : 3/1/89 - uploaded to MAGMA BBS                                  */
/*           3/10/89 - comments added by marc adler                          */
/*                                                                           */
/* (C) Copyright 1989 Marc Adler/Magma Systems     All Rights Reserved       */
/*===========================================================================*/

#include <stdio.h>
#include <dos.h>
#include "defs.h"
#include "keys.h"

#define UFARFUNC      unsigned far pascal
#define LEFT_BUTTON   0x01
#define RIGHT_BUTTON  0x02
#define MIDDLE_BUTTON 0x04

typedef struct mouseparams
{
  int m1, m2, m3, m4;
} MOUSEPARAMS;


//jlh  mouse.c : basic mouse routines (modified)

void MOUSECALL(p)
  MOUSEPARAMS *p;
{
  union REGS r;

  r.x.ax = p->m1;
  r.x.bx = p->m2;
  r.x.cx = p->m3;
  r.x.dx = p->m4;
  int86(0x33, &r, &r);      /* call the mouse interrupt */
  p->m1 = r.x.ax;
  p->m2 = r.x.bx;
  p->m3 = r.x.cx;
  p->m4 = r.x.dx;
}


/* Microsoft mouse function 0 */
int MOUSE_Init()     /* Function returns 0 if mouse software not installed */
{
  MOUSEPARAMS  p;
  unsigned     ver;

#ifdef TC
   ver=_osmajor;
#else
#ifdef MSC
  ver = (_osversion & 0x00FF);  /* isolate the major release number */
#else
  ver = _osversion;
#endif
#endif

  if (ver < 3)
    return (0);       /* need Dos 3.0 or higher to use these mouse routines */

  memset((char *) &p, 0, sizeof(p));
  MOUSECALL(&p);              /* status returned in tail->m1, if 0 then not */
  return (p.m1);
}

int MOUSE_GetButton()           /* uses mouse function 3 */
{
  MOUSEPARAMS p;

  p.m1    = 3;
  MOUSECALL(&p);
  return p.m2;
}

void MOUSE_ReadMotion(curx, cury)   /* mouse function 11 */
  int  *curx, *cury;
{
  MOUSEPARAMS p;

  p.m1    = 11;
  MOUSECALL(&p);
  *curx   = p.m3;
  *cury   = p.m4;
}

/* function to set the mickey to pixel ratio */
void MOUSE_SetSpeed(x, y)          /* function 15 */
  int  x, y;
{
  MOUSEPARAMS p;

  p.m1 = 15;                /* function # */
  p.m3 = x;                 /* horizontal mickey/pixel ratio */
  p.m4 = y;                 /* vertical mickey/pixel ratio   */
  MOUSECALL(&p);
}

//---------------
// end of mouse.c
//---------------

//jlh  mouapi.c : mouse interface routines (completely redone)

unsigned MouseHandle = 0;

InitMouse()
{
  if ((MouseHandle = MOUSE_Init()) != 0)
    MOUSE_SetSpeed(8, 8);
}

MouseTerminate()
{
}

int MouseGetc()
{
  static int lastlb, lastmb, lastrb, rowrem, colrem;
  int row, col, button, amt, lb, mb, rb;

  if (!MouseHandle || OnStatusLine)     // ignore mouse while on status line
    return 0;

  MOUSE_ReadMotion(&col, &row);

  /*
    Process vertical movement
  */
  amt    = (row + rowrem) / 8;
  rowrem = (row + rowrem) % 8;
  if (amt)
  {
    if (amt > 0)
      while (amt--)
        down();
    else
      while (amt++)
        up();
    Cursor_msg();
  }   

  /*
    Process horizontal movement
  */
  amt    = (col + colrem) / 8;
  colrem = (col + colrem) % 8;
  if (amt)
  {
    if (amt > 0)
      while (amt--)
        right();
    else if (scr_col + amt < 1)
      beg_of_line();
    else
      while (amt++)
        left();
    Cursor_msg();
  }   

  button = MOUSE_GetButton();
  lb = (button & LEFT_BUTTON);
  mb = (button & MIDDLE_BUTTON);
  rb = (button & RIGHT_BUTTON);
  button = 0;         // default return value

  if (lb && !lastlb)  // if left button pressed
    button =  MOUSE_LEFT;
  if (rb && !lastrb)  // if right button pressed
    button =  MOUSE_RIGHT;
  if (mb && !lastmb)  // if middle button pressed
    button =  MOUSE_MIDDLE;

  lastlb = lb;
  lastmb = mb;
  lastrb = rb;
  return button;
}

//----------------
// end of mouapi.c
//----------------

