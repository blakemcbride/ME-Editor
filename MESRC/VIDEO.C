/**************************************************************************/
/* VIDEO.C - video routines used by the ME editor                         */
/*                                                                        */
/* Note - these are the same functions found in SCR.ASM, but implemented  */
/*        in C for those queazy about using MASM.                         */
/*                                                                        */
/* (C) Copyright 1986  Marc Adler/Magma Systems   All Rights Reserved     */
/*  This source code is strictly for personal, non-commercial use only.   */
/**************************************************************************/

#include <stdio.h>
#include <dos.h>
#include "defs.h"

#define MAKE_HIGHLITE(i)        (((i) << 4) | ((i) >> 4))

extern char Color;
extern int  Highlite;
extern unsigned Scr_Base;
extern BOOLEAN OptSaveDOSScreen;
unsigned OrigScrBase;
char   VideoStartingMode;
BOOLEAN UseBIOS = NO;

/* Stuff for the saved DOS screen */
char far *pSavedScreen = NULL;
int  iSavedDOSrow, iSavedDOScol;


#pragma pack(1)

typedef struct video
{
  unsigned char crt_mode;
  int      crt_cols;
  int      crt_len;
  unsigned crt_start;
  int      cursor_pos[8];
  unsigned cursor_mode;
  char     active_page;
  unsigned addr_6845;
  unsigned char crt_mode_set;
  unsigned char crt_pallette;
} BIOSVIDEOINFO;


/* scrnclr()  - clears the screen */
scrnclr()
{
  union REGS r;
  
  r.x.ax = 0x0600;      /* scroll up, page 0  */
  r.h.bh = Color & 0x7F;
  r.x.cx = 0;           /* upper left = [0,0] */
  r.x.dx = (screen.length << 8) | (screen.width - 1);
  int86(0x10, &r, &r);
}


/* cursize() - change the size of the cursor */
pascal cursize()
{
  unsigned scan;

  if (insmode == YES)
    scan = (OrigScrBase == 0xB800) ? 0x0007 : 0x000D;    /* block cursor */
  else
    scan = (OrigScrBase == 0xB800) ? 0x0607 : 0x0C0D;    /* underline    */
  vidsetcursor((scan >> 8), scan & 0x00FF);
}

vidsetcursor(startscan, endscan)
{
  union REGS r;
  
  r.x.ax = 0x0100;
  r.h.ch = startscan;
  r.h.cl = endscan;
  int86(0x10, &r, &r);
}

/* getDisp() - sets the proper base into the video display */
pascal getDisp()
{
  union REGS r;
  BIOSVIDEOINFO far *v;
  extern char NoSnow;
  extern unsigned DesqviewGetVideoBuffer();
  extern VidRestoreDosScreen();

  /*
    Get a ptr into the BIOS video structure and determine the original mode
  */
  v = (struct video far *) 0x0000449;
  VideoStartingMode = v->crt_mode;

  /*
    Use the 'Get Equipment' BIOS call to see if we have a mono monitor.
    Add the offset into the currently active video page to determine the
    true starting segment of video RAM. (This was necessitated by the
    Turbo Debugger, as it sets the active video page to 2 when you invoke
    your editor).
  */
  r.h.ah = 0x0F;
  int86(0x10, &r, &r);
  OrigScrBase = Scr_Base = (r.h.al != 7) ? 0xB800 : 0xB000;
  Scr_Base += v->crt_start >> 4;

  if (IsEGA())
    NoSnow = YES;
  Scr_Base = DesqviewGetVideoBuffer(Scr_Base);
  VidSaveDosScreen();
  atexit(VidRestoreDosScreen);
}

