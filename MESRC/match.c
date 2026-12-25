/**********************************************************************/
/* mmatch.c - handles pattern matching and substitution and merging   */
/*                                                                    */
/* (C) Copyright 1984  Marc Adler     All Rights Reserved             */
/**********************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"

#define NEWGREP
#define BRACES

#ifdef NEWGREP
#define CHARinsert(startpos,endpos,cnt)    SlideRight(startpos, endpos, cnt)
extern UCHAR *getccl();
extern UCHAR *CompileTerm(), *CompileExpr();
extern UCHAR *DumpPat();
#else
#define CHARinsert(pos,cnt)        byteins(pos, cnt)
#endif

#define AGAIN   0          /* modes for getpat to return */
#define NEWPAT  1
#define BACKWARDS 0
#define FORWARD 1

#define STOP_SUB   -2

#define EOS     '\0'       /* chars used to represent meta-characters */
#define ALT     '|'
#define ANY     '?'
#define BOL     '^'
#define CCL     '\0133'
#define CHAR    127
#define CLOSURE '*'
#define SETCURSOR ('c' & 037)
#define PLUS    '+'
#undef  EOL
#define EOL     '$'
#define NCCL    ('n' & 037)
#define DITTO   '\007'

static int ip;       /* current focus of interest in the source pattern */

char   Pattern[MAXPATTERN];           /* internal repr of most recent pattern  */
char   last_pattern[MAXCHARS]; /* visual representation of last pattern */
char   last_replacement[MAXCHARS]; /* visual repr of last replacement   */
int    MatchedCursorPos;       /* where the \c matched, or ERR */
static HANDLE MatchedCursorLine; /*   and in which line          */

HANDLE hEndingLine;
static char *PatLimit;         /* the compiled pattern must stay below this */
static int GroupLevel;         /* how many '{' are open while compiling */
/* The groups \(...\) are counted through the whole pattern, also into and out */
/*   of '{...}'. Each side of a '|' goes on from the same number, so that both */
/*   may have a \1, and what follows goes on from the higher one. Bit n of a   */
/*   set is for group \n+1.                                                    */
static int NumGroups;          /* how many were begun while compiling    */
static int GroupsClosed;       /* the set of those which \1 to \9 can use */
static int OpenGroups;         /* how many of them are in brace_stack    */
static int PatternGroups = 0;  /* the set of the groups in Pattern       */
static char PatternCase = NO;  /* case_ignored when Pattern was compiled */


#define STARTBRACE '('
#define ENDBRACE   ')'
#define BRACEREF   '\006'
#define LITERAL    0x80         /* BRACEREF, LITERAL+c is c itself, in the */
                                /*   new text of a substitution            */
#define MAXBRACES  9

/* A group is '{', its length in two bytes, its elements and a 0. An OR is '|', */
/*   its length, how far the right side is from it, and both sides with a 0.    */
#define GROUPHEAD  3
#define ORHEAD     5
#define GETLEN(p)     (((p)[0] & 0xFF) | (((p)[1] & 0xFF) << 8))
#define PUTLEN(p, n)  ((p)[0] = (n) & 0xFF, (p)[1] = ((n) >> 8) & 0xFF)

char   brace_stack[MAXBRACES];
static char *brace_start[MAXBRACES];    /* where they begin in the pattern */
int    braslist[MAXBRACES];
int    braelist[MAXBRACES];
static HANDLE brasline[MAXBRACES], braeline[MAXBRACES];  /* and in which line */

#ifndef NEWGREP
#define MAXALTS 9
char   AltIndex;
char   *Alternatives[MAXALTS+1];
#endif

char   search_prompt = NO;     /* getarg() needs special handling if ON */
char   case_ignored  = NO;     /* YES if last_pattern had case ignored  */
char   case_prompt   = NO;     /* YES if getpat should prompt for case  */

char *strndx();
char PatHasMetachars;
char *SearchingMsg = "Searching...";
BOOLEAN bApproveGlobal;
unsigned char bittable[] = {0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80};

#define PREDEF_ABBREV_CHAR   ':'

typedef struct predef_pattern
{
  char *szPattern;
  int  chAbbrev;
} PREDEF_PATTERN;

PREDEF_PATTERN PreDefinedPatterns[] =
{
  "[a-zA-Z0-9]",  'a',            /* :a => alphanumeric */
  "[ \t]+",       'b',            /* :b => whitespace */
  "[a-zA-Z]",     'c',            /* :c => alpha      */
  "[0-9]",        'd',            /* :d => any digit  */
  "[^\\[\\]\\:<>|=+;, \t]+", 'f', /* :f => filename   */
  "[0-9a-fA-F]+", 'h',            /* :h => hex number */
  "[0-9]+",       'i',            /* :i => integer    */
  "[a-zA-Z_][a-zA-Z_0-9]+", 'l',  /* :l => valid C identifier */
#ifdef UNIX
  "{/|}{[^/\\[\\]\\:<>|=+;, \t]+/+}*[^/\\[\\]\\:<>|=+;, \t]+", 'p',  /* :p => pathname */
#else
  "{[a-zA-Z]\\:|}{\\\\|}{:f\\\\}*:f",  'p',  /* :p => pathname */
#endif
  "[a-zA-Z]+",    'w',            /* :w => word */
  NULL,           '\0'
};
extern char *GetPredefPattern();


/**********************************************************************/
/*                  SEARCH & PATTERN MAKING MODULES                   */
/**********************************************************************/

pascal SearchForward()
{
  search(1);
}

pascal SearchBackward()
{
  search(0);
}


/* search - the main driver for the <+-SEARCH> commands */
pascal search(dir)
  int dir;  /* direction of search - 1 = forwards, 0 = backwards */
 {
  int pos = lineidx(currentline,scr_col); /* index of place to start search  */
  int mode;            /* set to AGAIN if user searches for previous pattern */

  if ((mode = getpat(Pattern)) == ERR)  goto a;
  if (mode == AGAIN/*|| !dir*/)    /* don't get stuck at old matched pattern */
    pos += (dir) ? 1 : -1;

  UndoGoto(CurrBuffer, currlinenum, scr_col);

  message(SearchingMsg, YES);

  if ((pos = matchaline(currentline, pos, Pattern, dir)) >= 0) /* found a match  */
  {
    if (MatchedCursorPos != ERR)   /* the \c may be in a later line          */
      while (currentline != MatchedCursorLine && currentline != lastline)
      {
        currentline = getnext(currentline, (LINENUMBER) 1);
        currlinenum++;
      }
    matchprint(pos, NO);           /* move the cursor to the matched column  */
    gen_int_return(pos+1);
  }
  else
a:  gen_int_return(NO);

  Show_All_Status_Lines();
}


/* matchaline - attempts to find a match starting at 'line' column 'pos' */
int pascal matchaline(line, pos, pat, dir)
  char *pat;
  int  pos, dir;
#ifdef VM
  HANDLE   line;
#else
  register LINE *line;
#endif
{
  LINENUMBER cnt = 0;           /* counter for # of lines moved up or down */
  int  end;                     /* records the column AFTER the match      */
  int  nchars;
  char *pText;
  LINE *pLine;

  MEM_DEREF_LINE(pLine, hEndingLine = line);
  nchars = pLine->numchars;

  /* If the cursor is in free space, then backwards the end of the line is */
  /*   the first place to look at, where a '$' matches. Forwards there is  */
  /*   nothing behind it, so go on in the next line.                       */
  if (dir && pos > nchars)
    pos = ERR;
  else if (!dir && pos > nchars)
    pos = nchars;

#ifdef VM
  MEM_DEREF(pText, pLine->text);
  while (pLine && (pos = match_one_line(pText, pos, &end, pat, dir)) < 0)
#else
  while (line && (pos = match_one_line(line->text, pos, &end, pat, dir)) < 0)
#endif /* VM */
  {
    if (dir)    /* Forward */
    {
#ifdef VM
      MEM_DEREF_LINE(pLine, line = pLine->next);
      if (pLine)
        MEM_DEREF(pText, pLine->text);
#else
      line = line->next;
#endif /* VM */
      cnt++;
      pos = 0;
    }
    else
    {
#ifdef VM
      MEM_DEREF_LINE(pLine, line = pLine->prev);
      if (pLine)
        MEM_DEREF(pText, pLine->text);
#else
      line = line->prev;
#endif /* VM */
      cnt--;
#ifdef VM
      if (pLine)
        pos = pLine->numchars;      /* the end is the first place to look at */
#else
      if (line)
        pos = max(line->numchars - 1, 0);
#endif /* VM */
    }
    hEndingLine = line;
  }

  /* Print an error message if the pattern wasn't found */
  if (line == NULL) {
    err("no matches");
    return(ERR);
  }

  currentline = line;
  currlinenum += cnt;
  return(pos);
} /* match_a_line */


