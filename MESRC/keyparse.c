/*===========================================================================*/
/*                                                                           */
/* File    : KEYPARSE.C                                                      */
/*                                                                           */
/* Purpose : This file contains the routines which transform key codes into  */
/*           keynames and vice-versa. These functions are :                  */
/*                KeynameToInt() and IntToKeyname()                          */
/*                                                                           */
/* History : 3/11/89 - created                                               */
/*                                                                           */
/* (C) Copyright 1989 Marc Adler/Magma Systems     All Rights Reserved       */
/*===========================================================================*/

#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include "keys.h"
#ifdef UNIX
#include <strings.h>
#define strnicmp strncasecmp
#endif

#define KEY_BADKEY  -1

#define IS_FCN  0x0100

#define FUNCTIONATE(key)   (IS_FCN | (key))
#define UNFUNCTIONATE(key) ((key) & 0xFF)

#define KBD_ALTSHIFT            0x08
#define KBD_CTLSHIFT            0x04
#define KBD_SHIFTSHIFT          0x02

#define NORM_FCN        FUNCTIONATE(187)
#define SHIFT_FCN       FUNCTIONATE(212)
#define CTRL_FCN        FUNCTIONATE(222)
#define ALT_FCN         FUNCTIONATE(232)

typedef struct _prefix
{
  char *prefix;
  int  cnt;
  int  retval;
} SHIFT_PREFIX;

SHIFT_PREFIX ShiftPrefixes[] =
{
  "^",    1, KBD_CTLSHIFT,
  "ALT",  3, KBD_ALTSHIFT,
  "CTRL", 4, KBD_CTLSHIFT,
  "SHIFT",5, KBD_SHIFTSHIFT,            /* must come before "SH" */
  "SH",   2, KBD_SHIFTSHIFT,
  NULL,   0, 0
};


/* Table of ALT keys and their values */
struct _alts
{
  char *altchars;
  int  altbase;         /* base value + position in string = encoded value */
} alts[5] =
{
  "QWERTYUIOP", 144,
  "ASDFGHJKL",  158,
  "ZXCVBNM",    172,
  "12345678",   248,
  "90-+",       128
};


/* This structure is for this lexical analyzer to identify keywords */
typedef struct _keyword
{
  char *name;
  int  norm_val;
  int  ctrl_val;
  int  shift_val;
  int  alt_val;
} KEYWORD;

/* This is a table of PC keystroke tokens. This may be expanded to */
/* include any keystroke you want.                                 */
KEYWORD edit_keys[] =
{
               /* NORM */     /* CTRL */         /* SHIFT */
  { "BACKSPACE",  8,          127,               0		},
  { "BACKTAB",    143,        0,                 0		},
  { "DEL",        211,        0,                 SH_DEL		},
  { "DOWN",       208,        0,                 SH_DOWN	},
  { "END",        207,        CTRL_END,          SH_END		},
  { "ENTER",      13,         10,                0		},
  { "ESC",        27,         0,                 0		},
  { "FIVE",       '5',        0,                 SH_FIVE	},
  { "GREY-MINUS", 136,        0,                 136	},
  { "GREY-PLUS",  140,        0,                 140	},
  { "HOME",       199,        CTRL_HOME,         SH_HOME	},
  { "INS",        210,        0,                 SH_INS		},
  { "LEFT",       203,        CTRL_LEFT,         SH_LEFT	},
  { "MINUS",      136,        ('_' & 0x1F),      SH_MINUS	},
  { "PGDN",       209,        CTRL_PGDN,         SH_PGDN	},
  { "PGUP",       201,        CTRL_PGUP,         SH_PGUP	},
  { "PLUS",       140,        0,                 SH_PLUS	},
  { "PRTSCR",     157,        242,               0		},
  { "RETURN",     13,         10,                0		},
  { "RIGHT",      205,        CTRL_RIGHT,        SH_RIGHT	},
  { "TAB",        9,          0,                 143		},
  { "UP",         200,        0,                 SH_UP		}
};

#define EDITKEYSIZE     (sizeof(edit_keys) / sizeof(KEYWORD))


#ifdef TEST
main()
{
  char buf[80];
  int  key;

  while (gets(buf))
  {
/*
    printf("%d\n", KeynameToInt(buf));
*/
    IntToKeyname(atoi(buf), buf);
    printf("%s\n", buf);
  }
}
#endif /* TEST */


