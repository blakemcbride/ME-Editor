/*****************************************************************************/
/* STRING.C - routines to place characters in a buffer                       */
/*                                                                           */
/* (C) Copyright  1986   Marc Adler    All Rights Reserved                   */
/*                                                                           */
/*****************************************************************************/

#include <stdio.h>
#include "defs.h"

#define CHARinsert(pos, cnt)    byteins(pos, cnt)


/* BufPutc - put a character into a text buffer */
pascal BufPutc(line, col, c, cnt, insert)
#ifdef VM
  HANDLE line;
#else
  LINE *line;
#endif /* VM */
  COLNUMBER col;
  int    c;
  int    cnt;
  int    insert;
{
#ifdef VM
  register char *pos;   /* offset into text buffer */
  MEM_DEREF_LINE(LINE *pLine, line);
  MEM_DEREF(pos, pLine->text);
  pos = pos + lineidx(line,col);
#else
  register char *pos = line->text + lineidx(line,col); /* offset into text buffer */
#endif /* VM */

  if (cnt <= 0)  return;

#ifdef VM
  if (insert || !*pos)        /* if inserting or appending to end of text */
    pLine->numchars += cnt;   /* then increase the number of chars by cnt */
  text_extend(pLine, cnt);
#else
  if (insert || !*pos)        /* if inserting or appending to end of text */
    line->numchars += cnt;    /* then increase the number of chars by cnt */
  text_extend(line, cnt);
#endif /* VM */

#ifdef VM
  MEM_DEREF(pos, pLine->text);
  pos = pos + lineidx(line,col);        /* recalc absolute address of insert */
#else
  pos = line->text + lineidx(line,col); /* recalc absolute address of insert */
#endif /* VM */

  if (insert)                 /* slide text over if inserting */
    CHARinsert(pos, cnt);
  setmem(pos, cnt, c);

  if (c == '\t')
#ifdef VM
    SET_LINE_HAS_TABS(pLine);
#else
    SET_LINE_HAS_TABS(line);
#endif /* VM */
}


/* BufPuts - put a string into a text buffer */
pascal BufPuts(line, col, str, insert)
#ifdef VM
  HANDLE line;
#else
  LINE *line;
#endif /* VM */
  COLNUMBER  col;
  char   *str;
  int    insert;
{
  register char *s;

/*
  for (s = str;  *s;  )
  {
    BufPutc(line, col, *s++, 1, insert);
    col = linecol(line, lineidx(line, col) + 1);
  }
*/
  int  len;
  char *pos; 
  LINE *pLine;

  BufPutc(line, col, ' ', len = strlen(str), insert);
  MEM_DEREF_LINE(pLine, line);
  MEM_DEREF(pos, pLine->text);
  memcpy(pos + lineidx(line,col), str, len);

  if (!insert)          /* we may have overwritten the end of the line */
    pLine->numchars = strlen(pos);

  if (strchr(str, '\t'))
    SET_LINE_HAS_TABS(pLine);
}


/* shift_right - shifts characters by count places rightwards */
pascal shift_right(line, pos, count)
  LINE *line;  register char *pos;  int count;
{
#ifdef VM
  int oldpos;
  char *s;

  MEM_DEREF(s, line->text);
  oldpos = pos - s;     /* save old base address */
  text_extend(line, count);
  MEM_DEREF(s, line->text);
  CHARinsert(s + oldpos, count);
#else
  int oldpos = pos - line->text;         /* save old base address */
  text_extend(line, count);
  CHARinsert(line->text + oldpos, count);
#endif /* VM */
}

/* CHARinsert - actual work for opening 'count' spaces in pos */
/*
pascal CHARinsert(pos, count)
  char *pos;  int count;
{
  register char *begin, *end;

  begin = pos + strlen(pos);
  end = begin + count;
  while (begin >= pos)
    (*end--) = (*begin--);
}
*/


/* fill_with_char - fills the line with character c from pos start to end */
pascal fill_with_char(line, start, end, c)
  LINE   *line;           /* ptr to buffer structure */
  char   *start, *end;    /* boundaries of the fill */
  int    c;               /* char to insert */
{
  int needed;
  register char *s = start, *e = end;
#ifdef VM
  register char *txt;
  MEM_DEREF(txt, line->text);
#else
  register char *txt = line->text;
#endif /* VM */

  /* insure that there's enough room in the line for the fill */
  if ((needed = e - txt + 1) <= 0)
    return;
  if (line->numtext <= needed)
  {
    int oldspos = s - txt;     /* save old offsets, since the address of */
    int oldepos = e - txt;     /* line->text will change by the realloc  */
    BufRealloc(line, needed);
#ifdef VM
    MEM_DEREF(txt, line->text);
    s = txt + oldspos;
    e = txt + oldepos;
#else
    s = line->text + oldspos;
    e = line->text + oldepos;
#endif /* VM */
  }

  /* do the filling */
  while (s <= e)
    if (*s++ = c) line->numchars++;
}


/* text_extend - extends the max space allocated to line->text */
/*               so it can hold 'n' more characters            */
pascal text_extend(line, n)
  LINE *line;  int n;
{
  register int new_amt;

  new_amt = line->numchars + n + 1;
  if (new_amt >= line->numtext)
    BufRealloc(line, new_amt);
}


/*********************** MEMORY RE-ALLOCATION ROUTINES ********************/

/* BufRealloc - allocates more space to a BUFFER text array */
pascal BufRealloc(line, needed)
  LINE   *line;
  int    needed;            /* new amount of space required */
{
  char *s;
  int  oldsize = line->numtext;

#ifdef VM
  HANDLE h;
  char   *t;

  /*
    The problem to watch out for here is when the page that 'line' is
    on gets swapped out to disk when the MEM_DEREF is called. This
    will mean that 'line' no longer contains a valid memory address.
    The same thing can also happen when we derefernce 'h'.... 's' might
    not be in memory anymore!
  */

  /* Get a ptr to the line's text, alloc new memory, & get a ptr to it */
  MEM_DEREF(s, line->text);
  if ((h = MEM_ALLOC(line->numtext = ntopow2(needed+1))) == (HANDLE) NULL)
  {
    err("BufRealloc() - MEM_ALLOC returns NULL");
    die(-1);
  }
  MEM_DEREF(t, h);

  /*
    Some callers have already increased 'numchars' for the text they are
    about to add, so don't go by that.
  */
  memcpy(t, s, min(oldsize, line->numtext));
  MEM_FREE(line->text);
  line->text = h;

#else
  s = emalloc(line->numtext = ntopow2(needed+1));
  memcpy(s, line->text, line->numchars);
  free(line->text);
  line->text = s;
#endif /* VM */
}


/* RE_ALLOC - allocates more space for a character array. The  */
/*            new max size of the array, which is old max * 2. */
UCHAR *pascal RE_ALLOC(oldbuf, newmax, width)
  char *oldbuf;
  int  *newmax;
  int  width;    /* width of one element */
{
  char *newbuf;
  int newsize = *newmax << 1;

  newbuf = emalloc(newsize * width);
  memcpy(newbuf, oldbuf, *newmax * width);
  free(oldbuf);
  *newmax = newsize;
  return (newbuf);
}