static int rmatch(), closure(), has_backref();
static forget_tried();
static char HasBackref = NO;    /* is there a \1 in the pattern? */
static int EolMatched = NO;     /* did the last match look at the line's end? */
static int BolMatched = NO;     /* or at its beginning?                       */
static int NoBol = NO;          /* YES if '^' must not match: a replacement has */
                                /*   taken away what was at the beginning      */
static HANDLE hNoBolLine;       /*   of this line                              */
static int MatchLimit = ERR;    /* if not ERR, a match must end here or before */

/* What the \(...\) and the \c have matched so far. When an attempt fails, that */
/*   must be as before it.                                                      */
typedef struct
{
  int    beg[MAXBRACES], end[MAXBRACES];
  HANDLE begline[MAXBRACES], endline[MAXBRACES];
  int    cursor;
  HANDLE cursorline;
} GROUPS;

static save_groups(g)
  GROUPS *g;
{
  memcpy(g->beg, braslist, sizeof(braslist));
  memcpy(g->end, braelist, sizeof(braelist));
  memcpy(g->begline, brasline, sizeof(brasline));
  memcpy(g->endline, braeline, sizeof(braeline));
  g->cursor = MatchedCursorPos;
  g->cursorline = MatchedCursorLine;
}

static restore_groups(g)
  GROUPS *g;
{
  memcpy(braslist, g->beg, sizeof(braslist));
  memcpy(braelist, g->end, sizeof(braelist));
  memcpy(brasline, g->begline, sizeof(brasline));
  memcpy(braeline, g->endline, sizeof(braeline));
  MatchedCursorPos = g->cursor;
  MatchedCursorLine = g->cursorline;
}

/* clear_groups - forgets what the \(...\) matched, maybe in another line */
static clear_groups()
{
  EolMatched = BolMatched = NO;
  MatchedCursorPos = ERR;
  memset(braslist, 0, sizeof(braslist));
  memset(braelist, 0, sizeof(braelist));
  memset(brasline, 0, sizeof(brasline));
  memset(braeline, 0, sizeof(braeline));
}

/* match_one_line - tries to find at match just in one line starting at col */
int pascal match_one_line(lin, col, endcol, pat, dir)
  register char *lin, *pat;
  register int  col;
  int *endcol;          /* records the column AFTER the match */
  int dir;              /* 1 for FORWARD, 0 for BACKWARDS     */
{
  int  result;
  int  delta;           /* incr to move column pointer */
  HANDLE hStartLine = hEndingLine;

  if (col < 0)
    return ERR;

  *endcol = ERR;        /* set default to no match */

  if (!PatHasMetachars)
  {
    char *start = lin + col;
    char *match;
    int  matchcol;
    int  slen = strlen(start);
    int  plen = strlen(pat);
    char *strrndx();

    if (dir)
      match = strndx(start, slen, pat, plen);
    else
    {
      /* As with a pattern, the match may begin at the cursor or before it, but */
      /*   must not go into text which was already put in                       */
      int  end = col + min(plen, slen);
      if (MatchLimit != ERR && end > MatchLimit)
        end = MatchLimit;
      match = strrndx(lin + end - 1, end, pat+plen-1, plen);
    }
    if (!match)
      return ERR;
    matchcol = match - lin;
    *endcol = matchcol + plen;
    return matchcol;
  }

#ifdef NEWGREP
  HasBackref = has_backref(pat);
  forget_tried();               /* that was another line */
#endif

  if (!dir && col >= 0 && !lin[col])     /* start with the end of the line */
  {
    clear_groups();
    if ((result = amatch(lin, col, pat, 0)) >= 0 &&
        (EolMatched || hEndingLine != hStartLine || col == 0))
    {
      *endcol = result;
      return(col);
    }
    hEndingLine = hStartLine;
    if (--col < 0)
      return(ERR);
  }

  for (delta = (dir) ? 1 : -1;  col >= 0 && lin[col];  col += delta)
  {
#ifdef NEWGREP
    hEndingLine = hStartLine;   /* a failed match may have changed it */
    clear_groups();
    if ((result = amatch(lin, col, pat, 0)) >= 0)
#else
    AltIndex = 0;
    while (Alternatives[AltIndex])
      if ((result = amatch(lin, col, Alternatives[AltIndex++], 0)) >= 0)
#endif
      {
        *endcol = result;
        return(col);
      }
  }

  hEndingLine = hStartLine;

#ifdef UNIX
  /* A pattern like 'x*$' also matches the empty text at the end of a line, */
  /*   one like '\nx' begins there and goes on in the next line, and any    */
  /*   which can match nothing matches that in an empty line                */
  if (dir && col >= 0)
  {
    clear_groups();
    if ((result = amatch(lin, col, pat, 0)) >= 0 &&
        (EolMatched || hEndingLine != hStartLine || col == 0))
    {
      *endcol = result;
      return(col);
    }
    hEndingLine = hStartLine;
  }
#endif

  if (!dir)
    return(ERR);

  /* A bug in the software tools implementation is the inability to */
  /* recognize the pattern '^$' (a line with nothing on it). Fix it!*/
  if (*pat == '$' && !pat[1])
    return(*endcol = col);
  if (col == 0 && *pat == '^' && *(pat+1) == '$')
    return(*endcol = 0);
  return(ERR);
}


#ifdef NEWGREP
/* What is left of the pattern behind the group which is being matched */
typedef struct rest
{
  char *pat;
  struct rest *next;
  struct repeat *repeat;        /* if not NULL, a '*' of a group goes on here */
} REST;

/* The positions where one more repetition of a group was tried. What follows  */
/*   is always the same, so that a position which has failed is not tried      */
/*   again; else some patterns would take for ever. If the pattern has a \1,   */
/*   it depends on the groups too.                                             */
typedef struct failed
{
  struct failed *next;
  GROUPS groups;
} FAILED;

typedef struct tried
{
  struct tried *next;
  char   *pat;                  /* the group */
  HANDLE hLine;
  int    size;                  /* of yes[] and failed[] */
  char   *yes;
  FAILED **failed;
} TRIED;

/* A '*' of a group */
typedef struct repeat
{
  char   *pat;                  /* the group */
  REST   *rest;                 /* what follows the '*' */
  HANDLE hLine;                 /* a repetition can't go to another line */
  int    start;                 /* where the present repetition began */
  TRIED  *tried;
} REPEAT;

#ifdef UNIX
#define MAXREPEAT  1000         /* more repetitions would need too much stack */
#else
#define MAXREPEAT  4
#endif

static int  repeat_group(), many_groups();
static      free_tried();
static TRIED *AllTried = NULL;  /* of groups which are not in another '*'    */
static int  InManyGroups = 0;
static int  RepeatDepth = 0;    /* how many there are now, of all the groups */

/* has_backref - is there a \1 in the pattern? */
static int has_backref(pat)
  char *pat;
{
  for (  ;  *pat;  pat += patsize(pat))
    if (*pat == BRACEREF ||
        *pat == '{' && has_backref(pat+GROUPHEAD) ||
        *pat == '|' && (has_backref(pat+ORHEAD) || has_backref(pat+GETLEN(pat+3))))
      return(YES);
  return(NO);
}

/* rmatch - matches lin from position i with pat, and then with the rest.   */
/*   Because the rest is known, another choice of an earlier '|' or '*' is  */
/*   tried if it does not match. Returns the column AFTER the match or ERR. */
static int rmatch(lin, i, pat, rest)
  char *lin, *pat;
  int  i;
  REST *rest;
{
  REST   here;
  HANDLE hStart;
  int    m;

  for (;;)
  {
    if (*pat == '\0')           /* the end of a group, or of the pattern */
    {
      if (!rest)
        return(i);
      if (rest->repeat)
        return(repeat_group(lin, i, rest->repeat));
      pat  = rest->pat;
      rest = rest->next;
      continue;
    }

    hStart = hEndingLine;

    if (*pat == '{')
    {
      here.pat  = pat + patsize(pat);
      here.next = rest;
      here.repeat = NULL;
      return(rmatch(lin, i, pat+GROUPHEAD, &here));
    }

    if (*pat == '|')
    {
      GROUPS groups;

      here.pat  = pat + patsize(pat);
      here.next = rest;
      here.repeat = NULL;
      save_groups(&groups);
      if ((m = rmatch(lin, i, pat+ORHEAD, &here)) >= 0)
        return(m);
      restore_groups(&groups);
      hEndingLine = hStart;
      return(rmatch(lin, i, pat+GETLEN(pat+3), &here));
    }

    if (*pat == CLOSURE)
      return(closure(lin, i, pat+1, rest));

    if ((i = omatch(lin, i, pat, 0)) < 0)
      return(ERR);
    pat += patsize(pat);
    if (hEndingLine != hStart)  /* we have gone to the next line */
    {
      MEM_DEREF_LINE(LINE *pLine, hEndingLine);
      MEM_DEREF(lin, pLine->text);
    }
  }
}

