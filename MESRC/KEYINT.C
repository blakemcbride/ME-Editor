/**************************************************************************/
/* KEYINT.C - low-level kybd routines used by the ME editor               */
/*                                                                        */
/* (C) Copyright 1986  Marc Adler/Magma Systems   All Rights Reserved     */
/*  This source code is strictly for personal, non-commercial use only.   */
/**************************************************************************/

#include <stdio.h>

#ifdef DOS
#include <dos.h>
#endif

#ifdef OS2
#define INCL_SUB
#include <os2.h>

#define COOKED 0x04
#define RAW    0x08
#endif

#include "defs.h"

#define NO      0
#define YES     1


#define ZERO_BIT        0x0040

char KbdRate  = 12,
     KbdDelay = 1,
     IsEnhancedKybd = 0;

extern char *getbuf;    /* for putting back chars on the input stack */
extern int  bp;         /* current position in getbuf     */


InitKeyboard()
{
#ifdef OS2
  KBDINFO status;
  status.cb = sizeof(status);
  KbdGetStatus(&status, 0);
  status.fsMask &= ~COOKED;
  status.fsMask |= RAW;
  KbdSetStatus(&status, 0);
#endif /* OS2 */

#ifdef DOS
  extern void FastKeyTerminate();
  extern int  ResetKbdSpeed();

#ifdef NOTDEF
  FastKeyInit();
  atexit(FastKeyTerminate);
#else
  SetKbdSpeed();
  atexit(ResetKbdSpeed);   /* Reset kbd rate on the way out */
#endif
  CheckEnhancedKybd();
#endif
}


/* kb - main routine to fetch a character from the keyboard */
pascal 
kb()   /* poll kb without wait. returns 0 if no key pressed */
{      /* ascii val of key as int if key pressed            */
       /* hi bit is set if key is extended char             */
  register int c, scan_code;
  extern char IsEnhancedKybd;
  extern unsigned MouseHandle;

#ifdef UNIX
    return (getch());		/* Curses function */
#endif

#ifdef OS2
  KBDKEYINFO keydata;
  KbdCharIn(&keydata, 0, 0);                /* Wait for a keystroke    */
  scan_code = keydata.chScan;
  if ((c = keydata.chChar) == 0 || c == 224) /* It's a special key, so  */
    c = scan_code | 0x80;                   /*  turn on the high bit.  */
#endif /* OS2 */

#ifdef DOS
  union REGS r;
  extern char BrkFound;
  extern char IdleKbdLoop;

  /*
    Note - we can't use the MSC library function kbhit() here because
    kbhit() uses DOS to read a key instead of BIOS's INT 16H. Therefore,
    kbhit() won't return a CTRL-C.
  */
  c = keyready();                /* Check for a keypress    */

  if (BrkFound)
  {
    BrkFound = NO;
    HookRun(EVENT_CTRL_BREAK);
    MEinterrupt(YES);
  }

  if (MouseHandle && c == 0)
  {
    if ((c = MouseGetc()) != 0)
      return c;
    /* See if MouseGetc() did a nungetc() */
    if (bp >= 0)
      return getbuf[bp--];
  }

  if (IdleKbdLoop && c == 0)
  {
    HookRun(EVENT_IDLE);
    return 0;
  }

  r.h.ah = (IsEnhancedKybd) ? 0x10 : 0x00; /* Int 16H serv 0*/
  int86(0x16, &r, &r);           /*  fetches the keystroke. */

  scan_code = r.h.ah;

  if ((c = r.h.al) == 0 || c==224) /* It's a special key, so*/
    c = r.h.ah | 0x80;           /*  turn on the high bit.  */
#endif /* DOS */

#ifdef UNIX
  if (0)	/* this is a dummy in order to remove the dangling else */
    ;
#endif

  /* This section tests if we pressed a <SHIFT> keypad key. */
  /* Among the codes not used (see keys.h) are 133-142 and  */
  /* 154-157. We map scan codes 71-83 into these keystrokes.*/
  else if (scan_code >= 71 && scan_code <= 83)
    c = scan_code + ((scan_code <= 80) ? 62 : 73);
  else if (scan_code == 55)          /* hit the <PrtSc> key */
    c = 157;
  return(c);         /* returns int c (ascii value of key)  */
}