VidSaveDosScreen()
{
  BIOSVIDEOINFO far *v;
  char far *pScreen;

  if (OptSaveDOSScreen && !pSavedScreen)
  {
#ifdef DOS
    /*
      Get a ptr into the BIOS video structure and determine the original mode
    */
    v = (struct video far *) 0x0000449;
    pSavedScreen = emalloc(v->crt_len);
#ifdef MSC
    FP_SEG(pScreen) = Scr_Base;
    FP_OFF(pScreen) = 0x0000;
#endif
#ifdef TC
    pScreen = MK_FP(Scr_Base, 0);
#endif
    memcpy(pSavedScreen, pScreen, v->crt_len);
    scrnwhr(&iSavedDOSrow, &iSavedDOScol);
#endif /* DOS */
  }
}

VidRestoreDosScreen()
{
  BIOSVIDEOINFO far *v;
  char far *pScreen;

  if (OptSaveDOSScreen && pSavedScreen)
  {
#ifdef DOS
    v = (struct video far *) 0x0000449;
#ifdef MSC
    FP_SEG(pScreen) = Scr_Base;
    FP_OFF(pScreen) = 0x0000;
#endif
#ifdef TC
    pScreen = MK_FP(Scr_Base, 0);
#endif
    memcpy(pScreen, pSavedScreen, v->crt_len);
    scrnpos(iSavedDOSrow, iSavedDOScol);
#endif /* DOS */
  }
}

/*
  ShowDOSScreen() - shows the original DOS screen to the user
*/
pascal ShowDOSScreen()
{
  if (screen.length <= 25)  /* make sure we restore the correct mode */
  {
    VidRestoreDosScreen();
    while (!kb()) ;
    DrawAllWindows();
  }
  else
  {
    err("You must be in 25 X 80 mode to view the DOS screen");
  }
}



/* scrnpos(row, col)   - positions the cursor at row,col */
scrnpos(row, col)
  int row, col;
{
  union REGS r;
  extern unsigned MouseHandle;
  
  r.h.ah = 2;
  r.h.bh = 0;
  r.x.dx = (row << 8) | col;
  int86(0x10, &r, &r);

/*
  if (MouseHandle)
    MOUSE_SetPos(col*8, row*8); 
*/
}


/* scrnwhr - returns the cursor coordinates */
pascal scrnwhr(row, col)
  int *row, *col;
{
  union REGS r;
  
  r.h.ah = 3;
  r.h.bh = 0;
  int86(0x10, &r, &r);
  
  *row = r.h.dh;
  *col = r.h.dl;
}


/* clrline()    - erase starting from cursor to end of the line */
pascal clrline(attr, maxcol)
  int   attr;
{
  int   row, col;
  union REGS r;
  extern char ClrToEOL;

  scrnwhr(&row, &col);
  ClrToEOL++;
  strdisp(row, col, maxcol, attr, "");
  ClrToEOL--;

/*
  r.x.ax = 0x0920;
  r.h.bh = 0;
  r.h.bl = ((Highlite) ? MAKE_HIGHLITE(attr) : attr) & 0x7F;
  r.x.cx = screen.width - col;
  int86(0x10, &r, &r);
*/
}

/* tty_outc - write character c and advance the cursor to the right */
pascal tty_outc(c, attr)
  int   c;
  int   attr;
{
  int   row, col;
  union REGS r;

  r.x.ax = 0x0900 | c;
  r.h.bh = 0;
  r.h.bl = ((Highlite) ? MAKE_HIGHLITE(attr) : attr) & 0x7F;
  r.x.cx = 1;
  int86(0x10, &r, &r);

  scrnwhr(&row, &col);
  scrnpos(row, col + 1);
}

/*
Screen scrolling for the IBM PC.

SYNOPSIS
  vscroll(x1, y1, x2, y2, n)
    int x1, y1, x2, y2, n;

  n > 0    roll screen up
  n < 0    roll screen down

*/

vscroll(x1, y1, x2, y2, n)
{
  union REGS r;

  if (n < 0)
  {
    r.h.ah = 0x07;
    r.h.al = -n;       /* number of lines */
  }
  else
  {
    r.h.ah = 0x06;
    r.h.al = n;        /* number of lines */
  }

  /* tell BIOS to scroll */
  r.h.bh = CurrWindow->color & 0x7F;
  r.h.ch = y1;
  r.h.cl = x1;
  r.h.dh = y2;
  r.h.dl = x2;
  int86(0x10, &r, &r);
}