/* closure - matches as many as possible of the element at pat, and fewer */
/*   until the rest of the pattern matches too                            */
static int closure(lin, i, pat, rest)
  char *lin, *pat;
  int  i;
  REST *rest;
{
  HANDLE hStart = hEndingLine;
  int    m, k = i;
  GROUPS groups;
  char   *next = pat + patsize(pat);

  if (*pat == '{')
  {
    REPEAT r;
    REST   after, *q;
    TRIED  *t = NULL;
    int    shared = !HasBackref && !InManyGroups;

    /* If nothing around it is repeated, what was tried holds for the whole */
    /*   line, wherever the match begins                                    */
    for (q = rest;  q && shared;  q = q->next)
      if (q->repeat)
        shared = NO;
    if (shared)
      for (t = AllTried;  t && (t->pat != pat || t->hLine != hStart);  t = t->next)
        ;
    if (!t)
    {
      t = (TRIED *) emalloc(sizeof(TRIED));
      memset(t, '\0', sizeof(TRIED));
      t->pat   = pat;
      t->hLine = hStart;
      if (shared)
      {
        t->next  = AllTried;
        AllTried = t;
      }
    }

    after.pat    = next;
    after.next   = rest;
    after.repeat = NULL;
    r.pat   = pat;
    r.rest  = &after;
    r.hLine = hStart;
    r.start = ERR;
    r.tried = t;
    m = repeat_group(lin, i, &r);
    if (!shared)
      free_tried(t);
    return(m);
  }

  /* It has to get longer, or else we would never stop */
  while ((m = omatch(lin, k, pat, 0)) > k && hEndingLine == hStart)
    k = m;

  save_groups(&groups);
  for (;;)
  {
    hEndingLine = hStart;
    restore_groups(&groups);
    if ((m = rmatch(lin, k, next, rest)) >= 0 || k <= i)
      return(m);
    k--;
  }
}

/* free_tried - frees one or more tables */
static free_tried(t)
  TRIED *t;
{
  TRIED  *next;
  FAILED *f;
  int    n;

  for (  ;  t;  t = next)
  {
    next = t->next;
    if (t->failed)
    {
      for (n = 0;  n < t->size;  n++)
        while ((f = t->failed[n]) != NULL)
        {
          t->failed[n] = f->next;
          free(f);
        }
      free(t->failed);
    }
    if (t->yes)
      free(t->yes);
    free(t);
  }
}

static forget_tried()
{
  free_tried(AllTried);
  AllTried = NULL;
}

/* already_tried - was the group tried from position n before, with the same */
/*   groups if that matters? If not, it is noted.                            */
static int already_tried(t, n, groups)
  TRIED  *t;
  int    n;
  GROUPS *groups;
{
  FAILED *f;

  if (n >= t->size)
  {
    int  size = max(n + 1, t->size * 2 + 64);
    char *yes = emalloc(size);

    memset(yes, NO, size);
    if (t->yes)
    {
      memcpy(yes, t->yes, t->size);
      free(t->yes);
    }
    t->yes = yes;
    if (HasBackref)
    {
      FAILED **failed = (FAILED **) emalloc(size * sizeof(FAILED *));

      memset(failed, '\0', size * sizeof(FAILED *));
      if (t->failed)
      {
        memcpy(failed, t->failed, t->size * sizeof(FAILED *));
        free(t->failed);
      }
      t->failed = failed;
    }
    t->size = size;
  }

  if (!HasBackref)
  {
    if (t->yes[n])
      return(YES);
    t->yes[n] = YES;
    return(NO);
  }

  for (f = t->failed[n];  f;  f = f->next)
    if (!memcmp(f->groups.beg, groups->beg, sizeof(groups->beg)) &&
        !memcmp(f->groups.end, groups->end, sizeof(groups->end)) &&
        !memcmp(f->groups.begline, groups->begline, sizeof(groups->begline)) &&
        !memcmp(f->groups.endline, groups->endline, sizeof(groups->endline)))
      return(YES);
  f = (FAILED *) emalloc(sizeof(FAILED));
  f->groups = *groups;
  f->next = t->failed[n];
  t->failed[n] = f;
  return(NO);
}

/* repeat_group - matches one more repetition of a group and what follows, or */
/*   if that fails, only what follows. The end of the repetition leads here   */
/*   again, so all the ways in which it can match are tried.                  */
static int repeat_group(lin, i, r)
  char   *lin;
  int    i;
  REPEAT *r;
{
  REST   again;
  GROUPS groups;
  int    m, start = r->start;

  if (hEndingLine != r->hLine)
    return(ERR);
  if (i == start)               /* it matched, but empty text: that's enough */
    return(rmatch(lin, i, r->rest->pat, r->rest->next));

  save_groups(&groups);
  if (already_tried(r->tried, i, &groups))
    return(ERR);

  if (RepeatDepth >= MAXREPEAT)
    return(many_groups(lin, i, r));

  again.pat    = NULL;
  again.next   = NULL;
  again.repeat = r;
  r->start = i;
  RepeatDepth++;
  m = rmatch(lin, i, r->pat + GROUPHEAD, &again);
  RepeatDepth--;
  r->start = start;
  if (m >= 0)
    return(m);

  hEndingLine = r->hLine;
  restore_groups(&groups);
  return(rmatch(lin, i, r->rest->pat, r->rest->next));
}

/* many_groups - as repeat_group(), for the repetitions beyond MAXREPEAT. It */
/*   needs no stack for them, but takes each only as it matches first.       */
static int many_groups(lin, i, r)
  char   *lin;
  int    i;
  REPEAT *r;
{
  int    m, k = i, n = 0, size = 0;
  struct ends                   /* before each repetition: where it began, */
  {                             /*   and what had matched                  */
    int    k;
    GROUPS groups;
  } *ends = NULL;
  GROUPS groups;

  save_groups(&groups);
  for (;;)
  {
    /* It has to get longer, or else we would never stop */
    InManyGroups++;
    m = rmatch(lin, k, r->pat + GROUPHEAD, (REST *) NULL);
    InManyGroups--;
    if (m <= k || hEndingLine != r->hLine)
      break;
    if (n >= size)
    {
      struct ends *old = ends;
      ends = (struct ends *) emalloc((size = size * 2 + 8) * sizeof(*ends));
      if (old)
      {
        memcpy(ends, old, n * sizeof(*ends));
        free(old);
      }
    }
    ends[n].k = k;
    ends[n++].groups = groups;
    save_groups(&groups);
    k = m;
  }

  if (m == k && hEndingLine == r->hLine)
    save_groups(&groups);       /* it matched, but empty text */

  for (;;)
  {
    hEndingLine = r->hLine;
    restore_groups(&groups);
    if ((m = rmatch(lin, k, r->rest->pat, r->rest->next)) >= 0 || k <= i)
      break;
    k = ends[--n].k;
    groups = ends[n].groups;
  }

  if (ends)
    free(ends);
  return(m);
}

int pascal amatch(lin, i, pat, j)
  register char *lin, *pat;
  register int i, j;
{
  return(rmatch(lin, i, pat+j, (REST *) NULL));
}

#else /* !NEWGREP */

int pascal amatch(lin, i, pat, j)
  register char *lin, *pat;
  register int i, j;
{
  register int k, m;
  HANDLE hStartLine = hEndingLine;

  for ( ;  pat[j];  j += patsize(pat + j))
    if (pat[j] == '*')
    {
      HANDLE hLine = hEndingLine;

      j++;  k = i;
      /* Find the longest substring matched by the closure */
      /* (it has to get longer, or else we would never stop)      */
      while ((m = omatch(lin, k, pat, j)) > k)   k = m;
      hEndingLine = hLine;
      /* Call amatch() recursively on the right half of the pattern,    */
      /* decreasing the matched substring until the right half matches. */
      for (  ;  k >= i;  k--)
        if ((m = amatch(lin, k, pat, j + patsize(pat + j))) >= 0)
          return(m);
      return(ERR);

    }
    else if ((i = omatch(lin, i, pat, j)) < 0)
    {
      return(ERR);
    }
    else if (i == 0 && hEndingLine != hStartLine)
    {
      MEM_DEREF_LINE(LINE *pLine, hStartLine = hEndingLine);
      MEM_DEREF(lin, pLine->text);
    }

  return(i);        /* returns the column AFTER the match (0-based) */
}


#endif /* NEWGREP */


