/********************************************************************/
/* BREAK.C - handles the settings of the CTRL-BREAK flag            */
/*    (these routines should be present in Lattice already)         */
/*                                                                  */
/* Copyright (C) 1986  Marc Adler    All Rights Reserved            */
/********************************************************************/

#ifdef DOS
#include <dos.h>
#endif

/* Getbrk - returns the current CTRL-BREAK setting */
pascal getbrk()
{
#ifdef DOS
  union REGS r;

  r.x.ax = 0x3300;
  intdos(&r, &r);
  return((int) r.h.dl);
#endif
}

/* Rstbrk - disable CTRL-BREAK */
pascal rstbrk()
{
#ifdef DOS
  union REGS r;

  r.x.ax = 0x3301;
  r.h.dl = 0;
  intdos(&r, &r);
#endif
}

/* Setbrk - enable CTRL-BREAK */
pascal setbrk()
{
#ifdef DOS
  union REGS r;
  
  r.x.ax = 0x3301;
  r.h.dl = 1;
  intdos(&r, &r);
#endif
}


#ifdef OS2

#define INCL_DOS
#define INCL_DOSSIGNALS
#include <os2.h>

PFNSIGHANDLER Old_CTRLC_Handler;
PFNSIGHANDLER Old_CTRLBREAK_Handler;
USHORT        Prev_CTRLC_Action;
USHORT        Prev_CTRLBREAK_Action;

int23ini()
{
  void pascal far OS2_MEinterrupt();
  char   is_OS2;

  DosGetMachineMode(&is_OS2);

  DosSetSigHandler(OS2_MEinterrupt, &Old_CTRLC_Handler,
                                    &Prev_CTRLC_Action,
                                    SIGA_ACCEPT, SIG_CTRLC);
  if (is_OS2)
    DosSetSigHandler(OS2_MEinterrupt, &Old_CTRLBREAK_Handler,
                                      &Prev_CTRLBREAK_Action,
                                      SIGA_ACCEPT, SIG_CTRLBREAK);
}

int23res()
{
  unsigned long foo;
  unsigned baz;

  DosSetSigHandler(Old_CTRLC_Handler, &foo,
                   &baz, Prev_CTRLC_Action, SIGA_IGNORE);
  DosSetSigHandler(Old_CTRLBREAK_Handler, &foo,
                   &baz, Prev_CTRLBREAK_Action, SIGA_ACKNOWLEDGE);
}


void pascal far OS2_MEinterrupt(sigarg, signum)
  unsigned sigarg, signum;
{
  PFNSIGHANDLER foo;
  unsigned baz;
  extern   pascal MEinterrupt();
  char     is_OS2;

  DosGetMachineMode(&is_OS2);

  DosSetSigHandler((PFNSIGHANDLER) 0L,  &foo,
                                        (unsigned far *) &baz,
                                        SIGA_ACKNOWLEDGE, signum);
  if (!is_OS2)
  {
    DosSetSigHandler(OS2_MEinterrupt, &foo, &baz, SIGA_ACCEPT, SIG_CTRLC);
    DosSetSigHandler(OS2_MEinterrupt, &foo, &baz, SIGA_ACCEPT, SIG_CTRLBREAK);
  }
  MEinterrupt(0);
}

#endif /* OS2 */

#ifdef UNIX
int
int23ini()
{
}

int
int23res()
{
}
#endif
