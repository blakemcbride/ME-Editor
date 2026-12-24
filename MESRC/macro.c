/*******************************************************/
/* macro.c - the keystroke macro routines              */
/*                                                     */
/* (C) Copyright 1986  Marc Adler  All Rights Reserved */
/*                                                     */
/*******************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"
#include "keys.h"

static int  MAXCSP;        /* limit for csp */
static int  csp;           /* index into capture_buf */
char *capture_buf = NULL;  /* holds captured keystrokes */

/* The commands which the captured keys did. The keys tell nothing by themselves */
/*   when the recording is written out as a macro: some of them were answers,    */
/*   and the same key can do something else then.                                */
typedef struct
{
  int  kind;               /* REC_TEXT and so on                             */
  char *name;              /* of the command or the macro                    */
  int  code;               /* key code of the command, or the key which was  */
                           /*   typed                                        */
  int  count;              /* the repeat count                               */
  int  start, answers;     /* where its keys and its answers begin in        */
                           /*   capture_buf. They end where the next begins  */
  char insmode;            /* the insert mode                                */
  char ignore;             /* case_ignored                                   */
} RECORDED;

static RECORDED *Recorded = NULL;
static int NumRecorded = 0, MaxRecorded = 0;
static int ReplayDepth = 0;


/* RecordCommand - notes what the last key does, which is about to be done */
pascal RecordCommand(kind, name, code, nkeys)
  int  kind, code;
  char *name;
  int  nkeys;              /* how many keys were typed for it */
{
  extern char KeyIsMacros, case_ignored;
  RECORDED *r;

  /* A macro which puts back keys, or a recording, will do so again */
  if (!CAPTURING || KeyIsMacros || ReplayDepth > 0)
    return;

  if (NumRecorded >= MaxRecorded)
  {
    RECORDED *old = Recorded;
    MaxRecorded = MaxRecorded * 2 + 64;
    Recorded = (RECORDED *) emalloc(MaxRecorded * sizeof(RECORDED));
    if (old)
    {
      memcpy(Recorded, old, NumRecorded * sizeof(RECORDED));
      free((char *) old);
    }
  }
  r = &Recorded[NumRecorded++];
  r->kind    = kind;
  r->name    = strsave(name);
  r->code    = code;
  r->count   = GlobalCount;
  r->answers = csp + 1;
  r->start   = max(csp + 1 - nkeys, 0);
  r->insmode = insmode;
  r->ignore  = case_ignored;
}

/* Unrecord - forgets the commands from number n on. A macro may end a recording */
/*   in which there is nothing yet, and n is -1 then.                           */
static Unrecord(n)
  int  n;
{
  while (NumRecorded > max(n, 0))
    free(Recorded[--NumRecorded].name);
}


/* ins_macro - puts a macro definition in text */
pascal play_macro()
{
  int  c;
  int  count;

  if (CAPTURING)
  {
    if (csp >= 0)
      csp--;
    Unrecord(NumRecorded - 1);
    err("Can't replay keystrokes while recording");
    return 0;
  }
   
  if (!KeybdMacroExists())
    return 0;

  count = GlobalCount;
  GlobalCount = 1;      /* We'll call CommandDispatch() recursively, so */
                        /* we need to reset the GlobalCount before that.*/
  while (count--)
    ReplayMacro(capture_buf);
}

#define MAXREPLAY  200         /* recorded keys may call others this deep */

static int ReplayBase;          /* what was put back before the outermost one */

/* ReplayReset - drops the rest of the recorded keys after an error */
pascal ReplayReset()
{
  extern int bp;

  if (ReplayDepth > 0 && bp > ReplayBase)
    bp = ReplayBase;
  ReplayDepth = 0;
}

pascal ReplayMacro(buf)
  char *buf;
{
  unsigned c;
  extern int bp;

  if (buf)
  {
    if (ReplayDepth >= MAXREPLAY)
      execerror("Recorded keys are nested too deep");
    if (ReplayDepth++ == 0)
      ReplayBase = bp;
    nungetc(0);
    nungets(buf);
    while ((c = ngetc()) != 0)
    {
      nungetc(c);
      CommandDispatch();
      fix_cursor();
    }
    ReplayDepth--;
  }
}

/* init_capture - allocs space for the capture buf, & sets CAPTURING on */
pascal define_macro()
{
  if (CAPTURING)
  {
    capture(0);
    Unrecord(NumRecorded - 1);          /* the command which ends it */
    err("Keystrokes captured");
  }
  else
  {
    CAPTURING = YES;
    if (capture_buf == NULL)
      capture_buf = emalloc((MAXCSP = MAXCHARS) + 1);
    csp = -1;
    Unrecord(0);
/*  err("capturing - type <DEF MACRO> again to end capture"); */
  }
}

