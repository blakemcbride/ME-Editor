/*******************************************************************/
/*  print.c - handles output to screen (and sometimes printer)     */
/*                                                                 */
/*  (C) Copyright 1986  Marc Adler     All Rights Reserved         */
/*******************************************************************/

#include <stdio.h>
#include <ctype.h>
#include <fcntl.h>
#ifdef UNIX
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#else
#include <sys\types.h>
#include <sys\stat.h>
#endif
#include "defs.h"

#if MSC || TC
#include <io.h>
#define O_RAW O_BINARY
#endif /*MSC*/

#define MARKER  0xB0    /* graphics block marker for the PC */

char ClrToEOL = NO;     /* set when showing a marked line */
extern char EntabLine;
extern char debug;

#ifdef UNIX
extern int StrdispLeft;
HANDLE WriteEndLine;    /* the last line to write, NULL for all of them */
WORD FileFlags;         /* the file_flags of the file about to be written */
#endif


/* print - print a line on screen or to a file */
pascal print(hLine, row, window)
#ifdef VM
  HANDLE hLine;
#else
  LINE   *hLine;
#endif /* VM */
  int    row;
  WINDOW *window;
{
  int wleft = window->left;
  int wright = window->right;
  MARK *m = &window->buffer->mark;
  int is_marked = (m->nummarks && m->startmark.mked_line == hLine);
  COLNUMBER marked_col = m->startmark.mked_col;
  char *ptext;
  LINE *p;

  MEM_DEREF_LINE(p, hLine);
  MEM_DEREF(ptext, p->text);

  ClrToEOL = YES;
#ifdef UNIX
  StrdispLeft = wleft;          /* for the tabs; it may not be the current one */
#endif

  if (IS_LINE_MARKED(p))
  {
    REV_VIDEO;
    strdisp(row, window->top_corner.col, window->bot_corner.col,
                 window->color,
                 (p->numchars && wleft <= linecol(hLine, p->numchars-1)) ?
                                      ptext+lineidx(hLine,wleft) : "");
    Rev_VIDEO_OFF;
  }
  else if (p->numchars && wleft <= linecol(hLine, p->numchars-1))
  {
    strdisp(row, window->top_corner.col, window->bot_corner.col,
                                window->color, ptext + lineidx(hLine,wleft));
prmark:
    if (is_marked && marked_col >= wleft && marked_col <= wright)
    {
      BYTE chMark = MARKER;
      int  col    = window->top_corner.col + (marked_col - wleft);
      strdisp(row, col, col, window->color, &chMark);
/*
      cursor_goto(row+1, marked_col);
      tty_outc(MARKER, window->color);
*/
    }
  }
  else  /* There is a line here, but it's scrolled off the window */
  {
    strdisp(row, window->top_corner.col, window->bot_corner.col,
																				 window->color, "");
    goto prmark;
  }

#ifdef UNIX
  StrdispLeft = 0;
#endif
  ClrToEOL = NO;
}


/* range_print - prints characters from column start to end.         */
/*       We have the option of printing a blank when we encounter a  */
/*       null character (useful when printing rectangular areas).    */
pascal range_print(line, row, startcol, end)
  HANDLE line;
  COLNUMBER startcol, end;
  int     row;
{
  extern char ClrToEOL;
  char   *str, buf[MAXCHARS + 256];
  LINE   *pLine;
  COLNUMBER col, idx;
  int    n = 0;

  if (!end)  end = 1;
  if (startcol < CurrWindow->left)     /* scrolled off to the left */
    startcol = CurrWindow->left;
  if (end > CurrWindow->right)
    end = CurrWindow->right;

  if (startcol > end)
    return;

  /* Get the text of these columns, with the tabs changed to blanks */
  MEM_DEREF_LINE(pLine, line);
  MEM_DEREF(str, pLine->text);
  for (col = startcol;  col <= end && n < sizeof(buf) - 1;  col++)
  {
    if ((idx = lineidx(line, col)) >= pLine->numchars)
      break;
    buf[n++] = (str[idx] == '\t') ? ' ' : str[idx];
  }
  buf[n] = '\0';

  ClrToEOL = YES;
  strdisp(row-1,
    CurrWindow->top_corner.col + (startcol-CurrWindow->left),
    CurrWindow->top_corner.col + (end-CurrWindow->left),
    CurrWindow->color, buf);
  ClrToEOL = NO;
}



/********************* routines to make backups of files *********************/

extern char MakeBAKfile;  /* boolean - YES if we want to create a backup */