KbdFlush()
{
#ifdef OS2
  KbdFlushBuffer(0);
#endif /* OS2 */

#ifdef DOS
  bdos(0x0C, 00, 00);   /* Flush keystrokes */
#endif

#ifdef UNIX
  flushinp();	/* Curses function */
#endif
}


#define ACK_DELAY  (80000L)

pascal SetKbdSpeed()
{
#ifdef DOS
  /* Set the new typematic rate only if the requested */
  /* params are different than the normal AT defaults */
  if (IsPCAT() && (KbdRate != 12 || KbdDelay != 1 || IS_STATE(EXITING)))
  {
#ifdef NOTDEF
#pragma loop_opt(off)
    long i;
    outp(0x60, 0xF3);
    for (i = 0;  i <= ACK_DELAY;  i++) ;	/* delay while keyboard responds */
    outp(0x60, ((KbdDelay & 3) << 5) | (KbdRate & 0x1F));
#else
#endif
    sendport(0xF3);
    sendport(((KbdDelay & 3) << 5) | (KbdRate & 0x1F));
  }
#endif /* DOS */
}

/*
  ResetKbdSpeed() - this is registered with atexit() so that we reset the
  keyboard on the way out.
*/
ResetKbdSpeed()
{
  if (KbdRate != 12 || KbdDelay != 1)
  {
    KbdRate  = 12;
    KbdDelay = 1;
    SetKbdSpeed();
  }
}


int cdecl p_getshift()
{
  return getshift();
}

/* getshift - returns the shift status */
pascal getshift()
{
#ifdef OS2
  KBDINFO kbdstatus;
  kbdstatus.cb = sizeof(kbdstatus);
  KbdGetStatus(&kbdstatus, 0);
  return kbdstatus.fsState;
#endif /* OS2 */

#ifdef DOS
  union REGS r;

  r.x.ax = 0x0200;
  int86(0x16, &r, &r);
  return r.x.ax;
#endif

#ifdef UNIX
  return 0;
#endif
}

/* CheckEnhancedKybd() - sets IsEnhancedKeybd TRUE if enhanced kybd present */
pascal CheckEnhancedKybd()
{
#if OS2 || UNIX
  return IsEnhancedKybd = NO;
#endif

#ifdef DOS
  union REGS r;
  unsigned shift;
  
  IsEnhancedKybd = NO;

  /* If we do not have a PC/AT, then no extended keyboard is present */
  if ( (* (unsigned char far *) 0xF000FFFE) != 0xFC)
    return NO;

  /* Get the shift status and save it */
  r.h.ah = 2;
  int86(0x16, &r, &r);
  shift = r.h.al;

  /* Put a bogus value into al and try the extended bios call to get */
  /* the shift status. If the value of al hasn't changed, then the   */
  /* enhanced bios is not present.                                   */
  r.h.al = ~r.h.al;
  r.h.ah = 0x12;
  int86(0x16, &r, &r);
  if (r.h.al != shift)
    return NO;
    
  /* Now we know that the enhanced bios is present.     */
  /* We now check if the enhanced keyboard is attached. */
  if (( (* (unsigned char far *) 0x00400096) & 0x10 ) == 0)
    return NO;

  /* Success!!! It's here! */
  return IsEnhancedKybd = YES;
#endif
}


IsPCAT()
{
#ifdef OS2
  return YES;
#endif
#ifdef DOS
  return (* (char far *) 0xF000FFFE) == 0xFC;
#endif
#ifdef UNIX
  return NO;
#endif
}