int pascal omatch(lin, i, pat, j)
  register char *lin, *pat;
  register int  i, j;
{
  register int  c, bump;
  int next_patc, patc;
  int cnt, start;

  bump = -1;
  patc = pat[j];

#ifdef NEWGREP
  c = lin[i];
#else
  if ((c = lin[i]) == '\0')
    /* An ending brace is passive, so we shouldn't quit on the EOL just yet! */
    if (patc != ENDBRACE)
      return (patc == '$') ? i : ERR;
#endif

  if (c == '\0' && patc == CHAR && pat[j+1] == '\n')
  {
    LINE *pLine;
    MEM_DEREF_LINE(pLine, hEndingLine);
    if (!pLine || !pLine->next)         /* there is no next line */
      return(ERR);
    hEndingLine = getnext(hEndingLine, 1);
    return 0;
  }


  if (case_ignored)
    c = toupper(c);
  next_patc = pat[j+1];

  switch (patc)
  {
    case CHAR : if (c == next_patc) bump = 1;  break;
    case '^'  : if (i != 0 || NoBol && hEndingLine == hNoBolLine)
                  return(ERR);
                BolMatched = YES;
                return(0);
#ifdef NEWGREP
    case '$'  : if (c != '\0')
                  return(ERR);
                EolMatched = YES;
                return(i);
    case '?'  : if (c) bump = 1;               break;
#else
    case '?'  : bump = 1;                      break;
#endif
    case '['  :
#ifdef NEWGREP
                if (c && pat[j + 1 + (c >> 3)] & bittable[c & 0x07])
                  bump = 1;
                else
                  bump = -1;
                break;
#else
                if (memchr(&pat[j+2],  c, pat[j+1]))  bump = 1;
                break;
    case NCCL : if (!memchr(&pat[j+2], c, pat[j+1]))  bump = 1;
                break;
#endif
    case STARTBRACE :
                braslist[next_patc] = i;
                brasline[next_patc] = hEndingLine;
                bump = 0;
                break;
    case ENDBRACE :
                braelist[next_patc] = i;
                braeline[next_patc] = hEndingLine;
                bump = 0;
                break;
    case BRACEREF :
                start = braslist[next_patc];
                cnt = braelist[next_patc] - start;
                if (cnt < 0 || brasline[next_patc] != braeline[next_patc])
                  break;
                {
                  char *group = lin;    /* it may be in an earlier line */
                  if (cnt > 0 && brasline[next_patc] != hEndingLine)
                  {
                    MEM_DEREF_LINE(LINE *pLine, brasline[next_patc]);
                    MEM_DEREF(group, pLine->text);
                  }
                  bump = (!(case_ignored ? strnicmp(lin+i, group+start, cnt)
                                         : strncmp(lin+i, group+start, cnt)))
                         ? cnt : -1;
                }
                break;
    case SETCURSOR:
                MatchedCursorPos = i;
                MatchedCursorLine = hEndingLine;
                bump = 0;
                break;



    default   : if (patc == c)  bump = 1;
                break;
  }
  if (bump < 0)
    return(ERR);
  if (bump > 0 && MatchLimit != ERR && i + bump > MatchLimit)
    return(ERR);
  return(i + bump);
}


int pascal patsize(pat)
  char *pat;
{
  register char c = *pat;

  if (c == CHAR)                return(2);
#ifdef NEWGREP
  if (c == '[')                 return(33);
  if (c == '{' || c == '|')     return(GETLEN(pat+1));
#else
  if (c == '[' || c == NCCL)    return(*(pat+1) + 2);
#endif
  if (strchr("^$?*", c))        return(1);
  if (c == STARTBRACE || c == ENDBRACE || c == BRACEREF)
    return(2);
  return (1);
}

pascal matchprint(pos, flag)
  int pos, flag;        /* pos is 0-based */
{
  register WINDOW *w = CurrBuffer->window;

  scr_col = linecol(currentline, (MatchedCursorPos != ERR) ? MatchedCursorPos:pos);
  if (w && w->win_visible)
  {
    (flag) ? print(currentline, scr_row - 1, CurrWindow) : refresh();
    CursorMsg_and_Restore();
  }
}


/* chg_case_flag - toggles the case-ignored flag */
pascal chg_case_flag()
{
  char buf[50];

  if (Is_Interpreting)
  {
    /* do_edfunc() pushed the numeric string param onto the input stack.   */
    /* We use getarg() to fetch the value of the parameter (0 or non-zero).*/
    getarg(buf, "", 50);
    case_ignored = (*buf != '0');
  }
  else
  {
    case_ignored = !case_ignored;
    sprintf(buf, "Ignore-case is %s", (case_ignored) ? "ON" : "OFF");
    err(buf);
  }
}


/**********************************************************************/
/*                  PATTERN MAKING ROUTINES                           */
/**********************************************************************/

/* getpat - reads a pattern into 'pat' */
int pascal getpat(pat)
  char *pat;          /* Buffer of the pattern in the internal format */
{
  char msg[MAXCHARS + 40];
  char oldpat[MAXCHARS];
  int  status;

  MatchedCursorPos = ERR;
  strcpy(oldpat, last_pattern);

  /* Prompt the user for the pattern to search for */
  sprintf(msg, "search for : %s%c", last_pattern, (case_ignored) ? '!' : ' ');
  search_prompt = YES;
  if (!(status = getarg(last_pattern, msg, -MAXCHARS)))
  {
    strcpy(last_pattern, oldpat);       /* it is still in Pattern */
    search_prompt = NO;
    return(ERR);
  }
  search_prompt = NO;

  /* An old pattern must be compiled again if the case flag has changed */
  if (status != GETARG_USEOLD || PatternCase != case_ignored)
  {
    char *s;
    if (case_prompt && status != GETARG_USEOLD)
      case_ignored = choice("ignore case? (y/n)");
    PatternCase = case_ignored;
    PatternGroups = 0;
    /* See if pattern has metacharacters. If not, we can do a fast match.*/
    for (s = last_pattern;  *s && !strchr("?+*^$[{|\\:\n", *s);  s++)  ;
    if (PatHasMetachars = (*s != '\0' || case_ignored != NO))
    {
#ifdef NEWGREP
      if (CompilePattern(last_pattern, Pattern) == NULL)
#else
      if ((ip = makpat(last_pattern, pat, MAXCHARS)) == ERR)
#endif
      {
        Pattern[0] = last_pattern[0] = '\0';
        PatHasMetachars = NO;
        err("illegal pattern");
        return(ERR);
      }
#ifdef NEWGREP
      PatternGroups = GroupsClosed;
#endif
    }
    else
      strcpy(pat, last_pattern);
    return((status == GETARG_USEOLD) ? AGAIN : NEWPAT);
  }
  return(AGAIN);          /* we're searching for old pattern */
} /* getpat */

#ifdef NEWGREP

/* CompilePattern - compiles the pattern src into dest[MAXPATTERN]. Returns */
/*   NULL if it is illegal or too long.                                     */
char *CompilePattern(char *src, char *dest)
{
  char *rc;

  memset(dest, '\0', MAXPATTERN);
  PatLimit = dest + MAXPATTERN - 64;
  GroupLevel = 0;
  NumGroups = GroupsClosed = OpenGroups = 0;
  if ((rc = (char *) CompileExpr(&src, dest)) == NULL)
    memset(dest, '\0', MAXPATTERN);
  return rc;
}

UCHAR *CompileExpr(startArg, pat)
  char **startArg, *pat;
{
  UCHAR *lastPat = pat;
  int   num = NumGroups, maxnum;
  int   closed = GroupsClosed, allclosed;

  if ((pat = CompileTerm(startArg, pat, MAXCHARS)) == NULL)
    return NULL;
  maxnum = NumGroups;
  allclosed = GroupsClosed;

  while (*startArg[0] == '|')
  {
    if (pat >= PatLimit)
      return NULL;
    *pat++ = '\0';                  /* close off the LHS of the OR */
    SlideRight(lastPat, pat-1, ORHEAD);   /* insert an OR node before the pat */
    pat += ORHEAD;
    lastPat[0] = '|';
    PUTLEN(lastPat+3, pat - lastPat);
    (*startArg)++;                  /* span the '|' */
    NumGroups = num;
    GroupsClosed = closed;
    if ((pat = CompileTerm(startArg, pat, MAXCHARS)) == NULL)
      return NULL;
    maxnum = max(maxnum, NumGroups);
    allclosed |= GroupsClosed;
    if (!*startArg[0] ||            /* if we ended the pattern here */
         *startArg[0] == '}')
      *pat++ = '\0';                /* close off the RHS */
    PUTLEN(lastPat+1, pat - lastPat);
  }
  NumGroups = maxnum;
  GroupsClosed = allclosed;
  return pat;
}


/* EndOfGroup - finds the '}' for the '{' at s, or returns NULL if it has none */
static char *EndOfGroup(s)
  char *s;
{
  int  depth = 0;

  for (  ;  *s;  s++)
    if (*s == '\\' && s[1])
      s++;
    else if (*s == '[')                 /* a brace in there is a character */
    {
      for (s++;  *s && *s != ']';  s++)
        if (*s == '\\' && s[1])
          s++;
      if (*s == '\0')
        break;
    }
    else if (*s == '{')
      depth++;
    else if (*s == '}' && --depth == 0)
      return s;
  return NULL;
}