/* capture - saves keystroke c - allocates space for capture buffer */
pascal capture(c)
  int  c;
{
  /* if almost overflow on buffer, allocate another one & copy old contents */
  /* We might use realloc() if it's ever fixed */
  if (csp + 1 >= MAXCSP)
    capture_buf = RE_ALLOC(capture_buf, &MAXCSP, sizeof(char));
  capture_buf[++csp] = c;

  /* we sent a '\0' to end a capture sequence, so save capturebuf in symtab */
  if (c == '\0') {
    CAPTURING = NO;
    /* since <DEF MACRO> was the last thing captured, we should delete it */
    if (--csp >= 0)
      capture_buf[csp] = '\0';
  }
}


/* How the answers which a command asks for become the arguments of its function. */
/*   s = a line of text, S = lines until an empty one, l = a letter,              */
/*   a = yes or no, as 1 or 0, x = the function does not ask what comes then.     */
/*   All the others read their answers as keys, also in a macro.                  */
static struct { char *name, *args; } ArgTable[] =
{
  "bookmark",        "l",
  "capture_dos",     "s",
  "change_filename", "s",
  "chg_picknum",     "l",
  "domacro",         "s",
  "fsearch",         "s",
  "fsubst",          "ssa",
  "gen_macro",       "ss",
  "goline",          "s",
  "open_vertical",   "s",
  "open_window",     "s",
  "options",         "S",
  "os_command",      "sx",
  "readfile",        "s",
  "right_margin",    "s",
  "rsearch",         "s",
  "rsubst",          "ssa",
  "set_tabs",        "s",
  "writefile",       "sx",
  "writepick",       "sx",
  NULL,              NULL
};

/* These are not known to the macro compiler as functions, or as another one */
static char *NoFunction[] =
{
  "assign_key", "escape", "inschar", "mouse_left", "mouse_middle", "mouse_right",
  "name_to_key", "new_undo", "show_dos_screen", NULL
};

#define MAXPIECE  60       /* the compiler does not take very long strings */

/* write_char - writes a character as it must be within quotes */
static write_char(f, c)
  FILE *f;
  int  c;
{
  c &= 0xFF;
  if (c == '\r')
    fprintf(f, "\\r");
  else if (c == '\t')
    fprintf(f, "\\t");
  else if (c == '"' || c == '\\' || c == '\'')
    fprintf(f, "\\%c", c);
  else if (c < ' ' || c == 127)
    fprintf(f, "\\0%03d", c);
  else
    putc(c, f);
}

/* write_text - writes the n characters at s as text which was typed. In       */
/*   overstrike mode insert() would not do the same. Returns how many commands */
/*   it has written.                                                           */
static int write_text(f, n)
  FILE *f;
  int  n;                  /* the number of the first command */
{
  int  first = n, len = 0, i, c;
  char mode = Recorded[n].insmode;
  RECORDED *r;

  for (  ;  n < NumRecorded;  n++)
  {
    r = &Recorded[n];
    c = r->code;
    if (r->kind == REC_CMD && !strcmp(r->name, "quote") &&
        capture_buf[r->answers])
      c = capture_buf[r->answers];
    else if (r->kind != REC_TEXT)
      break;
    if (r->insmode != mode)
      break;
    for (i = 0;  i < r->count;  i++)
    {
      if (len == 0)
        fprintf(f, "  %s(\"", (mode) ? "insert" : "fast_insert");
      write_char(f, c);
      if (++len == MAXPIECE)
      {
        fprintf(f, "\");\n");
        len = 0;
      }
    }
  }
  if (len)
    fprintf(f, "\");\n");
  return n - first;
}

/* find_args - looks how the answers from s to e fit to the table entry 'args', */
/*   and writes them if f is not NULL. Returns where they end, or NULL if there */
/*   are other keys among them, such as Esc or those which move in the line.    */
static char *find_args(f, args, s, e)
  FILE *f;
  char *args, *s, *e;
{
  char *sep = "", *line = emalloc((int) (e - s) + 1);
  int  c, i, len;

  for (  ;  *args;  args++)
  {
    if (*args == 'x')
    {
      s = e;
      break;
    }
    if (s >= e)
      goto bad;
    if (*args == 'a')
    {
      if (f)               /* Enter repeats an older answer, so better ask */
        fprintf(f, "%s%d", sep, (*s == 'y' || *s == 'Y' || *s == '\r'));
      s++;
    }
    else if (*args == 'l')
    {
      if ((c = *s++ & 0xFF) != '\r' && (c < ' ' || c >= 127))
        goto bad;
      if (f)
        fprintf(f, (c == '\r') ? "%s\"\"" : "%s\"%c\"", sep, c);
    }
    else
    {
      for (len = 0;  s < e && *s != '\r';  s++)
      {
        c = *s & 0xFF;
        if (c == BACKSPACE)
          len = max(len - 1, 0);
        else if (c < ' ' || c >= 127)
          goto bad;
        else
          line[len++] = c;
      }
      if (s >= e)
        goto bad;
      if (f)
      {
        fprintf(f, "%s\"", sep);
        for (i = 0;  i < len;  i++)
          write_char(f, line[i]);
        putc('"', f);
      }
      if (*args == 'S' && len > 0)
        args--;            /* there is another one */
      s++;
    }
    sep = ", ";
  }
  free(line);
  return s;

bad:
  free(line);
  return NULL;
}

