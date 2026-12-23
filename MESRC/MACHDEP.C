/***************************************************************************/
/*                                                                         */
/*  MACHDEP.C - machine/operating system stuff are isolated here.          */
/*    Other dependent stuff is in the following files :                    */
/*        BREAK.C, CFUNCALL.C, INTFUNC.C, KEYINT.C, OS2VIDEO/VIDEO.C       */
/*        FDGETS.C, MOUSE/MOUAPI.C                                         */
/*                                                                         */
/* (C) Copyright 1988  Marc Adler/Magma Systems    All Rights Reserved     */
/***************************************************************************/

#include <stdio.h>

#ifdef DOS
#include <dos.h>
#endif

#ifdef OS2
#define INCL_DOS
#define INCL_DOSMISC
#include <os2.h>
#endif

#include "defs.h"


unsigned long pascal how_much_mem()
{
  
#ifdef OS2

  unsigned long memory;
/*
  DosMemAvail((unsigned long far *) &memory);
*/
  memory = 0L;
  return memory;

#endif

#ifdef DOS
  union  REGS  r;
  struct SREGS s;

  r.h.ah = 0x48;        /* alloc mem service */
  r.x.bx = 0xFFFF;      /* max amount to alloc */
  if (intdosx(&r, &r, &s))
    /* carry flag set - return max memory avail */
    return((long) r.x.bx * 16L);
  else
  {
    r.h.ah = 0x49;      /* the call succeeded, so free the memory */
    s.es = r.x.ax;
    intdosx(&r, &r, &s);
    return((long) 0xFFFFFFFF);
  }
#endif

#ifdef UNIX
  return 0L;
#endif
}


GetShellCmd(cmd)
  char *cmd;
{
  /* default is to invoke another shell */

#ifdef OS2
  char is_OS2;
  DosGetMachineMode(&is_OS2);
  strcpy(cmd, is_OS2 ? "CMD" : "COMMAND");
#endif
#ifdef DOS
  strcpy(cmd, "COMMAND");
#endif
#ifdef UNIX
  strcpy(cmd, "sh");
#endif

  if (!getarg(cmd,
#ifdef OS2
              is_OS2 ? "OS/2 command : CMD" : "DOS command : COMMAND",
#endif
#ifdef DOS
              "DOS command : COMMAND",
#endif
#ifdef UNIX
              "UNIX command : SH",
#endif
               -(MAXCHARS)))
    return 0;

  return YES; 
}

SoundBeep()
{
#ifdef OS2
  DosBeep(440, 250);
#endif
#if DOS
  putchar(7);
#endif
#if UNIX
  beep();	/* Curses function */
#endif
}

#ifndef DOS
int29in()
{
}

int29re()
{
}
#endif


#if OS2 || UNIX
unsigned MouseHandle = 0;
InitMouse() {}
MouseTerminate() {}
#endif /* OS2 || UNIX */

#ifdef OS2
_dos_allocmem(paras, seg)
  unsigned paras;
  unsigned far *seg;
{
  return DosAllocSeg((USHORT) paras * 16, (PSEL) seg, (USHORT) 0);
}
#endif

#ifdef OS2
_dos_freemem(seg)
  unsigned seg;
{
  return DosFreeSeg(seg);
}
#endif
