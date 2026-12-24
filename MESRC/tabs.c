/****************************************************************/
/* tabs.c  - routines to handle input & changing of tabs        */
/*                                                              */
/* (C) Copyright  1986  Marc Adler   All Rights reserved        */
/****************************************************************/

#include <stdio.h>
#include <ctype.h>
#include <memory.h>
#include "defs.h"
#include "keys.h"


#define prflag (!putting&&CurrBuffer->window && CurrBuffer->window->win_visible)
#undef TABS

extern char putting;
extern char Tab_Increment;
char TABS[MAXTABS+1];        /* The tab array - element is 1 if tab is set */
char UseRealTabs = YES;
BOOLEAN TabsAreRegular = NO; /* are the tab stops still those of init_tabs()? */

/* init_tabs - initialize tab stops to be every n columns */
pascal init_tabs()
{
  register int i;

  setmem(TABS, MAXTABS, NO);    /* clear out the array */
  for (i = Tab_Increment + 1;  i <= MAXTABS;  i += Tab_Increment)
    TABS[i] = YES;
  TabsAreRegular = YES;
}


/* The undo records have screen columns, which depend on the tab stops. So */
/* each set of stops which was in use during a change is kept here.        */
typedef struct tabstate
{
  char    stops[MAXTABS+1];
  char    increment;
  char    real_tabs;
  BOOLEAN regular;
  struct tabstate *next;        /* the one before it */
  int     number;
} TABSTATE;

static TABSTATE *TabStates = NULL;

/* TabsNumber - returns the number of the tab stops which are in use now */
int pascal TabsNumber()
{
  TABSTATE *t;

  for (t = TabStates;  t;  t = t->next)
    if (t->increment == Tab_Increment && t->real_tabs == UseRealTabs &&
        t->regular == TabsAreRegular && !memcmp(t->stops, TABS, sizeof(TABS)))
      return t->number;

  t = (TABSTATE *) emalloc(sizeof(TABSTATE));
  memcpy(t->stops, TABS, sizeof(TABS));
  t->increment = Tab_Increment;
  t->real_tabs = UseRealTabs;
  t->regular   = TabsAreRegular;
  t->number    = (TabStates) ? TabStates->number + 1 : 0;
  t->next      = TabStates;
  TabStates    = t;
  return t->number;
}

/* TabsUse - goes back to the tab stops with this number. The cursor stays at */
/*   the same character. Returns YES if other ones were in use.               */
int pascal TabsUse(number)
  int number;
{
  TABSTATE *t;
  int      idx;

  if (number == TabsNumber())
    return NO;
  for (t = TabStates;  t && t->number != number;  t = t->next)  ;
  if (t == NULL)
    return NO;

  idx = lineidx(currentline, scr_col);
  memcpy(TABS, t->stops, sizeof(TABS));
  Tab_Increment  = t->increment;
  UseRealTabs    = t->real_tabs;
  TabsAreRegular = t->regular;
  scr_col = linecol(currentline, idx);
  return YES;
}


/* fill_TAB_FILL - pads position s with the proper # of blanks till tab stop */
pascal fill_TAB_FILL(s)
  char *s;
{
  register COLNUMBER end_col;
  int is_tty = prflag;

  /* find the next tab stop */
  if (!(end_col = find_next_stop(scr_col+1))) {
    if (is_tty)
      err("No more tab stops set");
    return;
  }

  UndoInsert(CurrBuffer, currlinenum, scr_col+1, NULL, end_col-scr_col-1, YES);

  BufPutc(currentline, scr_col+1, tab_filler, end_col - scr_col - 1, YES);
  scr_col = end_col;
  if (is_tty) {
    print(currentline, scr_row - 1, CurrWindow);
    RESTORE_CURSOR;
  }
}


/* find_next_stop - find the next tab stop starting at column 'col' */
pascal find_next_stop(col)
  register COLNUMBER col;
{
  char *pTab = NULL;

  if (col < MAXTABS)
    pTab = memchr(TABS + col, YES, MAXTABS - col);
  /* Regular tab stops go on beyond the end of the table */
  if (pTab == NULL && TabsAreRegular)
    return ((col - 1 + Tab_Increment - 1) / Tab_Increment) * Tab_Increment + 1;
  return (pTab == NULL) ? 0 : pTab - TABS;
/*
  for ( ;  col < MAXTABS && !TABS[col];  col++) ;
  return((col >= MAXTABS) ? 0 : col);
*/
}

/* user_set_tabs - this is done when the user hits <ALT T> */
pascal user_set_tabs()
{
  char buf[MAXCHARS];

  if (Is_Interpreting || 
      choice("Do you want to clear the current tab stops? (y/n)"))
  {
    setmem(TABS, MAXTABS, NO);
    TabsAreRegular = NO;
  }
  if (getarg(buf,"Input each tab stop separated by a space: ",MAXCHARS) && *buf)
    parse_tabstops(buf);
}

/* parse_tabstops - takes a line of numbers and sets the tab stops */
pascal parse_tabstops(buf)
  char *buf;
{
  register char *s = buf;
  char *start;
  int  n, c;

  if (s == NULL)  return;

  while ((start = s = span_blanks(s)) != EOL && isdigit(*s++))
  {
    while ((c = *s) && isdigit(c))              /* move past the number */
      s++;
    if ((n = atoi(start)) > 0 && n < MAXTABS)   /* convert to integer */
      TABS[n] = YES;                            /*  and set the tab   */
  }
}