/* CompileTerm - takes text from arg and transforms it into pattern in pat */
UCHAR *CompileTerm(startArg, pat, size)
  char **startArg, *pat;
  int  size;
{
  char *arg = *startArg;
  int  c;
  char *lastpp, *pps;
  int  outer = OpenGroups;      /* a group must end in the term it began in */
  char *s;


  for (  ;  *arg;  arg++)
  {
    pps = pat;
    if (pat >= PatLimit)
      goto err;
    switch (*arg)
    {
      case '?'  :
        *pat++ = ANY;
        break;

      case '^'  :
        *pat++ = BOL;
        break;

      case '$'  :
        if (arg[1] == '\0' || arg[1] == '}' && GroupLevel || arg[1] == '|')
          *pat++ = EOL;
        else               /* then '$' is a regular character */
          goto a;
        break;

      case '\\' :
        if ((c = *++arg) == '(')
        {
          if (NumGroups >= MAXBRACES)
             goto err;
          brace_start[OpenGroups] = pat;
          *pat++ = STARTBRACE;
          *pat++ = NumGroups;
          brace_stack[OpenGroups++] = NumGroups++;
        }
        else if (c == ')')
        {
          if (OpenGroups <= outer)
             goto err;
          *pat++ = ENDBRACE;
          *pat++ = c = brace_stack[--OpenGroups];
          GroupsClosed |= 1 << c;
          pps = brace_start[OpenGroups];    /* a '*' is for all of it */
        }
        else if (c >= '1' && c <= '9')
        {
          if (!(GroupsClosed & (1 << (c -= '1'))))
             goto err;
          *pat++ = BRACEREF;
          *pat++ = c;
        }
        else if (c == 'c')
        {
          *pat++ = SETCURSOR;
        }
        else
        {
          *pat++ = CHAR;
          if (c)
          {
            c = esc(c);
            *pat++ = case_ignored ? toupper(c) : c;
          }
          else
          {
            *pat++ = '\\';
            arg--;
          }
        }
        break;

      case '['  :
        pat = getccl(&arg, pat);
        if (*arg != ']')                /* there is no closing bracket */
          goto err;
        break;

      case '+'  :
      case '*'  : 
        if (arg == *startArg)
          goto a;
        c = *(pps = lastpp);
        if (pps == pat || c==BOL || c==EOL || c==CLOSURE)
          goto a;
        else
        {
          /* A \(...\) or a short name may have several elements. Put '{...}' */
          /*   around them, so that all are repeated and not only the first.  */
          if (pps + patsize(pps) != pat)
          {
            SlideRight(pps, pat-1, GROUPHEAD);
            pat += GROUPHEAD;
            *pat++ = '\0';
            pps[0] = '{';
            PUTLEN(pps+1, pat - pps);
          }
          *pat++ = 0;
          CHARinsert(pps, pat-1, 1);
          if (*arg == PLUS)
          {
            /* 1) shift the old pat (incl '*') rightwards
               2) copy the old pat (minus the '*') to old pos
               3) advance pat to point past new pattern
             */
            int n = pat-pps-1;  /* # of chars in old pat minus '*' */
            BYTE savec;
            if (pat + n >= PatLimit)
              goto err;
            /* Since memcpy does not copy overlapping areas right,
               we must save the char at position pat-1 (this is the
               last char of the pattern). We append this to the
               shifted pattern after the memcpy.
            */
            savec = pat[-1];
            memcpy(pat-1, pps, n+1);
            pat[n-1] = savec;
            memcpy(pps, pat, n);
            pat += n;
            pps += n;
          }
          *pps = CLOSURE;
        }
        break;

     case ALT   :
       if (arg == *startArg)
         goto a;
       *startArg = arg;
       OpenGroups = outer;
       return pat;

     case '{'  :
     {
       char *gotoLoc;

       /* Without a '}' it is text, and so is '{}', as both are common in C */
       if (arg[1] == '}')
       {
         *pat++ = CHAR;
         *pat++ = '{';
         pps = pat;
         arg++;
         goto a;
       }
       if (EndOfGroup(arg) == NULL)
         goto a;
       *pat++ = '{';
       gotoLoc = pat;
       pat += GROUPHEAD - 1;
       arg++;
       GroupLevel++;
       if ((pat = CompileExpr(&arg, pat)) == NULL)
         return NULL;
       GroupLevel--;
       if (*arg != '}' || pat >= PatLimit)
         goto err;
       *pat++ = '\0';
       PUTLEN(gotoLoc, pat - gotoLoc + 1);   /* # of bytes to jump */
       break;
     }

     case '}'  :
       if (GroupLevel == 0)           /* it closes nothing, so it is text */
         goto a;
       *startArg = arg;
       OpenGroups = outer;
       return pat;

    case PREDEF_ABBREV_CHAR :
      if (arg[1] == '\0')
        goto a;
      if ((s = GetPredefPattern(*++arg)) != NULL)
      {
        if ((pat = CompileTerm(&s, pat, MAXCHARS)) == NULL)
          goto err;
      }
      else
        goto a;
      break;

     default   :
a:     *pat++ = CHAR;
       *pat++ = case_ignored ? toupper(*arg) : *arg;
       break;
    } /*switch*/

    lastpp = pps;
  } /*for*/

  *pat = '\0';
  *startArg = arg;
  OpenGroups = outer;
  return pat;
err:
  return NULL;
}



/* getccl - takes care of character-class regular expressions ([...]) */
/* Internally, [A-C] is represented as "[ 3 CHAR A CHAR B CHAR C"     */
UCHAR *getccl(arg, pat)
  register UCHAR **arg, *pat;
{
  int  negate = NO;
  int  patchar;
  UCHAR *szArg, *start;

  szArg = ++(*arg);

  if (*szArg == '^') {             /* all chars outside of the class */
    szArg++;
    negate = YES;
  }
  *pat++ = '[';

  memset(pat, 0, 32);

  for (start = szArg;  (patchar = *szArg) && patchar != ']';  szArg++)
  {
    if (patchar == '\\' && !szArg[1])
      continue;
    if (patchar == '-')
      if (szArg == start || !*(szArg+1) || *(szArg+1) == ']')
        pat['-' >> 3] |= bittable['-' & 0x07];
      else
      {
        int c1, c2;
        c1 = *(szArg-1);
        c2 = (*++szArg == '\\' && szArg[1]) ? esc(*++szArg) : *szArg;
        for (  ;  c1 <= c2;  c1++)
          pat[c1 >> 3] |= bittable[c1 & 0x07];
      }
    else
    {
      if (patchar == '\\')
        patchar = esc(*++szArg);
      pat[patchar >> 3] |= bittable[patchar & 0x07];
    }
  }

  if (case_ignored)     /* the text is changed to capitals in omatch() */
  {
    int c;
    for (c = 'a';  c <= 'z';  c++)
      if (pat[c >> 3] & bittable[c & 0x07])
        pat[toupper(c) >> 3] |= bittable[toupper(c) & 0x07];
  }

  if (negate)
  {
    int i;
    for (i = 0;  i < 32;  i++)
      pat[i] ^= 0xFF;
	}

  *arg = szArg;
  return(pat+32);
}

char *GetPredefPattern(c)
{
  PREDEF_PATTERN *p;

  for (p = PreDefinedPatterns;  p->chAbbrev && p->chAbbrev != c;  p++)  ;
  return p->szPattern;
}


SlideRight(startpos, endpos, count)
  char *startpos, *endpos;  int count;
{
  register char *begin, *end;

  begin = endpos;
  end = begin + count;
  while (begin >= startpos)
    (*end--) = (*begin--);
}


#ifdef DEBUG
UCHAR *DumpPat(pat)
  char *pat;
{
  int  c;
  int  len;
  int  numgroups = 0;
  static int level = 0;

  while ((c = *pat++) || numgroups > 0)
  {
    printf("%2d) ", pat - Pattern - 1);
    switch (c)
    {
      case ANY :
      case BOL :
      case CLOSURE :
      case PLUS:
      case EOL :
        for (len = level;  len;  len--)
          printf("\t");
        printf("[%c]", c);
        break;

      case '[' :
      case NCCL:
        for (len = level;  len;  len--)
          printf("\t");
        printf("[%s ", (c == '[') ? "CCL" : "NCCL");
        for (len = 0;  len < 32;  len++)
          printf(" %02x", *pat++);
        printf("]");
        break;

      case STARTBRACE :
      case ENDBRACE   :
      case BRACEREF   :
        for (len = level;  len;  len--)
          printf("\t");
        printf("[%c (%d)]", (c == BRACEREF) ? '@' : c, *pat++);
        break;

      case CHAR :
        for (len = level;  len;  len--)
          printf("\t");
        printf("[CHAR %c]", *pat++);
        break;

      case '{' :
        for (len = level;  len;  len--)
          printf("\t");
        numgroups++;
        printf("[GROUP - GOTO .+%d]", GETLEN(pat));
        pat += GROUPHEAD - 1;
        level++;
        break;

      case '|' :
        for (len = level;  len;  len--)
          printf("\t");
        printf("[OR - true GOTO .+%d false GOTO .+%d]", GETLEN(pat), GETLEN(pat+2));
        pat += ORHEAD - 1;
        printf("\n");
        level++;
        pat = DumpPat(pat);
        pat = DumpPat(pat);
        level--;
        break;

      case 0   :
        level--;
        for (len = level;  len;  len--)
          printf("\t");
        printf("[ENDGROUP]");
        numgroups--;
        break;
    }
    printf("\n");
  }
  printf("\n");
  return pat;
}
#endif /* DEBUG */


