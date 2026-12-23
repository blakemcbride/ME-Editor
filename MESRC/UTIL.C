/************************************************************************/
/* util.c  -  various utility routines for cursor movement, etc.        */
/*                                                                      */
/* (C) Copyright 1986  Marc Adler    All Rights Reserved                */
/*                                                                      */
/************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include <fcntl.h>
#ifdef TC
#include <alloc.h>
#else
#include <malloc.h>
#endif
#include "defs.h"
#include "keys.h"


/* abs_pos - take a line and scr_col & translates into corr. address of line */
unsigned char *pascal abs_pos(line, col)
#ifdef VM
  HANDLE line;
#else
  register LINE *line;
#endif /* VM */
  register COLNUMBER col;
{
#ifdef VM
  MEM_DEREF_LINE(LINE *pLine, line);
  MEM_DEREF(char *s, pLine->text);
  return s + lineidx(line,col);
#else
  return line->text+lineidx(line,col);
#endif /* VM */
}


LINENUMBER pascal cl_to_cln(p)
#ifdef VM
  HANDLE p;
#else
  register LINE *p;
#endif /* VM */
{
  LINENUMBER i = 1;

#ifdef VM
  HANDLE q;
  LINE   *pLine;

  for (q = firstline;  q != p;  q = pLine->next, i++)
    MEM_DEREF_LINE(pLine, q);
#else
  register LINE *q;
  for (q = firstline;  q != p;  q = q->next, i++) ;
#endif /* VM */

  return (i);
}


/* getnext - goes count lines from a line - backwards or forwards */
#ifdef VM
HANDLE pascal getnext(line, count)
  HANDLE line;
#else
LINE *pascal getnext(line, count)
  register LINE *line;
#endif /* VM */
  LINENUMBER count;
{
  LINENUMBER i;

  for ( i = abs(count); i > 0 && line != NULL; i--)
    if (line == lastline && count > 0 || line == firstline && count < 0)
      break;
    else
#ifdef VM
    {
      MEM_DEREF_LINE(LINE *pLine, line);
      line = (count > 0) ? pLine->next : pLine->prev;
    }
#else
      line = (count > 0) ? line->next : line->prev;
#endif /* VM */
  return(line);
}


int pascal ntopow2(n)
  int n;
{
  register int space;

  for (space = 8;  space <= n;  space <<= 1)  ;
  return(space);
}

/* set_new_cl - used by next(prev)word - sets cline to p with new scr_col */
/*            - rflag is needed cause certain routines (like mail, read)  */
/*              don't need refresh.                                       */
#ifdef VM
pascal set_new_cl(line, linenum, pos, rflag)
  HANDLE line;
  COLNUMBER pos;
#else
pascal set_new_cl(line, linenum, pos, rflag)
  LINE *line;
  char *pos;  /* place we are in the line */
#endif /* VM */
  LINENUMBER linenum;
  int  rflag;
{
#ifdef VM
  scr_col = linecol(line, pos - 1);
#else
#ifdef PALMER
  scr_col = linecol(line, (unsigned) pos - (unsigned) line->text);
#else
  scr_col = pos - line->text + 1;
#endif
#endif /* VM */

  CurrBuffer->currentline = currentline = line;
  CurrBuffer->currlinenum = currlinenum = linenum;
  if (rflag && CurrBuffer->window && CurrBuffer->window->win_visible) {
    refresh();
    RESTORE_CURSOR;
  }
}

/* span_notalnum - goes past white space on one line */
unsigned char *pascal span_notalnum(pos)
  register char *pos;
{
  for ( ; *pos && !isalnum(*pos); pos++) ;
  return((*pos) ? pos : EOL);
}

/* back_alnum - moves back over white space until char found or limit */
unsigned char *pascal back_alnum(pos, limit)
  register char *pos, *limit;
{
  for ( ; isalnum(*pos); pos--)
    if (pos <= limit)  return(EOL);
  return(pos);
}

/* back_notalnum - goes back over chars until whitespace or BOL found */
unsigned char *pascal back_notalnum(pos, limit)
  register char *pos, *limit;
{
  for ( ; !isalnum(*pos); pos--)
    if (pos <= limit)  return(EOL);
  return(pos);
}