/* make_backup - before we write out buffer, make copy of old file */
pascal make_backup(fname)
  char *fname;
{
#ifdef UNIX
  /* Copy the file, instead of renaming it, so that the new version keeps */
  /* the permissions, links and owner of the original.                    */
  char bakname[MAXCHARS + 8];

  if (MakeBAKfile && access(fname, F_OK) == 0)
  {
    strcpy(bakname, fname);
    strcat(bakname, ".bak");
    if (!copy_file(fname, bakname))
      err("Can't make a backup of the file");
  }
#else
  char bakname[MAXCHARS];

  if (MakeBAKfile)
  {
    /* Make the .BAK file name. */
    drop_extension(strcpy(bakname, fname));
    strcat(bakname, ".bak");

    /* Try to rename the current file to the .BAK file. If we don't succeed  */
    /* at first, it probably means that the .BAK file already exists. Delete */
    /* it an try the renaming procedure once more.                           */
    if (rename(fname, bakname) != 0)
    {
      unlink(bakname);
      rename(fname, bakname);
    }
  }
#endif
}

/* drop_extension - get rid of the 3-character extension of the file name */
pascal drop_extension(fname)
  char *fname;
{
  char *s;

#ifdef UNIX
  /* Leave alone the dots in directories and those which start a name */
  char *name = (s = strrchr(fname, '/')) ? s + 1 : fname;

  if (*name && (s = strrchr(name + 1, '.')) != NULL)
#else
  if ((s = strchr(fname, '.')) != NULL)     /* search for the '.' */
#endif
    *s = '\0';                              /* close off the root */
}

/****************************** FILE I/O ********************************/

pascal WriteFile()
{
  write_file(NO, firstline);
}

#ifdef UNIX
/* may_replace - asks before we write over the changes of another program */
static int may_replace(fname)
  char *fname;
{
  return Is_Interpreting || !disk_changed(CurrBuffer, fname) ||
         choice("Another program has changed the file - replace it? (y/n)");
}
#endif

/* write_file - write the text out to a file */
int pascal write_file(got_filename, wbuf)
  int    got_filename;   /* do we have the fd already? */
#ifdef VM
  HANDLE wbuf;
#else
  LINE *wbuf;
#endif
{
  char c, fname[MAXCHARS];
  int  fd, is_empty;
#ifdef UNIX
  int  fd_error;
  struct stat st;
#endif

#ifdef VM
  LINE *p;
  is_empty = (wbuf == firstline && firstline == lastline &&
              (MEM_DEREF_LINE(p, firstline)) && p->numchars == 0);
#else
  is_empty = (wbuf == firstline && firstline == lastline &&
              firstline->numchars == 0);
#endif /* VM */

  if (!got_filename)
  {
    char buf[MAXCHARS + 32];
    sprintf(buf, "file to write to : %s", currfile);
    strcpy(fname, currfile);
    if (!getarg(fname, buf, -MAXCHARS))
      return(NO);
#ifdef UNIX
    if (stat(fname, &st) == 0 && S_ISREG(st.st_mode))
    {
      /* Is it the whole text for its own file? */
      int own = (wbuf == firstline && WriteEndLine == (HANDLE) NULL &&
                 same_file(fname, currfile));

      if (!own && !Is_Interpreting &&
          !choice("That file exists - replace it? (y/n)"))
        goto a;
      if (own && !may_replace(fname))
        goto a;
      /* Saving twice must not replace the backup by a copy of the file */
      if (!own || CurrBuffer->buf_modified)
        make_backup(fname);
    }
#endif
  }
  else {
    /* If got_filename is TRUE, then this routine was called when the user  */
    /* hit <EXIT>. Prompt the user for his choices for saving the file.     */

    if (!CurrBuffer->buf_modified)    /* not modified? - don't ask user */
      return(YES);
    if (is_empty && access(currfile, F_OK) != 0)
      return(YES);                    /* a new file, but nothing is in it */

    if (CurrWindow && CurrWindow->buffer != CurrBuffer)
    {                                 /* it can't be seen, so name it */
      char buf[100];
      int  len = strlen(currfile);
      sprintf(buf, "%s was modified - save it? ( y(yes)/ n(no) )",
                   currfile + max(len - 40, 0));
      getarg(&c, buf, 1);
    }
    else
      getarg(&c, "File was modified - save it? ( y(yes)/ n(no) )", 1);
    if (tolower(c) == 'y') {
#ifdef UNIX
      if (!may_replace(currfile))
        goto a;
#endif
      make_backup(currfile);
      strcpy(fname, currfile);
    }
    else if (tolower(c) == 'n')
    {
      if (CurrBuffer->buf_modified && !choice("Are you sure? (y/n)"))  goto a;
      return(YES);
    }
    else {
a:    err("the write is aborted");
      return(NO);
    }
  }

  if ((fd = open(fname, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY
#if UNIX
                                                                , 0666)) < 0)
#elif  (DOS || OS2)
                                               ,S_IREAD | S_IWRITE)) < 0)
#else
                                               )) < 0)
