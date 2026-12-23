/*
Hi kids,
  
  LINEIDX.C contains functions that allow ME to have real tabs. 
  
    John Andrew Palmer
    
  Additional comments added by Marc Adler, 7/31/88
*/

#include <stdio.h>
#include "defs.h"

#ifndef VM
#define HANDLE  LINE *
#endif


/* lineidx() - takes a column position and a string and returns the */
/*             0-based index into that line.                        */
/* If real tabs aren't used, this is equivalent to (col - 1).       */
COLNUMBER pascal lineidx(HANDLE line, COLNUMBER col)
{
  LINE *lp;
  char *s, *pnt;
  int  numchars, cnt = 1;

  MEM_DEREF_LINE(lp, line);
  if (col == 0)
    col = 1;

  if (!UseRealTabs || DOES_LINE_HAVE_TABS(lp) == FALSE)
    return (lp->numchars >= col) ? col - 1 : lp->numchars;

  MEM_DEREF(s, lp->text);

  for (pnt = s, numchars = lp->numchars;  numchars-- && cnt < col;  )
  {
    cnt = (*pnt == '\t') ? jap_ntabstop(cnt) : cnt + 1;
    if (cnt <= col)
      pnt++;
  }
  return pnt - s;
}


/* linecol() - takes a string and an index into the string, and returns  */
/*             the 1-based column position where the char will appear at.*/
/* If real tabs aren't used, this is equivalent to (col + 1).            */
COLNUMBER pascal linecol(HANDLE line, COLNUMBER idx)
{
  LINE *lp;
  int  cnt;
  char *s;
  char *pnt, *endpnt;

  MEM_DEREF_LINE(lp, line);

  if (!UseRealTabs || DOES_LINE_HAVE_TABS(lp) == FALSE)
    return idx+1;

  /* Callers use (numchars - 1), which wraps around for an empty line */
  if ((int) idx < 0)
    return 0;
  if (idx > lp->numchars)
    return linecol(line, lp->numchars) + (idx - lp->numchars);

  MEM_DEREF(s, lp->text);

  for (cnt = 1, pnt = s, endpnt = s + idx;  pnt < endpnt;  pnt++)
    cnt = (*pnt == '\t') ? jap_ntabstop(cnt) : cnt + 1;
  return cnt;
}


int pascal jap_ntabstop(COLNUMBER col)
{
  COLNUMBER tabstop = find_next_stop(++col);
  return (tabstop) ? tabstop : col;
}

/*
  infreespace() - returns TRUE if column 'col' is past the end of the line
*/
int pascal infreespace(HANDLE line, COLNUMBER col)
{
  MEM_DEREF_LINE(LINE *lp, line);
#ifdef NOTDEF
  MEM_DEREF(char *s, lp->text);
  return (s[lineidx(line, col)] == '\0');
#else
  return lineidx(line, col) >= lp->numchars;
#endif
}

char WantFreespaceCursor = NO;

/* freespace_curson - makes the cursor a bit thicker if we are in freespace */
pascal freespace_curson()
{
  extern unsigned Scr_Base;
  int bottom = (Scr_Base == 0xB800) ? 0x07 : 0x0D;
  if (WantFreespaceCursor)
    vidsetcursor(bottom - bottom / 2, bottom);
}

pascal freespace_cursoff()
{
  cursize();
}

pascal detab_line(HANDLE line)
{
  COLNUMBER currcol, idx;
  MEM_DEREF_LINE(LINE * lp, line);
  char      *s;
  COLNUMBER lastcol;

  if (DOES_LINE_HAVE_TABS(lp) == FALSE)
    return;

  lastcol = linecol(line, lp->numchars);
  MEM_DEREF(s, lp->text);

  for (currcol = 1; currcol <= lastcol;)
  {
    if (s[idx = lineidx(line, currcol)] == '\t')
    {
      shift_left(s, 1, idx);
      lp->numchars--;
      BufPutc(line, currcol, tab_filler, jap_ntabstop(currcol) - currcol, YES);
      MEM_DEREF(s, lp->text);
      currcol = jap_ntabstop(currcol);
    }
    else
      ++currcol;
  }
  lp->numchars = strlen(s);
}

pascal entab_line(HANDLE line)
{
  char *s;
  COLNUMBER idx;
  MEM_DEREF_LINE(LINE *lp, line);

  if (DOES_LINE_HAVE_TABS(lp) == FALSE)
    return;

  MEM_DEREF(s, lp->text);
  entab(s);
  idx = strlen(s);
  if (idx < lp->numchars)      /* leave no old text after the terminator */
    memset(s + idx, '\0', lp->numchars - idx);
  lp->numchars = idx;
}