IsEGA()
{
  union REGS r;
  int   mode,
        memsize;
  
  r.h.ah = 0x12;
  r.h.bl = 0x10;
  int86(0x10, &r, &r);
  memsize = r.h.bl;
  mode = r.h.bh;
  
  return (memsize >= 0 && memsize < 4 &&
          mode >= 0 && mode < 2);
}

/* IsVGA()
 * 
 * Calls INT 10H Function 1AH (AL=0) - Return Video Display Combination
 *
 * Register AL will equal 1AH, if VGA BIOS is present.  Registers BH and BL
 * will contain values specifying the active and inactive displays.
 *
 * Thanks to Peter Cascio of Tillinghast for this one...
*/
IsVGA()
{
  union REGS r;

  r.x.ax = 0x1A00;
  int86(0x10, &r, &r);
  return (r.h.al == 0x1A);
}


Toggle43LineMode(lines)
  int  lines;
{
  union REGS r;

  if (lines > 25)
  {
    /* We want to go into 43-line mode (small 8X8 font) */
    r.x.ax = 0x0003;
    int86(0x10, &r, &r);          /* put into mode 3  */
    r.x.ax = 0x1112;
    r.h.bl = 0x00;
    int86(0x10, &r, &r);

    *(char *) 0x0000487 |= 1;
    r.h.ah = 1;
    r.h.bh = 0;
    r.x.cx = 0x0600;
    int86(0x10, &r, &r);
  }
  else
  {
    /* We want to return to 25-line mode */
    r.x.ax = VideoStartingMode;
    int86(0x10, &r, &r);          /* put into mode 2 or 3  */
    *(char *) 0x0000487 &= ~1;		/* cursor emulation */
  }
}


pascal BIOS_strdisp(row, col, maxcol, attr, string)
  int  row, col, maxcol;
  unsigned attr;
  char *string;
{
  register char *s;
  register int  c, i;
  int      oldrow, oldcol;
  int      orig_col = col;
  int      len, slen, chars_left;
  char     virtual_line[133];
  extern char ClrToEOL;
  
  if (!string)
    return;

  scrnwhr(&oldrow, &oldcol);
  vidcursoroff();
  
  if (Highlite)
    attr = (attr << 4) | (attr >> 4);
  attr &= 0x7F;
  
  if (!(s = string))
    goto clreol;
    
  for (i = 1;  i <= maxcol+1 && (c = *s++);  i++)
    if ((virtual_line[i-1] = c) == '\t')
    {
      int nextcol = find_next_stop(i+1);
      if (!nextcol)  nextcol = i + 1;
      memset(virtual_line + i - 1, ' ', nextcol - i);
      i = nextcol - 1;
    }
  virtual_line[slen = i-1] = '\0';

  /*
    Calculate the number of characters to output
  */
  if ((len = (col+slen > maxcol) ? (maxcol-col+1) : slen) <= 0)
    goto clreol;

  for (s = virtual_line;  col <= maxcol && (c = *s++);  )
  {
    int n = 1;
    int c2 = c;
    
    /* If we have more than 1 of the same char in a row, call vidputcn */
    while (col <= maxcol && (c2 = *s++) && c2 == c)
      n++;
    vidputcn(row, col, c, attr, n);
    col += n;
    s--;
  }

clreol:
  /* col + len is where the next char will be printed */
  chars_left = (maxcol+1) - (orig_col + len);
  if (ClrToEOL && chars_left > 0)
    vidputcn(row, col, ' ', attr, chars_left);

  scrnpos(oldrow, oldcol);
  cursize();
}


vidputcn(row, col, c, attr, n)
{
  union REGS r;

  scrnpos(row, col);

  r.h.ah = 0x09;
  r.h.al = c;           /* char to write */
  r.x.bx = attr;        /* page 0, attribute */
  r.x.cx = n;           /* char count */
  int86(0x10, &r, &r);
}

vidcursoroff()
{
  vidsetcursor(32, 0);
}

