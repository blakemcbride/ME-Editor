/****************************************************************/
/* READ.C - performs input operations from a file               */
/*                                                              */
/* (C) Copyright  1986  Marc Adler   All Rights reserved        */
/****************************************************************/

#include <stdio.h>
#include <fcntl.h>
#ifndef UNIX
#include <io.h>
#endif
#include "defs.h"

#ifdef OS2
#include <os2.h>                                      //DON
#include "backup.h"                                   //DON
#endif

#define READBUF_SIZE  2048
#define CTRL_Z        26


static HANDLE ReadAfter;     /* read_text() puts the text after this line */

/* read_file - reads a file into memory before currentline */
pascal read_file()
{
  MY_FILE    *f;
  char       filename[MAXCHARS];
  HANDLE     prevline;
  LINE       *pCl;
  LINENUMBER savecln = currlinenum, oldlast = lastlnum;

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
  ReadAfter = prevline;              /* even if this is the first line */
  read_text(f, CurrBuffer);          /* read file into the buffer */
  ReadAfter = (HANDLE) NULL;
  save_world(RESTORE);               /* put updated buf vars into globals */
  my_close(f);
  UndoInsLines(CurrBuffer, savecln, (int) (lastlnum - oldlast));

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


#ifdef UNIX
/* read_text - reads the rest of file f into buffer b before the current line */
/*   Lines can be of any length. They end in LF or in CR LF. If all of them   */
/*   end in CR LF then these CRs are not part of the text, and we remember    */
/*   that so file_write() can put them back.                                  */
pascal read_text(f, b)
  MY_FILE *f;
  BUFINFO *b;
{
  HANDLE  cl, old_firstline;
  LINE    *pcl, *pold;
  char    *data, *s, *e, *end, *text, *src, msg[80];
  long    size = 0, limit, i;
  int     n, len, col, at_the_start, nPercent, nPrevPercent = 0;
  int     is_crlf, was_empty = (b->firstline == NULL);
  extern  char HighBitsOff;

  /* Get the whole file into memory */
  limit = filelength(f->_file) + 4096;
  data  = MemBig(limit + 1);
  while ((n = read(f->_file, data + size, limit - size)) > 0)
    if ((size += n) == limit)
    {
      s = MemBig(limit * 2 + 1);
      memcpy(s, data, size);
      free(data);
      data = s;
      limit *= 2;
    }
  if (n < 0)
    err("Error reading the file");
  end = data + size;

  if (memchr(data, '\0', size))
    err("File has null characters: changing a line cuts it off at the first");

  /* Does every line of the file end in CR LF? */
  is_crlf = NO;
  for (s = data;  s < end && (e = memchr(s, '\n', end - s)) != NULL;  s = e + 1)
    if (!(is_crlf = (e > s && e[-1] == '\r')))
      break;

  if (was_empty)
  {
    b->file_flags = (is_crlf) ? FILE_IS_CRLF : 0;
    if (size > 0 && end[-1] != '\n')
      b->file_flags |= FILE_NO_FINAL_NL;
    if (size == 1 && data[0] == '\n' || size == 2 && is_crlf)
      b->file_flags |= FILE_EMPTY_LINE;
  }

  cl = b->currentline;
  old_firstline = b->firstline;
  if ((at_the_start = (old_firstline == (HANDLE) 0 ||
                       (cl == old_firstline && cl != ReadAfter))))
    cl = (HANDLE) 0;            /* so inject works correctly at 1st line */

  for (s = data;  s < end;  s = e + 1)
  {
    if ((e = memchr(s, '\n', end - s)) == NULL)
      e = end;
    n = e - s;
    if (is_crlf && e < end)
      n--;

    if (HighBitsOff)
      for (i = 0;  i < n;  i++)
        s[i] &= 0x7F;

    /* See how long the line gets if we have to expand the tabs */
    len = n;
    if (!UseRealTabs && memchr(s, '\t', n))
      for (len = 0, i = 0;  i < n;  i++)
        if (s[i] == '\t' && (col = find_next_stop(len + 2)) > len + 1)
          len = col - 1;
        else
          len++;

    cl = inject(init_line(len + 16), cl, b);
    MEM_DEREF_LINE(pcl, cl);
    if (at_the_start)           /* set the firstline */
    {
      pcl->next = old_firstline;
      if (old_firstline)
      {
        MEM_DEREF_LINE(pold, old_firstline);
        pold->prev = cl;
      }
      at_the_start = NO;
    }

    pcl->numchars = len;
    MEM_DEREF(text, pcl->text);
    if (UseRealTabs || !memchr(s, '\t', n))
    {
      memcpy(text, s, n);
      if (memchr(s, '\t', n))
        SET_LINE_HAS_TABS(pcl);
    }
    else
      for (len = 0, src = s;  src < s + n;  src++)
        if (*src == '\t')
        {
          col = max(find_next_stop(len + 2) - 1, len + 1);
          while (len < col)
            text[len++] = ' ';
        }
        else
          text[len++] = *src;

    /* Give the user some visual feedback */
    if (ShowPrompts && size > 1000000L)
    {
      nPercent = (e - data) * 100 / size;
      if (nPercent >= nPrevPercent + 5)
      {
        nPrevPercent = nPercent;
        sprintf(msg, "Reading line %ld... %d%% done", b->lastlnum, nPercent);
        message(msg, NO);
        ScreenFlush();
      }
    }
  }

  free(data);
}

#else /* not UNIX */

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
  if ((at_the_start = (b->firstline == NULL ||
                       (cl == b->firstline && cl != ReadAfter))))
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
#endif /* UNIX */
