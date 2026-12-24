/***************************************************************************/
/* BUFFER.C - handles finding, showing, & deleting buffers                 */
/*                                                                         */
/* (C) Copyright 1986  Marc Adler   All Rights Reserved                    */
/*                                                                         */
/***************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include <fcntl.h>
#include "defs.h"

#ifdef UNIX
#define FILENAME_CMP(a, b)   ((a) ? strcmp(a, b) : 1)
#else
#define FILENAME_CMP(a, b)   strcmpi(a, b)
#endif

BUFINFO *CurrBuffer = NULL;
BUFINFO *BufferList = NULL;
int     LastBufId   = 0;

/* alloc_buffer - allocates space for a brand new BUFINFO structure */
BUFINFO *pascal alloc_buffer()
{
  BUFINFO *b;

  b = (BUFINFO *) emalloc(sizeof(BUFINFO));
  b->buf_id   = ++LastBufId;
  b->next_buf = BufferList;
  initlinemark(b);
  UndoCreate(b);
  BufferList = b;
  return (b);
}

/* find_buffer - returns a pointer to a buffer with the id */
BUFINFO *pascal find_buffer(id)
  int id;
{
  register BUFINFO *b;

  if (id < 0)           /* an id of -1 to -10 means pick buffer 0 to 9 */
    return (id > -MAXPICKBUF) ? PickBuffer[-id - 1] : NULL;

  for (b = BufferList;  b && b->buf_id != id;  b = b->next_buf)  ;
  return (b);     /* b is either NULL or the correct buffer */
}

/* find_bfname - returns a pointer to the buffer whose name is 'name' */
BUFINFO *pascal find_bfname(name)
  UCHAR *name;
{
  register BUFINFO *b;

  if (!name)  return(NULL);

  for (b = BufferList;  b && FILENAME_CMP(b->filename, name);  b = b->next_buf)  ;
#ifdef UNIX
  if (!b)               /* perhaps it was opened by another name, like ./name */
    for (b = BufferList;  b && !(b->filename && same_file(b->filename, name));
         b = b->next_buf)  ;
#endif
  return (b);     /* b is either NULL or the correct buffer */
}

/* next_buffer - returns a pointer to the next buffer in the ring */
BUFINFO *pascal next_buffer(b)
  BUFINFO *b;
{
  if (!b) return(NULL);
  return (b->next_buf ? b->next_buf : BufferList);
}


/* delete_buffer - wipes a buffer from the ring and gets rid of the window */
pascal delete_buffer(id)
  int  id;
{
  register BUFINFO *b, *prevb, *nextb;

  /* If we exit from a pick buffer, just delete the window it's in */
  if (id < 0)
  {
    if ((b = find_buffer(id)) == NULL)
      return (0);
    b->window = NULL;
    goto rm;
  }

  /* Locate the buffer and save a ptr to the one before it */
  for (prevb=b=BufferList;  b && b->buf_id != id;  prevb=b, b=b->next_buf) ;

  if (b)
  {
    nextb = b->next_buf;           /* get ptr to next one */
    if (b == BufferList)           /* deleting the head   */
      BufferList = nextb;
    else                           /* unchain b from list */
      prevb->next_buf = nextb;

    if (b == CurrBuffer)
      CurrBuffer = NULL;

    /* Remove all windows associated with the deleted buffer. This may    */
    /* redraw them once more, so it has to come before freeing the lines.  */
rm: KillAllBufferWindows(b);
    if (id < 0)
      return (1);

    free_buf(b->firstline);        /* free the allocated memory */
    UndoTerminate(b);
#ifdef UNIX
    if (currfile == b->filename)
      currfile = NULL;
    if (b->filename)
      free(b->filename);
#endif
    free(b);
    return (1);
  } /* end if (b) */

  return (b != NULL);       /* Return 1 or 0 */
}


/* set_currbuf - sets the Current Buffer to the buffer with 'id' */
pascal set_currbuf(id)
  int  id;
{
  register BUFINFO *b;

  if ((b = find_buffer(id)) == NULL)       /* get a ptr to the new buffer */
    return (NO);

  if (CurrBuffer)
    save_world(SAVE);
  CurrBuffer = b;                          /* Set the Current Buffer       */
  save_world(RESTORE);

  return ((int) b->buf_id);
}


