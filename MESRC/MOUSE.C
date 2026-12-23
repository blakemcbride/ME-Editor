#include <dos.h>
#include "mouse.h"

void 
MOUSECALL(p)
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
int 
MOUSE_Init()         /* Function returns 0 if mouse software not installed */
{
  union  REGS  r;
  struct SREGS segs;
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

  if (ver < 2)
    return (0);                 /* need Dos 2.0 or higher to use these mouse
                                 * routines */
  memset((char *) &p, 0, sizeof(p));

  if (ver >= 3)
    MOUSECALL(&p);              /* status returned in tail->m1, if 0 then not
                                 * installed */
  else
  {                             /* its version 2 */
    r.h.ah = 0x35;              /* Function to get interrupt vector */
    r.h.al = 0x33;              /* mouse interrupt number */
    intdosx(&r, &r, &segs);
    if (segs.es == 0 && r.x.bx == 0)
      p.m1 = 0;                 /* if vector points to 0000:0000, mouse not in */
    else
      MOUSECALL(&p);                /* initialize mouse */
  }

  return (p.m1);
}


void 
MOUSE_ShowCursor()             /* Msoft mouse function 1 */
{
  MOUSEPARAMS p;
  p.m1 = 1;
  MOUSECALL(&p);
}

void 
MOUSE_HideCursor()             /* Msoft mouse function 2 */
{
  MOUSEPARAMS p;
  p.m1 = 2;
  MOUSECALL(&p);
}

/* Function returns the status and postion of the mouse */
void 
MOUSE_GetStatus(button, curx, cury)   /* mouse function 3 */
  int  *button;
  int  *curx, *cury;
{
  MOUSEPARAMS p;

  p.m1    = 3;
  MOUSECALL(&p);
  *button = p.m2;
  *curx   = p.m3;
  *cury   = p.m4;
}

/* Function to place the mouse at x,y */
void 
MOUSE_SetPos(x, y)         /* mouse function 4 */
  int  x, y;
{
  MOUSEPARAMS p;

  p.m1 = 4;
  p.m3 = x;
  p.m4 = y;
  MOUSECALL(&p);
}

/* function to set the mickey to pixel ratio */
void 
MOUSE_SetSpeed(x, y)          /* function 15 */
  int  x, y;
{
  MOUSEPARAMS p;

  p.m1 = 15;                /* function # */
  p.m3 = x;                 /* horizontal mickey/pixel ratio */
  p.m4 = y;                 /* vertical mickey/pixel ratio   */
  MOUSECALL(&p);
}

/* mouse function 10, set cursor mode.  Sets cursor to text or software
   mode, and type of cursor                                              */
void 
MOUSE_SetCursorMode(cursor, scrnmask, cursmask)
  int  cursor,
       scrnmask,
       cursmask;
{
  MOUSEPARAMS p;

  p.m1 = 10;                /* mouse call #10 */
  p.m2 = cursor;            /* if 0, use software cursor; 1, use hardware
                                 * cursor */
  p.m3 = scrnmask;          /* if software cursor, defines screen mask           */
  /* if hardware cursor, defines scan line start       */
  p.m4 = cursmask;          /* if software cursor, defines cursor mask,          */
  /* if hardware cursor, defines scan line stop.       */
  MOUSECALL(&p);
}

