/***********************************************************************/
/* DOSTRAP.C - traps DOS output and echos it to a memory buffer.       */
/*    Used primarily for ME's <DOS CAPTURE> command.                   */
/*                                                                     */
/* Copyright (C) 1986   Marc Adler   All Rights Reserved               */
/***********************************************************************/

#include <stdio.h>
#include <fcntl.h>
#include <sys\types.h>
#include <sys\stat.h>

#include "defs.h"

#define MAXSIZE 0x7FFF

char *DosBuffer;
char *DosBufPtr;
char *DosEndBuf;
char *DosTmpFile = "MEDOSTMP.$$$";
int  *AuxStack;

/* dostrap - the editor's <DOS CAPTURE> command */
pascal dostrap()
{
  char *s;
  char cmd[80], *gets();
  int  alloc_amt = MAXSIZE;
  int  fd;
  int  status = YES;

#ifdef OS2
  ProcessCreate();
  return;
#endif


start:
  /* Allocate memory for the trap buffer (starting at 64K) */
  if ((DosBuffer = emalloc(alloc_amt)) == NULL)
  {
    if ((alloc_amt >>= 1) == 0)
    {
      err("Can't allocate memory for DOS buffer");
      return(0);
    }
    goto start;
  }
  /* Set up the head and tail pointers */
  DosBufPtr = DosBuffer;
  DosEndBuf = DosBuffer + alloc_amt;

  /* Allocate an auxillary stack to be used by the interrupt procedure */
  AuxStack  = (int *) emalloc(128 * sizeof(int));
  /* Intercept Int 29H, the raw console interrupt */
  int29in(AuxStack + 128);

  /* Invoke the DOS command */
  do_unix_cmd();

  /* restore the old Int 29H */
  int29re();

  if (DosBufPtr == DosBuffer)   /* never did the command */
    goto freeit;

  /* Dump the trap buffer to a temp file, then read it back in */
#if MSC || TC
  if ((fd=open(DosTmpFile,O_BINARY|O_CREAT|O_TRUNC|O_WRONLY,S_IREAD|S_IWRITE)) < 0)
#else
  if ((fd = open(DosTmpFile, O_RAW|O_CREAT|O_TRUNC|O_WRONLY, 0)) < 0)
#endif
  {
    err("Can't open DOS temp file");
    status = NO;
  }
  else
  {
    write(fd, DosBuffer, DosBufPtr - DosBuffer);
    close(fd);
  }

freeit:
  free(DosBuffer);
  free(AuxStack);
  
  if (status && DosBufPtr != DosBuffer)   /* never did the command */
  {
    show_buffer(create_buffer(DosTmpFile));
    unlink(DosTmpFile);
  }
  return(1);
}


/* trapbuf - copies the current contents of the mini-buffer (one line's */
/*       worth of DOS output) to the end of the trap buffer.            */
cdecl trapbuf(minibuf, len)
  unsigned char *minibuf;
  int  len;
{
  if (len && DosBufPtr + len < DosEndBuf)       /* it can fit */
  {
    memcpy(DosBufPtr, minibuf, len);            /* copy it and advance */
    DosBufPtr += len;                           /*  the tail pointer   */
  }
  *DosBufPtr++ = '\n';                          /* append a newline    */
  *DosBufPtr = '\0';
}