/* write_keys - writes calls which put the keys from s to e back, so that the */
/*   next command reads them. The last call is for the first key.             */
static write_keys(f, s, e)
  FILE *f;
  char *s, *e;
{
  int  c;

  while (--e >= s)
    if ((c = *e & 0xFF) > ' ' && c < 127)
    {
      fprintf(f, "  ungetc('");
      write_char(f, c);
      fprintf(f, "');\n");
    }
    else
      fprintf(f, "  ungetc(%d);\n", c);
}

/* write_command - writes the command r, whose answers are at s to e */
static write_command(f, r, s, e)
  FILE *f;
  RECORDED *r;
  char *s, *e;
{
  int  i;
  char *args = NULL, *rest, *t;

  if (r->kind == REC_CMD)
  {
    if (!strcmp(r->name, "escape"))     /* only the count, which we have */
      return;
    for (i = 0;  ArgTable[i].name && strcmp(ArgTable[i].name, r->name);  i++)  ;
    args = ArgTable[i].args;
  }

  rest = (args) ? find_args(NULL, args, s, e) : NULL;
  if (rest)
    write_keys(f, rest, e);
  else if (args && strchr(args, 'a'))
  {
    /* The answer behind the two lines is a number in a macro */
    for (i = 0, t = s;  t < e && i < 2;  t++)
      if (*t == '\r')
        i++;
    if (i == 2 && t < e)
    {
      write_keys(f, t + 1, e);
      fprintf(f, "  ungetc(13);\n  ungetc('%d');\n",
              (*t == 'y' || *t == 'Y' || *t == '\r'));
      e = t;
    }
    write_keys(f, s, e);
  }
  else
    write_keys(f, s, e);

  if (r->count != 1)
    fprintf(f, "  setcount(%d);\n", r->count);

  if (r->kind == REC_MACRO)
    fprintf(f, "  %s();\n", r->name);
  else if (r->kind == REC_KEYS)
    fprintf(f, "  /* a recording is on key %d, which can't be written here */\n",
            r->code);
  else if (r->kind == REC_NONE)
    fprintf(f, "  /* FOUND BAD KEY <%d> */\n", r->code);
  else if (!strcmp(r->name, "ignore_case"))
    fprintf(f, "  ignore_case(%d);\n", !r->ignore);
  else
  {
    for (i = 0;  NoFunction[i] && strcmp(NoFunction[i], r->name);  i++)  ;
    if (NoFunction[i])
      fprintf(f, "  command(%d);  /* %s */\n", r->code, r->name);
    else
    {
      fprintf(f, "  %s(", r->name);
      if (rest)
        find_args(f, args, s, e);
      fprintf(f, ");\n");
    }
  }

  if (r->count != 1)
    fprintf(f, "  setcount(1);\n");
}

/* gen_macro_from_keystrokes - generates a program macro from the current */
/*                             keystroke macro.                           */
pascal gen_macro_from_keystrokes()
{
  int  n, end;
  FILE *f;
  char fname[MAXCHARS], mname[40];

  /* See if we have a keyboard macro currently defined. */
  if (!capture_buf || !*capture_buf)
  {
    err("There is no keystroke macro defined");
    return;
  }

  /* Prompt user for the file name. */
  if (!getarg(fname, "File to save macro in: ", MAXCHARS) || !*fname)
    return;

  /* Prompt user for the macro name. */
  if (!getarg(mname,"What do you want to call the macro: ",40) || !*mname)
    return;

  /* Open the file in append mode in case we have other goodies in the file. */
  if ((f = fopen(fname, "a")) == NULL)  return;

  fprintf(f, "%s()\n{\n", mname);    /* generate the function header    */

  for (n = 0;  n < NumRecorded;  )
  {
    int len = write_text(f, n);
    if (len)
    {
      n += len;
      continue;
    }
    end = (n + 1 < NumRecorded) ? Recorded[n+1].start : strlen(capture_buf);
    end = max(end, Recorded[n].answers);
    write_command(f, &Recorded[n], capture_buf + Recorded[n].answers,
                  capture_buf + end);
    n++;
  }

  fprintf(f, "}\n");                 /* put the function's closing brace*/

  fclose(f);
}


int pascal KeybdMacroExists()
{
  if (!capture_buf || !*capture_buf || csp < 0)
  {
    err("There is no keystroke macro defined");
    return 0;
  }
  return 1;
}

