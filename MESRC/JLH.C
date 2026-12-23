// jlh.c:C function additions to ME editor(used with macro language)

#include <stdio.h>
#include "defs.h"

// globals
extern char Tab_Increment;
extern char pat[];
extern char last_pattern[];
extern char last_replacement[];

static char gcaSavePat[MAXCHARS];
static char gcaSaveLastPat[MAXCHARS];
static char gcaSaveLastReplc[MAXCHARS];


//fGetTabIncrement:get current tab increment
int 
fGetTabIncrement(void)
{
  return Tab_Increment;
}

// fRestorePattern:restore saved search / replace patterns
fRestorePattern(void)
{
  memcpy(pat, gcaSavePat, MAXCHARS);
  memcpy(last_pattern, gcaSaveLastPat, MAXCHARS);
  memcpy(last_replacement, gcaSaveLastReplc, MAXCHARS);
}

// fSavePattern:save current search / replace patterns
fSavePattern(void)
{
  memcpy(gcaSavePat, pat, MAXCHARS);
  memcpy(gcaSaveLastPat, last_pattern, MAXCHARS);
  memcpy(gcaSaveLastReplc, last_replacement, MAXCHARS);
}

// fSetChar:set current character in current line to the passed in value
fSetChar(int iChar)
{
  MEM_DEREF_LINE(LINE *pCl, currentline);
  MEM_DEREF(char *s, pCl->text);
  s[lineidx(currentline, scr_col)] = iChar;
}