#endif
  {
    err("Sorry - Can't write to that file");
    return(NO);
  }
  /* Don't put this err() message in file_write() cause we'll */
  /* have a stack overflow with the standard MSC stack size.  */
#ifdef UNIX
  /* A pick buffer or a part of a file ends in a complete line */
  FileFlags = CurrBuffer->file_flags;
  if (wbuf != firstline)
    FileFlags &= ~FILE_NO_FINAL_NL;
  if (FileFlags & FILE_EMPTY_LINE)
    is_empty = NO;              /* the line was there before */
  fd_error = (!is_empty && file_write(fd, wbuf) == ERR);
  if (close(fd) != 0 || fd_error)
  {
    err("Error writing file");
    return(NO);
  }

  /* All of the text is in its own file now, so there is nothing to save */
  if (wbuf == firstline && WriteEndLine == (HANDLE) NULL &&
      same_file(fname, currfile))
  {
    CurrBuffer->buf_modified = NO;
    note_disk(CurrBuffer, fname);
  }
#else
  if (!is_empty && file_write(fd, wbuf) == ERR)
    err("Error writing file");
  close(fd);
#endif
  return(YES);
}


#ifdef UNIX
/* put_block - writes out a block, however many calls it takes */
static int put_block(fd, buf, n)
  int  fd, n;
  char *buf;
{
  int  rc;

  while (n > 0)
  {
    if ((rc = write(fd, buf, n)) < 0 && errno == EINTR)
      continue;
    if (rc <= 0)
      return(ERR);
    buf += rc;
    n   -= rc;
  }
  return(YES);
}

/* file_write - writes the lines in the way which FileFlags asks for */
pascal file_write(outfd, line)
  int  outfd;
  HANDLE line;
{
  LINE *p;
  char *ptext, *buf;
  int  bufsize = 65536, buflen = 0, len, rc = YES;

  buf = emalloc(bufsize);
  for ( ;  line && rc == YES;  line = (line == WriteEndLine) ? 0 : p->next)
  {
    MEM_DEREF_LINE(p, line);
    MEM_DEREF(ptext, p->text);
    len = p->numchars;

    if (buflen + len + 3 > bufsize)
    {
      rc = put_block(outfd, buf, buflen);
      buflen = 0;
      if (len + 3 > bufsize)
      {
        free(buf);
        buf = emalloc(bufsize = len + 3);
      }
    }

    memcpy(buf + buflen, ptext, len);
    if (EntabLine && !memchr(ptext, '\0', len))
    {
      buf[buflen + len] = '\0';
      entab(buf + buflen);
      len = strlen(buf + buflen);
    }
    buflen += len;

    if (p->next || !(FileFlags & FILE_NO_FINAL_NL))
    {
      if (FileFlags & FILE_IS_CRLF)
        buf[buflen++] = '\r';
      buf[buflen++] = '\n';
    }
  }

  if (rc == YES)
    rc = put_block(outfd, buf, buflen);
  free(buf);
  return(rc);
}

#else /* not UNIX */

#define OUT_BUFSIZE     1024

pascal file_write(outfd, line)
  int  outfd;
#ifdef VM
  HANDLE line;
#else
  LINE *line;
#endif
{
  register LINE *p;
  register int buflen;
  register int len;
  char buf[OUT_BUFSIZE];
  char *bufptr;
  char *ptext;
  
  buflen = 0;

#ifdef VM
  for ( ;  line;  line = p->next)       /* go through all of the lines */
  {
    MEM_DEREF_LINE(p, line);
#else
  for (p = line;  p;  p = p->next)      /* go through all of the lines */
  {
#endif /* VM */
    MEM_DEREF(ptext, p->text);
    len = p->numchars;
    
    if (buflen + len + 2 > OUT_BUFSIZE)         /* "+ 2" for the "\r\n" */
    {
dumpit:
      if (write(outfd, buf, buflen) != buflen)
        return(ERR);
#ifdef VM
      if (line == NULL)  /* If we got here via the 'goto dumpit' statement */
#else
      if (p == NULL)     /* If we got here via the 'goto dumpit' statement */
#endif
        return(YES);     /*  then we dumped our last buffer, so no more!   */
      buflen = 0;
    }
    
    bufptr = buf + buflen;

    if (len)
    {
      movmem(ptext, bufptr, len);       /* move the chunk into the buffer  */
      if (EntabLine)                    /* Compress blanks to tabs         */
      {
        bufptr[len] = '\0';             /* we need a terminator for entab()*/
        entab(bufptr);
        len = strlen(bufptr);           /* recalc the length of the chunk  */
      }
    }

    movmem("\r\n", bufptr + len, 2);      /* add the newline & update the len*/
    buflen += len + 2;
  }
  
  /* We get here when we reached the last line. We jump back into the code  */
  /* which will dump whatever is left in the output buffer, then quits.     */
  goto dumpit;
}
#endif /* UNIX */