int KeynameToInt(keystr)
  char *keystr;
{
  int  n;
  int  mode;
  int  keyval = KEY_BADKEY;
  char *szEnd;
  char szUpper[32];

  /*
    Capitals do not matter. The names in the tables are in capitals.
  */
  for (n = 0;  keystr[n] && n < sizeof(szUpper) - 1;  n++)
    szUpper[n] = toupper((unsigned char) keystr[n]);
  if (keystr[n])
    return KEY_BADKEY;                  /* no name is that long */
  szUpper[n] = '\0';
  keystr = szUpper;

  /*
    Move past the opening '<'
  */
  if (*keystr == '<')
    keystr++;

  /*
    Get rid of the closing '>'
  */
  szEnd = keystr + strlen(keystr) - 1;
  if (szEnd >= keystr && *szEnd == '>')
    *szEnd = '\0';

  /*
    Test if the key is a function key of the form :
       ALT
       CTRL or ^
       SHIFT or SH
  */ 
  if ((mode = is_shiftstate(&keystr)) ||    /* we have a function key */
       toupper(*keystr) == 'F' && keystr[1])
  {
    /*
      Check for <shift state><edit key>  ie: CTRL-PGDN
    */
    if ((n = check_reserved_word(keystr, edit_keys, EDITKEYSIZE)) >= 0)
    {
      if (mode == 0)                    /* FIVE, which starts with an F */
        return edit_keys[n].norm_val;
      if (mode == KBD_CTLSHIFT)
        return edit_keys[n].ctrl_val;
      else if (mode == KBD_SHIFTSHIFT)
        return edit_keys[n].shift_val;
      else if (mode == KBD_ALTSHIFT)
        return edit_keys[n].alt_val;
    }

    /*
      Check for function key
    */
    if (toupper(*keystr) == 'F' && keystr[1])
    {
      keystr++;

      switch (mode)
      {
        case KBD_ALTSHIFT :
          mode = ALT_FCN;
          break;
        case KBD_CTLSHIFT:
          mode = CTRL_FCN;
          break;
        case KBD_SHIFTSHIFT:
          mode = SHIFT_FCN;
          break;
        default :
          mode = NORM_FCN;
          break;
      }

      /* Check for a numeric suffix */
      if (isdigit(*keystr) && (n = atoi(keystr)) >= 1 &&
          n <= ((mode == NORM_FCN) ? 12 : 10))
        keyval = UNFUNCTIONATE(mode) + (n - 1);
    } 
    
    else if (*keystr == '\0')           /* nothing after the prefix */
      ;

    else if (mode == KBD_ALTSHIFT)      /* an ALT key */
      keyval = find_alt(*keystr);
      
    else if (mode == KBD_CTLSHIFT)      /* a CTRL key */
      if (isalpha(*keystr) || strchr("@\\]^_", *keystr) != NULL)
        keyval = *keystr - 'A' + 1;
  } /* is_fcnkey */
  
  /* Check the PC keystroke table to see if the token is there */
  else if ((n = check_reserved_word(keystr, edit_keys, EDITKEYSIZE)) >= 0)
    keyval = edit_keys[n].norm_val;

  return(keyval);
}


int is_shiftstate(str)
  char **str;
{
  register char *s = *str;
  SHIFT_PREFIX  *p;
  
  /* decode the prefix */
  for (p = ShiftPrefixes;  p->prefix && strnicmp(s, p->prefix, p->cnt);  p++)
    ;
  s += p->cnt;

  /* Filter out a '-' or a '_' if it's not the last character */
  if (s[1] && (*s == '_' || *s == '-'))
    s++; 

  *str = s;             /* move past the prefix part */
  return(p->retval);    /* return the prefix code    */
}


/* find_alt - takes care translating of 'ALT-char' sequence */
find_alt(c)
  int  c;
{
  int  i;
  char *s;
  struct _alts *a;

  /* search the string in alt[i] for the char - if it's in, return */
  /* the base value plus its position in the string.               */
  for (a = alts, i = 0;  i < 5;  i++, a++)
    if ((s = strchr(a->altchars, c)) != NULL)
      return (int) (a->altbase + (s - a->altchars));
  return 0;
}


/* check_reserved_word - does a fast binary search on a KEYWORD table */
check_reserved_word(word, tab, tablesize)
  char    *word;
  KEYWORD tab[];
  int     tablesize;
{
  int low, mid, high, cond;

  low = 0;                     /* set the limits */
  high = tablesize - 1;

  while (low <= high)
  {
    mid = (low+high) / 2;
    if ((cond = strcmp(word, tab[mid].name)) < 0)
      high = mid - 1;
    else  if (cond > 0)
      low = mid + 1;
    else
      return(mid);
  }

  return(-1);                 /* FAILURE */
}



/****************************************************************************/
/*                                                                          */
/*                   IntToKeyname() Rotuines                                */
/*                                                                          */
/****************************************************************************/

int IntToKeyname(int iKey, char *szName)
{
  struct _alts *a;
  KEYWORD *e;
  int     i;

  if (iKey >= ' ' && iKey < 127)
    return sprintf(szName, "%c", iKey);

  /*
    Check for ALT-x
  */
  for (a = alts, i = 0;  i < 5;  i++, a++)
    if (iKey >= a->altbase && iKey < a->altbase + strlen(a->altchars))
      return sprintf(szName, "<ALT-%c>", a->altchars[iKey - a->altbase]);

  /*
    Check for F1-10, SH_F1-10, ALT_F1-10, CTRL_F1-10
  */
  if (iKey >= F1 && iKey <= F10)
    return sprintf(szName, "<F%d>", iKey - F1 + 1);
  if (iKey >= SH_F1 && iKey <= SH_F10)
    return sprintf(szName, "<SHIFT-F%d>", iKey - SH_F1 + 1);
  if (iKey >= ALT_F1 && iKey <= ALT_F10)
    return sprintf(szName, "<ALT-F%d>",   iKey - ALT_F1 + 1);
  if (iKey >= CTRL_F1 && iKey <= CTRL_F10)
    return sprintf(szName, "<CTRL-F%d>",  iKey - CTRL_F1 + 1);

  /*
    Check for another function key
  */
  for (i = 0, e = &edit_keys[0];  i < EDITKEYSIZE;  i++, e++)
  {
    if (e->norm_val == iKey)
      return sprintf(szName, "<%s>", e->name);
    if (e->ctrl_val == iKey)
      return sprintf(szName, "<CTRL-%s>", e->name);
    if (e->shift_val == iKey)
      return sprintf(szName, "<SHIFT-%s>", e->name);
  }

  /*
    Check for a ctrl key
  */
  if (iKey < ' ')
    return sprintf(szName, "^%c", iKey + '@');

  if (iKey == F11)
    return sprintf(szName, "<F11>");
  if (iKey == F12)
    return sprintf(szName, "<F12>");

  return sprintf(szName, "<%d>", iKey);
}