/* span_alnum - goes past non-whitespace */
unsigned char *pascal span_alnum(pos)
  register char *pos;
{
  for ( ; isalnum(*pos); pos++)
    if (!*pos) return(EOL);
  return(pos);
}


/* span_blanks - goes past white space on one line */
unsigned char *pascal span_blanks(pos)
  register char *pos;
{
  for ( ; isspace(*pos); pos++) ;
  return((*pos) ? pos : EOL);
}

/* back_blanks - moves back over white space until char found or limit */
unsigned char *pascal back_blanks(pos, limit)
  register char *pos, *limit;
{
  for ( ; isspace(*pos); pos--)
    if (pos <= limit)  return(EOL);
  return(pos);
}

/* back_chars - goes back over chars until whitespace or BOL found */
unsigned char *pascal back_chars(pos, limit)
  register char *pos, *limit;
{
  for ( ; !isspace(*pos); pos--)
    if (pos <= limit)  return(EOL);
  return(pos);
}

/* span_chars - goes past non-whitespace */
unsigned char *pascal span_chars(pos)
  register char *pos;
{
  for ( ; !isspace(*pos); pos++)
    if (!*pos) return(EOL);
  return(pos);
}

pascal is_all_blanks(p)
#ifdef VM
  HANDLE p;
#else
  register LINE *p;
#endif /* VM */
{
#ifdef VM
  char *ptext;
  MEM_DEREF_LINE(LINE *pLine, p);
  MEM_DEREF(ptext, pLine->text);
  return(p == (HANDLE) NULL || span_blanks(ptext) == EOL);
#else
  return(p == NULL || span_blanks(p->text) == EOL);
#endif /* VM */
}

/* esc - returns the actual value of an escaped character */
int pascal esc(c)
  register char c;
{
  switch (c) {
    case 'b' : return('\b');
    case 'n' : return('\n');
    case 'r' : return('\r');
    case 't' : return('\t');
    case 'f' : return('\f');
    case 'E' : return(ESC);
    default  : return(c);
  }
}

#ifdef TC
#include <alloc.h>
#endif