/* create_buffer - reads a file into a new buffer */
pascal create_buffer(filename)
  UCHAR *filename;
{
  register BUFINFO *b;
  MY_FILE *f;
#ifdef UNIX
  char  name[MAXCHARS];

  /* BufferOpenFile() may change the name, for which there must be room */
  filename = me_strncpy0(name, filename, sizeof(name));
#endif

  /* A filename of "$n" means that we want to edit a pick buffer */
  if (filename[0] == '$' && isdigit(filename[1]) && !filename[2])
  {
    b = PickBuffer[filename[1] - '0'];
    b->filename = strsave(filename);   /* make sure the pickbuf has a name */
    if (b->firstline == NULL)
      goto a;
    else
      return((int) b->buf_id);
  }

#ifdef UNIX
  /* A buffer for something that can't be read would only pretend to be it */
  if ((f = BufferOpenFile(filename)) == NULL && access(filename, F_OK) == 0)
  {
    struct stat st;
    err((stat(filename, &st) == 0 && S_ISDIR(st.st_mode)) ?
                    "That is a directory" : "Can't read that file");
    return (NO);
  }
#endif

  /* Get space for the new buffer */
  if ((b = alloc_buffer()) == NULL)
  {
#ifdef UNIX
    if (f != NULL)
      my_close(f);
#endif
    return (NO);
  }

  /* read the file */
#ifdef UNIX
  note_disk(b, filename);
  if (f != NULL)
#else
  if ((f = BufferOpenFile(filename)) != NULL)
#endif
  {
    read_text(f, b);
    my_close(f);
    if (b->lastlnum == 0)  goto a;
    b->currlinenum = scr_col = 1;
    b->currentline = b->firstline;
  }
  else
  {
a:  b->firstline = b->currentline = b->lastline = init_line(64);
    b->lastlnum = 1;
  }

  b->filename = strsave(filename);
  b->currlinenum = 1;
#ifdef OS2
  b->asy_lst_line_chnged = 0;         /* <--(DON) */
#endif
  return ((int) b->buf_id);
}


MY_FILE *pascal BufferOpenFile(fname)
  char *fname;
{
  MY_FILE *f;
  char    *szMEPATH;
  char    szFile[2*MAXCHARS];
  extern BOOLEAN OptUseMEPATH;

  if ((f = my_open(fname, O_RDONLY | O_BINARY)) != NULL)
    return f;

  szMEPATH = getenv("MEPATH");

#ifdef UNIX
  if (*fname == '/')
    return NULL;
  while ((szMEPATH = me_path(szMEPATH, szFile, MAXCHARS)) != NULL)
  {
    strcat(szFile, "/");
    strcat(szFile, fname);
    if (strlen(szFile) < MAXCHARS &&
        (f = my_open(szFile, O_RDONLY | O_BINARY)) != NULL)
    {
      strcpy(fname, szFile);
      return f;
    }
  }
  return NULL;
#else

  while ((szMEPATH = env_parse(szMEPATH, szFile)) != NULL)
  {
    /* Append a trailing '\' */
    if (*(strend(szFile) - 1) != '\\')
      strcat(szFile, "\\");
    /* Append the file name to the path */
    strcat(szFile, fname);
    /* Try opening the file */
    if ((f = my_open(szFile, O_RDONLY | O_BINARY)) != NULL)
    {
      strcpy(fname, szFile);   /* copy the filename back */
      return f;
    }
  }

  return NULL;
#endif
}


/* show_buffer - display a buffer in a window & make it the current buffer */
pascal show_buffer(id)
  int  id;
{
  register BUFINFO *b;
  register WINDOW  *w;
  int      creating_window;

  if ((b = find_buffer(id)) == NULL)
    return (NO);

  if (CurrWindow && CurrBuffer)  /* don't do this upon editor startup */
    save_world(SAVE);

  creating_window = (b->window == NULL || find_window(b->window->win_id)==NULL);

  if (!creating_window)
  {
    set_currbuf(id);             /* Make the new buffer current */
    CurrWindow = b->window;      /*  and set the current window */
    CurrWindow->buffer = b;
  }
  else
  {
    if (!AttachBufferToNewWindow(b))
      return 0;
  }

  save_world(RESTORE);      /* get everything into global variables */
  if (creating_window)
  {
    DrawAllWindows();
    cursor_goto(scr_row = CurrWindow->top_corner.row, scr_col = 1);
  }
  else
    fix_cursor();

  return((int) b->buf_id);
}



/* change_currfile_name - changes the name of the current buffer */
pascal change_currfile_name()
{
  char buf[MAXCHARS];

  if (getarg(buf, "What is the new filename? ", MAXCHARS) && *buf)
  {
    change_bufname(CurrBuffer, buf);
    currfile = CurrBuffer->filename;
  }
}

/* change_bufname - changes the name of the a buffer */
pascal change_bufname(b, fname)
  BUFINFO *b;
  UCHAR *fname;
{
  if (b && b->filename)
  {
    char *oldname = b->filename;
    b->filename = strsave(fname);
#ifdef UNIX
    if (!same_file(oldname, fname))
      b->disk_size = -1;        /* what is in that file is not from us */
#endif
    if (currfile == oldname)
      currfile = b->filename;
    free(oldname);
  }
}
