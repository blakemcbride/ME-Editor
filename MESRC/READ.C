/****************************************************************/
/* READ.C - performs input operations from a file               */
/*                                                              */
/* (C) Copyright  1986  Marc Adler   All Rights reserved        */
/****************************************************************/

#include <stdio.h>
#include <fcntl.h>
#include <io.h>
#include "defs.h"

#ifdef OS2
#include <os2.h>                                      //DON
#include "backup.h"                                   //DON
#endif

#define READBUF_SIZE  2048
#define CTRL_Z        26


/* read_file - reads a file into memory before currentline */
pascal read_file()
{
  MY_FILE    *f;
  char       filename[MAXCHARS];
  HANDLE     prevline;
  LINE       *pCl;
  LINENUMBER savecln = currlinenum;

#ifdef OS2
  SyncAsynchWrt(CurrBuffer, HOLD);                   // DON PERRY
#endif

  MEM_DEREF_LINE(pCl, currentline);
  prevline = pCl->prev;

  if (!getarg(filename, "file to read : ", MAXCHARS))
    goto bye;

  if ((f = BufferOpenFile(filename)) == NULL)
  {
    err("Can't open the file to read");
bye:
    gen_int_return(NO);
#ifdef OS2
    SyncAsynchWrt(CurrBuffer, RELEASE);                   // DON
#endif
    return(NO);
  }

  if (prevline != NULL)              /* back up one for INSERTION */
    currentline = prevline;
  save_world(SAVE);                  /* get buffer vars into sync */
  read_text(f, CurrBuffer);          /* read file into the buffer */
  save_world(RESTORE);               /* put updated buf vars into globals */
  my_close(f);

  if (prevline == NULL)              /* inserted before 1st line  */
  {
    MEM_DEREF_LINE(pCl, firstline);
    set_new_cl(firstline, (LINENUMBER) 1, 1, NO);
  }
  else
  {
    LINE *pNextline;
    MEM_DEREF_LINE(pCl, prevline);
    MEM_DEREF_LINE(pNextline, pCl->next);
    set_new_cl(pCl->next, savecln, 1, NO);
  }

  DRAW_TO_EOW();

  CurrBuffer->buf_modified = YES;    /* we merged two files */
  gen_int_return(YES);
  return(YES);
}


pascal read_text(f, b)
  MY_FILE *f;    /* file information */
  BUFINFO *b;    /* buffer to use for the reading */
{
  char    buf[512];
  int     n, at_the_start;
  HANDLE  cl, old_firstline;
  LINE    *pcl;
  long    nFileLen, nBytesSoFar = 0L;
  int     nPercent = 0, nPrevPercent = 0;
  BOOLEAN bHasTabs;
#ifdef NOTDEF
  char    *readbuf, *malloc();
#endif

  extern char VMDebug;

  cl = b->currentline;
  if ((at_the_start = (b->firstline == NULL || cl == b->firstline)))
  {
    old_firstline = b->firstline;
    cl = NULL;   /* so inject works correctly at 1st line */
  }

  /* Try to increase performance by allocating a larger input buffer */
#ifdef NOTDEF
  readbuf = malloc(READBUF_SIZE);
  setvbuf(f, readbuf, _IOFBF, READBUF_SIZE);
#endif

  nFileLen = filelength(f->_file);

  while ((n = fgetline(f, buf, 512, &bHasTabs)) >= 0 && *buf != CTRL_Z)
  {
    register int space;

    /* Space allocation algorithm - allocate a minimum of 8 bytes. The */
    /* bytes allocated is the # of bytes rounded UP to the nearest     */
    /* multiple of 16. In the event of an exact allocation, add 16 more*/
    space = (n == 0) ? 8 : ((n >> 4) + 1) << 4;
    if (n == space)
      space += 16;     /* don't allocate the exact amount - leave headroom */

    /*
      Create a blank line and insert it into the linked list of lines
    */
    cl = inject(init_line(space), cl, b);
    MEM_DEREF_LINE(pcl, cl);

    if (at_the_start)     /* set the firstline */
    {
      pcl->next = old_firstline;

      if (old_firstline)
      {
        LINE *pold;
        MEM_DEREF_LINE(pold, old_firstline);
        pold->prev = cl;
        MEM_DEREF_LINE(pcl, cl);
      }

      at_the_start = NO;
    }

    /*
      Move the text into the line and set the number of chars in the line
    */
    if ((pcl->numchars = n))
    {
      char *text;
      memcpy(MEM_DEREF(text,pcl->text), buf, n);
      if (!ARE_HANDLES_ON_SAME_PAGE(cl, pcl->text))
        MEM_DEREF_LINE(pcl, cl);
    }

    /*
      Set the TABS flag if the line has any tabs
    */
    if (bHasTabs)
      SET_LINE_HAS_TABS(pcl);

    /*
      Give the user some visual feedback
    */
    if (ShowPrompts)
    {
      nBytesSoFar += (n + 2);   /* +2 for the \r\n combo */
      nPrevPercent = nPercent;
      nPercent = nBytesSoFar * 100 / nFileLen;

      if (nPercent != nPrevPercent && (nPercent % 5) == 0)
      {
        sprintf(buf, "Reading line %ld... %d%% done", b->lastlnum, nPercent);
        message(buf, NO);
      }
    }
  }
  
#ifdef NOTDEF
  free(readbuf);
#endif
}