/* emalloc - allocate "size" bytes and dies if it can't be done */
unsigned char *pascal emalloc(size)
  unsigned int size;
{
  char *s;

#ifdef PALMER
  if ((s = calloc(1,size)) == NULL) {
    char msg[80];
#ifdef TC
    sprintf(msg, "calloc(1,%d)==NULL, coreleft()==%l",size,coreleft());
#else
    sprintf(msg, "calloc(1,%d)==NULL, coreleft()==%l",size,how_much_mem()*16L);
#endif
    err(msg);
#else
  if ((s = calloc(size, 1)) == NULL) {
    err("OUT OF MEMORY!!! CAN'T CONTINUE!!!");
#endif
    die(-1);
  }
  return(s);
}

/* strsave - makes a permanent copy of string str */
unsigned char *pascal strsave(str)
  char *str;
{
  return strcpy( emalloc(strlen(str) + 1), str );
}

/* BACK - erases character to the left */
pascal BACK()
{
  printf("\b \b");
}

unsigned char *pascal cmax(s1, s2)
  register char *s1, *s2;
{
  return (s1 >= s2) ? s1 : s2;
}

pascal max(a, b) {  return (a >= b) ? a : b; }
pascal min(a, b) {  return (a <= b) ? a : b; }
LINENUMBER pascal lmin(LINENUMBER a, LINENUMBER b) { return (a <= b) ? a : b; }


int pascal fgetline(fp, s, n, bHasTabs)
  MY_FILE *fp;
  char *s;
  int  n;
  BOOLEAN *bHasTabs;
{
  register int  i, c;
  register int  limit = n - 1;

  register int  mask;
  extern   char HighBitsOff;

/*
  if (fp->_flag & _IOEOF)  return (EOF);
*/

  mask = (HighBitsOff) ? 0x007F : 0x00FF;
  *bHasTabs = FALSE;

  for (i = 0;  i < limit;  i++)
  {
    if (((c = my_getc(fp)) == MY_EOF && fp->_cnt <= 0) ||  c=='\r' || c=='\n')
      break;
    if ((c &= mask) == '\t')
    {
      if (!UseRealTabs)
      {
        int col;
        if ((col = find_next_stop(i+2)))
        {
          setmem(s, n = col - (i+1), ' ');      /* expand tabs to blanks */
          s += n;             /* move the buffer pointer past the blanks */
          i += (n - 1);       /* "n-1" to compensate for i++ in the loop */
        }
        else
          *s++ = ' ';
      }
      else
      {
        *s++ = c;
        *bHasTabs = TRUE;
      }
    }
    else
      *s++ = c;
  }
  *s = '\0';

  if (c == '\r')
  {
    /* Since our own read() doesn't perform CRLF translation, we should */
    /* perform our own. If we see a \r\n combo, just return \n.         */
    if (fp->_cnt <= 0)  /* Make sure \r doesn't occur on a BUF boundary.*/
    {
      my_filbuf(fp);
      fp->_cnt++;
      fp->_ptr--;
    }


    if (*fp->_ptr == '\n')      /* If \n occurs, gobble it up & return. */
      c = my_getc(fp);
  }

  return (c == MY_EOF && !i) ? -1 : i;
}


/* sysfile_open - tries to find the system files WPDEFAULT, NYW.HLP, etc */
MY_FILE *pascal sysfile_open(fname, mode)
  char *fname;
  int  mode;
{
  char *path;
  MY_FILE *f;
  char *pth, *s;
  char buf[MAXCHARS];

  if (MEPath == NULL)
  {
    if ((MEPath = getenv("ME")) == NULL)
      MEPath = getenv("PATH");
  }
  path = MEPath;

  if ((f = my_open(fname, mode)) != NULL)    /* first try current direct */
    return f;

  if (MEPath == NULL)  return(NULL);         /* Can't try anymore dirs   */

  /* traverse the path string */
  for (f=NULL, pth=path;  (pth = env_parse(pth, buf)) != NULL;  )
  {
    s = strend(buf);
    if (s[-1] != '\\')                       /* add the backslash        */
      *s++ = '\\';
    strcpy(s, fname);                        /* tack on file name to path*/
    if ((f = my_open(buf, mode)) != NULL)
      break;
  }

  return f;
}


unsigned char *pascal env_parse(src, dest)
  char *src, *dest;
{
  char *delimiters = ";, \t";

  if (!src || !*src)      /* ran out of string */
    return(NULL);

  while (*src && !strchr(delimiters, *src))
    *dest++ = *src++;     /* copy until ; */
  *dest = '\0';
  while (*src && strchr(delimiters, *src))   /* span the delimiter */
    src++;
  return(src);            /* next place to start scanning */
}


/****************** RETURN VALUE FUNCTIONS FOR THE INTERPRETER ***************/

#define NUMBER  257      /* these defs must be the same as the ones in int.h */
#define STRING  259

pascal gen_int_return(n)
  int n;
{
  if (Is_Interpreting)
  {
    RetValueSet = YES;
    ReturnValue.u.intret = n;
    ReturnValue.rettype = NUMBER;
  }
  return(n);
}

pascal gen_str_return(s)
  char *s;
{
  if (Is_Interpreting)
  {
    RetValueSet = YES;
    ReturnValue.u.strret = s;
    ReturnValue.rettype = STRING;
  }
}

/*
pascal abs(n)
{
  return (n >= 0) ? n : -n;
}
*/

#ifdef NOTDEF
#include <dos.h>
pascal tellmem()
{
  unsigned totmem;
  unsigned int  nextpsp, *pn;
  extern unsigned _psp;

  totmem = (* (int far *) 0x400013L);
  pn = &nextpsp;
  movedata(_psp, 2, FP_SEG(pn), FP_OFF(pn), sizeof(unsigned));
  /* 10 is added for 160 byte psp area */
  totmem -= (nextpsp + 10) >> 6;
  return totmem;
}
#endif

/*
  strend(s) - returns a pointer to the terminating NULL character in a string
*/
char *pascal strend(s)
  register char *s;
{
  while (*s++)  ;
  return(s-1);
}