#else  /* !NEWGREP */
/* makpat - takes text from arg and transforms it into pattern in pat */
int pascal makpat(arg, pat, size)
  register char *arg, *pat;
  int  size;
{
  int  c;
  char *lastpp, *pps;
  int  closed = 0;
  int  numbraces = 0;
  char *brstack = brace_stack;

  Alternatives[AltIndex = 0] = pat;

  for (ip = 0;  arg[ip];  ip++) {
    pps = pat;
    switch (arg[ip]) {
      case '?'  : *pat++ = ANY;
                  break;
      case '^'  : *pat++ = BOL;
                  break;
      case '$'  : if (arg[ip+1] == '\0')
                    *pat++ = EOL;
                  else               /* then '$' is a regular character */
                    goto a;
                  break;
      case '\\' :
                  if ((c = arg[++ip]) == '(')
                  {
                    if (numbraces >= MAXBRACES)
                       goto err;
                    *pat++ = STARTBRACE;
                    *pat++ = numbraces;
                    *brstack++ = numbraces++;
                  }
                  else if (c == ')')
                  {
                    if (brstack <= brace_stack)
                       goto err;
                    *pat++ = ENDBRACE;
                    *pat++ = *--brstack;
                    closed++;
                  }
                  else if (c >= '1' && c <= '9')
                  {
                    if ((c -= '1') >= closed)
                       goto err;
                    *pat++ = BRACEREF;
                    *pat++ = c;
                  }
                  else if (c == 'c')
                  {
                    *pat++ = SETCURSOR;
                  }
                  else
                  {
                    *pat++ = CHAR;
                    *pat++ = (c) ? esc(c) : '\\';
                    if (!c)  ip--;
                  }
                  break;
      case '['  : pat = getccl(arg, pat);
                  break;
      case '+'  :
      case '*'  : 
                  if (!ip)
                    goto a;
                  c = *(pps = lastpp);
                  if (pps == pat || c==BOL || c==EOL || c==CLOSURE)
                    goto a;
                  else
                  {
                    *pat++ = 0;
                    CHARinsert(pps, 1);
                    if (arg[ip] == PLUS)
                    {
                      /* 1) shift the old pat (incl '*') rightwards
                         2) copy the old pat (minus the '*') to old pos
                         3) advance pat to point past new pattern
                       */
                      int n = pat-pps-1;  /* # of chars in old pat minus '*' */
                      /* Since memcpy does not copy overlapping areas right,
                         we must save the char at position pat-1 (this is the
                         last char of the pattern). We append this to the
                         shifted pattern after the memcpy.
                      */
                      BYTE savec = pat[-1];
                      memcpy(pat-1, pps, n+1);
                      pat[n-1] = savec;
                      memcpy(pps, pat, n);
                      pat += n;
                      pps += n;

                    }
                    *pps = CLOSURE;
                  }
                  break;
     case ALT   :
                  if (ip == 0)
                    goto a;
                  if (AltIndex < MAXALTS)
                  {
                    *pat++ = '\0';
                    Alternatives[++AltIndex] = pat;
                  }
                  break;
      default   :
a:                *pat++ = CHAR;
                  *pat++ = case_ignored ? toupper(arg[ip]) : arg[ip];
                  break;
    } /*switch*/

    lastpp = pps;
  } /*for*/

  *pat = '\0';
  Alternatives[++AltIndex] = NULL;
  return(ip);
err:
  return(ERR);
}


/* getccl - takes care of character-class regular expressions ([...]) */
/* Internally, [A-C] is represented as "[ 3 CHAR A CHAR B CHAR C"     */
UCHAR *pascal getccl(arg, pat)
  register UCHAR *arg, *pat;
{
  char *start;

  if (arg[++ip] == '^') {             /* all chars outside of the class */
    ip++;                             /* move past the '^'              */
    *pat++ = NCCL;
  }
  else
    *pat++ = '[';
  start = pat;
  *pat++ = 0;

  ip += filset(arg + ip, pat);
  while (*pat) pat++;                 /* count the # of chars in the class */
  *start = pat - start - 1;           /* put the count after the CCL metach*/
  return(pat);
}


/* filset - processes a character class specification */
int pascal filset(lin, set)
  char *lin, *set;
{
  register char *pat;
  int  c1, c2;
  int  patchar;

  for (pat = lin;  (patchar = *pat) && patchar != ']';  pat++) {
    if (patchar == '-')
      if (pat == lin || !*(pat+1) || *(pat+1) == ']')
        *set++ = '-';      /* use '-' literally */
      else {               /* fill set with chars from c1 to c2 */
        c1 = *(set-1);
        c2 = (*++pat == '\\') ? esc(*++pat) : *pat;
        for (c1++;  c1 <= c2;  *set++ = c1++)  ;
      }
    else
      *set++ = (patchar == '\\') ? esc(*++pat) : patchar;
  }

  *set = '\0';
  return((int) (pat - lin));
}

#endif /* NEWGREP */


/**********************************************************************/
/*                  SUBSTITUTION ROUTINES                             */
/**********************************************************************/

int nNumReplaced = 0;
static int LastSubstEnd = ERR;  /* where the last approved change ended */


pascal SubstForward()
{
  substitute(1);
}

pascal SubstBackward()
{
  substitute(0);
}


/* groups_exist - checks that the pattern has each \1 to \9 in the new text */
static int groups_exist(sub)
  char *sub;
{
  char msg[50];

  for (  ;  *sub;  sub++)
    if (*sub == BRACEREF && !(*++sub & LITERAL) && !(PatternGroups & (1 << *sub)))
    {
      sprintf(msg, "the pattern has no group \\%d", *sub + 1);
      err(msg);
      return(NO);
    }
  return(YES);
}


