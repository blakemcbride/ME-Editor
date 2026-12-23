/*******************************************************************/
/*  print.c - handles output to screen (and sometimes printer)     */
/*                                                                 */
/*  (C) Copyright 1986  Marc Adler     All Rights Reserved         */
/*******************************************************************/

#include <stdio.h>
#include <ctype.h>
#include <fcntl.h>
#include <sys\types.h>
#include <sys\stat.h>
#include "defs.h"

#if MSC || TC
#include <io.h>
#define O_RAW O_BINARY
#endif /*MSC*/

#define MARKER  0xB0    /* graphics block marker for the PC */

char ClrToEOL = NO;     /* set when showing a marked line */
extern char EntabLine;
extern char debug;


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

  if (IS_LINE_MARKED(p))
  {
    REV_VIDEO;
    strdisp(row, window->top_corner.col, window->bot_corner.col,
                                 window->color, ptext+lineidx(hLine,wleft));
    Rev_VIDEO_OFF;
  }
  else if (wleft <= linecol(hLine, p->numchars-1))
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

  ClrToEOL = NO;
}


/* range_print - prints characters from column start to end.         */
/*       We have the option of printing a blank when we encounter a  */
/*       null character (useful when printing rectangular areas).    */
pascal range_print(line, row, startcol, end)
  LINE   *line;
  COLNUMBER startcol, end;
  int     row;
{
  extern char ClrToEOL;
  char   *str;

  if (!end)  end = 1;

  if (startcol > end)
    return;

  /* Display either all blanks or the line starting at 'startcol' */
  MEM_DEREF(str, line->text);
  str = (startcol > line->numchars) ? "" : str + startcol - 1;

  ClrToEOL = YES;
  strdisp(row-1,
    CurrWindow->top_corner.col + (startcol-CurrWindow->left),
    CurrWindow->top_corner.col + min(end-CurrWindow->left,CurrWindow->right-1),
    CurrWindow->color, str);
  ClrToEOL = NO;
}



/********************* routines to make backups of files *********************/

extern char MakeBAKfile;  /* boolean - YES if we want to create a backup */


/* make_backup - before we write out buffer, make copy of old file */
pascal make_backup()
{
  char bakname[MAXCHARS];

  if (MakeBAKfile)
  {
    /* Make the .BAK file name. */
    drop_extension(strcpy(bakname, currfile));
    strcat(bakname, ".bak");

    /* Try to rename the current file to the .BAK file. If we don't succeed  */
    /* at first, it probably means that the .BAK file already exists. Delete */
    /* it an try the renaming procedure once more.                           */
    if (rename(currfile, bakname) != 0)
    {
      unlink(bakname);
      rename(currfile, bakname);
    }
  }
}

/* drop_extension - get rid of the 3-character extension of the file name */
pascal drop_extension(fname)
  char *fname;
{
  char *s;

  if ((s = strchr(fname, '.')) != NULL)     /* search for the '.' */
    *s = '\0';                              /* close off the root */
}

/****************************** FILE I/O ********************************/

pascal WriteFile()
{
  write_file(NO, firstline);
}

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
  int  fd;

#ifdef VM
  LINE *p;
  if (firstline == lastline && (MEM_DEREF_LINE(p, firstline)) && p->numchars == 0)
#else
  if (firstline == lastline && firstline->numchars == 0)
#endif /* VM */
    return(YES);    /* NULL file - don't save anything */

  if (!got_filename)
  {
    char buf[80];
    sprintf(buf, "file to write to : %s", currfile);
    strcpy(fname, currfile);
    if (!getarg(fname, buf, -MAXCHARS))
      return(NO);
  }
  else {
    /* If got_filename is TRUE, then this routine was called when the user  */
    /* hit <EXIT>. Prompt the user for his choices for saving the file.     */

    if (!CurrBuffer->buf_modified)    /* not modified? - don't ask user */
      return(YES);

    getarg(&c, "File was modified - save it? ( y(yes)/ n(no) )", 1);
    if (tolower(c) == 'y') {
      make_backup();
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
#if  (DOS || OS2)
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
  if (file_write(fd, wbuf) == ERR)
    err("Error writing file");
  close(fd);
  return(YES);
}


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
