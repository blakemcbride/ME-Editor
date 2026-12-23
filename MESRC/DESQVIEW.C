#include <dos.h>

char InDesqview = 0;

DesqviewPresent()
{
#ifdef DOS
  union REGS r;
  extern char IdleKbdLoop;
  
  r.h.ch = 'D';
  r.h.cl = 'E';
  r.h.dh = 'S';
  r.h.dl = 'Q';
  r.x.ax = 0x2B01;
  intdos(&r, &r);
  InDesqview = (r.h.al != 0xFF);
  if (InDesqview)
    IdleKbdLoop = 0;
  return InDesqview;
#endif

#ifdef OS2
  return 0;
#endif
}

unsigned
DesqviewGetVideoBuffer(videoseg)
  unsigned videoseg;
{
  union REGS r;
  struct SREGS seg;

  if (!DesqviewPresent())
    return videoseg;
    
#ifdef DOS
  seg.es = videoseg;
  r.h.ah = 0xFE;
  int86x(0x10, &r, &r, &seg);
  return (seg.es);
#endif
}