/* substitute - driver for the <+SUBST> and <-SUBST> commands */
pascal substitute(dir)
  int  dir;        /* 1 for forwards, 0 for backwards search       */
{
  char sub[2*MAXCHARS + 40];    /* maksub() may double the length */
  int  approval = YES;   /* YES if the user wants to approve each change */
  WINDOW *w;
  int  save_showprompts = ShowPrompts;
  BOOLEAN bHasMetas;

  nNumReplaced = 0;

  /* Use sub temporarily to hold formatted message for getarg() */
  sprintf(sub, "replace it with : %s", last_replacement);

#ifdef NEWGREP
  if (getpat(Pattern) == ERR  ||
#else
  if (getpat(pat) == ERR  ||
#endif
                !getarg(last_replacement, sub, -MAXCHARS))
  {
    gen_int_return(0);
    return;
  }
    
  /* Create the internal representation of the replacement text */
  bHasMetas = maksub(last_replacement, sub);

  if (Is_Interpreting)  /* tricky code here */
  {
    char buf[5];
    /* do_edfunc() pushed the numeric string param onto the input stack.   */
    /* We use getarg() to fetch the value of the parameter (0 or non-zero).*/
    getarg(buf, "", 5);
    ShowPrompts = approval = (*buf != '0');
  }
  else
  {
    if (!groups_exist(sub))
      return;
    approval = choice("approve each change (y/n)");
  }

  if (Is_Interpreting && !groups_exist(sub))
  {
    ShowPrompts = save_showprompts;
    gen_int_return(0);
    return;
  }

#ifdef NEWGREP
  do_sub(dir, lineidx(currentline,scr_col), Pattern, sub, approval, bHasMetas);
#else
  do_sub(dir, lineidx(currentline,scr_col), pat, sub, approval, bHasMetas);
#endif

  /* Redraw the whole screen after a global substitution */
  w = CurrBuffer->window;
  if ((bApproveGlobal || !approval) && w && w->win_visible)
  {
    set_image_bad(w, w->top_corner.row, w->bot_corner.row);
    refresh();
  }
  ShowPrompts = save_showprompts;
  Show_All_Status_Lines();
  gen_int_return(nNumReplaced);
}


#ifdef VM
/* SplitLines - the new text may have line ends in it. When all is replaced */
/*   in line number *plnum, it is split there. Returns the last of its parts */
/*   and sets *plnum to the number of that. The undo needs no record, as it  */
/*   counts a line end like any other character of the new text.             */
static HANDLE SplitLines(hLine, plnum)
  HANDLE hLine;
  LINENUMBER *plnum;
{
  HANDLE hNew;
  LINE   *pLine;
  char   *text, *nl;
  int    len, idx = 0;          /* idx is where the cursor is in the text */

  if (currentline == hLine)
    idx = lineidx(currentline, scr_col);

  for (;;)
  {
    MEM_DEREF_LINE(pLine, hLine);
    MEM_DEREF(text, pLine->text);
    if ((nl = strchr(text, '\n')) == NULL)
      return hLine;

    len = strlen(nl + 1);
    hNew = inject(init_line(len + 1), hLine, CurrBuffer);
    if (len)
      BufPuts(hNew, 1, nl + 1, NO);
    memset(nl, '\0', len + 1);
    pLine->numchars = nl - text;
    MakePageDirty(hLine);
    MakePageDirty(pLine->text);

    lastlnum++;
    if (hLine == lastline)
    {
      lastline = hNew;
      if (WIN_SHOWS_BUFFER())
        CurrWindow->bottom = lastline;
    }

    if (currentline == hLine)           /* the cursor stays at its text */
    {
      if (idx > (int) pLine->numchars)
      {
        idx -= pLine->numchars + 1;
        currentline = hNew;
        currlinenum++;
        scr_col = linecol(hNew, idx);
      }
    }
    else if (currlinenum > *plnum)
      currlinenum++;

    hLine = hNew;
    ++*plnum;
  }
}

/* SubstPlace - gives the line number and the column which character 'idx'  */
/*   will have when SplitLines() has split the text                         */
static COLNUMBER SubstPlace(hLine, idx, plnum)
  HANDLE hLine;
  int    idx;
  LINENUMBER *plnum;
{
  LINE *pLine;
  char *text, *s, *start;
  COLNUMBER col = 1;

  MEM_DEREF_LINE(pLine, hLine);
  MEM_DEREF(text, pLine->text);
  for (s = start = text;  s < text + idx;  s++)
    if (*s == '\n')
    {
      start = s + 1;
      ++*plnum;
    }
  if (start == text)
    return linecol(hLine, idx);
  for (s = start;  s < text + idx;  s++)
    col = (*s == '\t' && UseRealTabs) ? jap_ntabstop(col) : col + 1;
  return col;
}
#endif

#ifdef VM
static HANDLE SubstLine = (HANDLE) NULL;    /* the line which do_sub() is in */
static LINENUMBER SubstLineNum;
#endif

/* SubstReset - ends a replacement. Also called when it is left by a longjmp, */
/*   maybe at a question. Searches have no limit then, and the line may still */
/*   have line ends in it.                                                    */
pascal SubstReset()
{
#ifdef VM
  HANDLE hLine = SubstLine;
  LINENUMBER oldlastlnum = lastlnum;
  WINDOW *w;

  SubstLine = (HANDLE) NULL;
  if (hLine)
  {
    SplitLines(hLine, &SubstLineNum);
    w = CurrBuffer->window;
    if (lastlnum != oldlastlnum && w && w->win_visible)
      set_image_bad(w, w->top_corner.row, w->bot_corner.row);
  }
#endif
  LastSubstEnd = MatchLimit = ERR;
}

/* do_sub - the driver for the substitution procedure */
pascal do_sub(dir, pos, pat, sub, approval, bHasMetas)
  char *pat, *sub;
  int  approval, dir, pos;
  BOOLEAN bHasMetas;
{
  LINE *p;
  LINENUMBER  savecln = currlinenum;
  int  delta = (dir) ? 1 : -1;
  char *pText;
  WINDOW *w;
  LINENUMBER  oldlastlnum = lastlnum;

#ifdef VM
  HANDLE hLine;
  MEM_DEREF_LINE(p, hLine = currentline);
#else
  p = currentline;
#endif /* VM */

  message(SearchingMsg, YES);   /* Let the user know what we're doing */
  bApproveGlobal = FALSE;

  UndoGoto(CurrBuffer, currlinenum, linecol(currentline, pos));

  LastSubstEnd = MatchLimit = ERR;

  for (;;)
  {
    /* Try and search-and-substitute on line P starting at index POS.*/
    /* If the search was successful, then the return value is the    */
    /*  index AFTER the match (if dir is FORWARD), or the starting   */
    /*  index (if the direction was BACKWARDS).                      */
#ifdef VM
    SubstLine    = hLine;
    SubstLineNum = savecln;
    pos = sublin(hLine, p, pos, pat, sub, bHasMetas, approval, savecln, dir);
    if (pos < 0)                /* this line is done */
    {
      LINENUMBER ln = savecln;
      HANDLE     h  = SplitLines(hLine, &ln);
      SubstLine = (HANDLE) NULL;
      if (dir)
      {
        hLine   = h;            /* go on behind the new lines */
        savecln = ln;
      }
      MEM_DEREF_LINE(p, hLine);
    }
#else
    pos = sublin(p, pos, pat, sub, new, 512, approval, savecln, dir);
#endif /* VM */

    /* See if the user switched to global approve */
    if (bApproveGlobal)
      approval = FALSE;

    if (pos >= 0)           /* a substitution was made */
    {
      if (approval)     /* if the user wants to approve each subst, show the */
      {                 /* matched text and prompt the user for an action    */
#ifdef VM
        MakePageDirty(currentline = hLine);
#else
        currentline = p;
#endif /* VM */
        currlinenum = savecln;
        matchprint(pos, YES);
        message(SearchingMsg, YES);
      }
      CurrBuffer->buf_modified = YES;
      LastSubstEnd = (dir) ? pos : ERR;
      if (!dir)
        MatchLimit = pos;       /* the new text must not be changed again   */
      if (!dir)  pos--; /* if subbing backwards, move back a column */
      else if (PatHasMetachars && pat[0] == '$' && !pat[1])
        pos = ERR;      /* there is only one end on each line       */
#ifdef UNIX
      else if (PatHasMetachars && EolMatched && pos >= (int) p->numchars)
        pos = ERR;
#endif
    }

    /* If user wants to stop or if there are no more lines left, quit */
#ifdef VM
    else if (pos == STOP_SUB || (hLine = (dir) ? p->next : p->prev) == NULL)
#else
    else if (pos == STOP_SUB || (p = (dir) ? p->next : p->prev) == NULL)
#endif /* VM */
      break;

    else    /* subbed is NO and more lines to search. */
    {
      savecln += delta;
#ifdef VM
      MEM_DEREF_LINE(p, hLine);
#endif /* VM */
      pos = (dir) ? 0 : p->numchars;    /* backwards the end comes first */
      LastSubstEnd = MatchLimit = ERR;
    }
  } /* for (;;) */

  SubstReset();

  w = CurrBuffer->window;
  if (lastlnum != oldlastlnum && w && w->win_visible)
  {
    set_image_bad(w, w->top_corner.row, w->bot_corner.row);
    refresh();
  }

  RESTORE_CURSOR;
  if (!approval)                    /* Global sub leaves the cursor alone,  */
  {                                 /*   and so does a \c in the pattern    */
    MatchedCursorPos = ERR;
    matchprint(lineidx(currentline, scr_col), NO);
  }
}



#ifdef UNIX
static char *SubstBuf = NULL;   /* the text to put in place of the match */
static int  SubstSize = 0;

/* AddSubst - appends n characters to the 'len' ones in SubstBuf */
static int AddSubst(len, s, n)
  int  len, n;
  char *s;
{
  if (n < 0)
    n = 0;
  if (len + n + 1 > SubstSize)
  {
    char *newbuf = emalloc(SubstSize = (len + n) * 2 + 256);
    if (SubstBuf)
    {
      memcpy(newbuf, SubstBuf, len);
      free(SubstBuf);
    }
    SubstBuf = newbuf;
  }
  memcpy(SubstBuf + len, s, n);
  SubstBuf[len + n] = '\0';
  return len + n;
}
#endif

#define MAXSUBSTLEN  512

#ifdef VM
int pascal sublin(hLine, p, col, pat, sub, bSubstHasMetas, approval, lnum, dir)
  HANDLE hLine;
#else
int pascal sublin(p, col, pat, sub, newtext, maxnew, approval, lnum, dir)
#endif /* VM */
  /* p - the text we're trying to match                 */
  /* newtext - contains the new text after the substitution */
  LINE *p;
  char   *pat, *sub;
  int    approval, col;
  LINENUMBER lnum;
  int    dir;
  BOOLEAN   bSubstHasMetas;
{
  /* endcol - points to the next character after the matched text  */
  COLNUMBER lastendcol, endcol;
  BOOLEAN bDidSub;
  int  c, iSubstLen, oldlen, matchwidth;
  extern char HookBusy[];
  char idle_busy;
  BOOLEAN was_empty;
  COLNUMBER scrcol;     /* undo wants screen columns, not positions */
  LINENUMBER sublnum;
  char *subchr;
#ifndef UNIX
  char szSubstText[MAXSUBSTLEN+1];
#endif
  char *pSubstText;

  MEM_DEREF(char *lin, p->text);

  if (col < 0)          /* guard against a negative starting position */
    return ERR;

  /* An empty match right after the last change must not be changed again */
  lastendcol = LastSubstEnd;
  bDidSub = FALSE;

  if (!bSubstHasMetas)
  {
    pSubstText = sub;
    iSubstLen = strlen(sub);
  }

  /*
     Search the line LIN starting at COL for a match. If we get a match,
     then COL will be the 0-based index of the match and ENDCOL will be
     the 0-based index of the character *after* the match.
  */
  while ((hEndingLine = hNoBolLine = hLine,
          NoBol = (dir && lastendcol == 0),
          col = match_one_line(lin, col, &endcol, pat, dir)) >= 0)
  {
    NoBol = NO;
    was_empty = (endcol == col);

    /* We can't replace text which goes over the end of a line */
    if (hEndingLine != hLine)
    {
      col += (dir) ? 1 : -1;
      if (col < 0 || col >= p->numchars)
        break;
      continue;
    }

#ifdef DOS
    /* If user hit a key during the subst routine, halt & ask user to exit */
    if (kb() && choice("Stop substututing? (y/n)"))
      return(STOP_SUB);
#endif
      
    if (lastendcol != endcol) /* replace matched text */
    {
      if (approval)          /* The user wants to approve each change */
      {
#ifdef VM
        currentline = hLine;
#else
        currentline = p;     /* Set currentline to matched line */
#endif /* VM */
        currlinenum = lnum;
        scr_col = linecol(currentline,col); /* and scr_col to matched column */
        matchprint(col, NO); /* col is 0-based */
/*      if (ShowPrompts) */
        {
          message("substitute this? (y/n/q/g)", YES);
          OnStatusLine++;
          /* The idle hook must not change the text which we are in. If we */
          /* are left by an error, InterpReset() lets it run again.        */
          idle_busy = HookBusy[EVENT_IDLE];
          HookBusy[EVENT_IDLE] = YES;
          c = raw_ngetc();   /* NOTE - don't combine with tolower() below */
          HookBusy[EVENT_IDLE] = idle_busy;
          OnStatusLine--;
          if ((c = tolower(c)) == 'q')
            return(STOP_SUB);
          if (c == 'g')      /* change method of prompting to "global" */
          {
            approval = FALSE;
            bApproveGlobal = TRUE;
          }
          else if (c != 'y') /* we don't want to substitute this occurence */
          {
            if (!dir && !PatHasMetachars)
              MatchLimit = col;         /* nor any text which is in it */
            goto a;
          }
        }
      } /* if (approval) */

      /* Now perform the substitution */
      bDidSub = TRUE;
      if (lastendcol == -1)  lastendcol = 0;

#ifdef UNIX
      if (bSubstHasMetas)
      {
        iSubstLen = AddSubst(0, "", 0);
        for (subchr = sub;  *subchr;  subchr++)
          if (*subchr == DITTO)
            iSubstLen = AddSubst(iSubstLen, lin + col, (int) (endcol - col));
          else if (*subchr == BRACEREF)
          {
            c = *++subchr;
            if (c & LITERAL)
            {
              char lit = c & ~LITERAL;
              iSubstLen = AddSubst(iSubstLen, &lit, 1);
            }
            else
              iSubstLen = AddSubst(iSubstLen, lin + braslist[c],
                                              braelist[c] - braslist[c]);
          }
          else
            iSubstLen = AddSubst(iSubstLen, subchr, 1);
        pSubstText = SubstBuf;
      }
#else
      if (bSubstHasMetas)
      {
        iSubstLen = 0;

        for (pSubstText = szSubstText, subchr = sub;  (c = *subchr);  subchr++)
        {
          int n;

          if (c == DITTO)
          {
            strncpy(pSubstText+iSubstLen, lin+col, 
                              n = min(endcol - col, MAXSUBSTLEN - iSubstLen));
            iSubstLen += n;
          }
          else if (c == BRACEREF && (subchr[1] & LITERAL))
            pSubstText[iSubstLen++] = *++subchr & ~LITERAL;
          else if (c == BRACEREF)         /* take care of \1, \2, etc */
          {
            char *beg, *end;
            beg = lin + braslist[*++subchr];
            end = lin + braelist[*subchr];
            strncpy(pSubstText+iSubstLen, beg,
                              n = min(end - beg, MAXSUBSTLEN - iSubstLen));
            iSubstLen += n;
          }
          else
            pSubstText[iSubstLen++] = c;
        }
        pSubstText[iSubstLen] = '\0';
      } /* end if bSubstHasMetas */
#endif

      /*
        We are ready to insert the substitute text (pointed to by pSubstText)
        into the current line (pointed to by p). We first must determine if
        we have to extend the memory allocated for the line's text buffer.
        We do this only if the length of the replacement text is greater
        than the length of the text being removed.
      */
      oldlen = p->numchars;
      matchwidth = endcol - col;
      if (iSubstLen > matchwidth)
      {
        text_extend(p, iSubstLen - matchwidth);
        MEM_DEREF(lin, p->text);  /* p->text may have been realloc()ed */
      }

      sublnum = lnum;
      scrcol = SubstPlace(hLine, col, &sublnum);
      UndoDelete(CurrBuffer, sublnum, scrcol, lin+col, matchwidth);
      nNumReplaced++;

      /* Delete the matched text */
      shift_left(lin+col, matchwidth, 0);
      /* Insert the new text */
      if (iSubstLen)
      {
        UndoInsert(CurrBuffer, sublnum, scrcol, NULL, iSubstLen, YES);
        byteins(lin + col, iSubstLen);
        memcpy(lin + col, pSubstText, iSubstLen);
        if (memchr(pSubstText, '\t', iSubstLen))
          SET_LINE_HAS_TABS(p);
      }
      /* Update the numchars field for line 'p' */
      p->numchars = strlen(lin);
      /* Get rid of  the old chars past the terminator */
      if (p->numchars < oldlen)
        memset(lin + p->numchars, '\0', oldlen - p->numchars);
      CurrBuffer->buf_modified = YES;

      if (approval || !dir)            /* If user wants to approve, then   */
      {                                /* return after the first substitue.*/
        return (dir) ? col + iSubstLen : col;
      }

      /* Record the 0-based index of the new position to start at */
      lastendcol = endcol = col + iSubstLen;
    } /* endif (lastendcol != endcol) */
    else        /* pass over this empty match, and one at the next character */
      lastendcol = endcol + 1;
a:
    if (!dir)           /* the text before this match comes next */
    {
      if (--col < 0)
        break;
      continue;
    }
    /* Figure out the column to start the next match at */
    /* col is the position AFTER the match. If nothing was there and nothing */
    /* was put in, go on, but text which was deleted may have more behind it. */
    col = endcol + (was_empty && endcol == col);
    if (col < 0 || col >= p->numchars) break;
  } /* while */
  NoBol = NO;

  /* 
     We get here when we have performed all the substitutions on this line.
     We only get here if the subst direction was FORWARDS.
  */
#ifdef VM
  if (bDidSub)             /* If we did a global sub & we did a substitution */
    MakePageDirty(p->text);
#endif

  /*
    If we did a global sub, return ERR so that do_sub() will go on to the
    next line.
  */
  return (bDidSub && approval) ? lastendcol : ERR;
}


/* maksub - constructs the internal representation of a substitution string.*/
/*          Returns YES if the pattern has metachars in it.                 */
int pascal maksub(arg, sub)
  char *arg, *sub;
{
  register int c;                        /* use this to reduce code size */
  BOOLEAN bHasMetas = FALSE;

  for ( ;  (c = *arg);  arg++)
  {
    if (c == '&')                        /* DITTO ('&') character */
    {
      *sub++ = DITTO;
      bHasMetas = TRUE;
      continue;
    }
    else if (c == '\\' && *(arg+1))      /* escaped character     */
    {
      if ((c = *++arg))
        if (c >= '1' && c <= '9')
        {
          *sub++ = BRACEREF;
          *sub++ = c - '1';
          bHasMetas = TRUE;
          continue;
        }
        else           /* regular escape character */
          c = esc(c);
      else             /* '\\' was the last char in the sub string */
        arg--;
    }
    if (c == DITTO || c == BRACEREF)     /* these codes are ordinary text */
    {
      *sub++ = BRACEREF;
      c |= LITERAL;
      bHasMetas = TRUE;
    }
    *sub++ = c;
  }
  *sub = '\0';

  return bHasMetas;
}

