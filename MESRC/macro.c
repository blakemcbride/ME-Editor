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


/* ins_macro - puts a macro definition in text */
pascal play_macro()
{
  int  c;
  int  count;

  if (CAPTURING)
  {
    csp--;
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

static int ReplayDepth = 0;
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
    err("Keystrokes captured");
  }
  else
  {
    CAPTURING = YES;
    if (capture_buf == NULL)
      capture_buf = emalloc((MAXCSP = MAXCHARS) + 1);
    csp = -1;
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


/* gen_macro_from_keystrokes - generates a program macro from the current */
/*                             keystroke macro.                           */
pascal gen_macro_from_keystrokes()
{
  char *s, *name;
  int  key;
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

  for (s = capture_buf;  *s;  )
  {
    key = *s++;                      /* get the next keystroke captured */

    if (IsKeyTypeable(key))          /* for a char string, generate the */
    {                                /*  insert() macro call            */
      fprintf(f, "  insert(\"");
      for (s--;  (key = *s) && IsKeyTypeable(key);  s++)
        if (key == '\r')
        {
          putc('\\', f);  putc('r', f);
        }
        else if (key == '\t')
          fprintf(f, "\\t");
        else if (key == '"' || key == '\\')
          fprintf(f, "\\%c", key);
        else
          putc(key, f);
      fprintf(f, "\");\n");          /* close off the insert function   */
    }
    else if ((name = keyname(key)) && *name) /* function key - find the */
      fprintf(f, "  %s();\n", name);         /*  function name          */
    else
      fprintf(f, "  /* FOUND BAD KEY <%d> */\n", key); /* error comment */
  }

  putc('}', f);                      /* put the function's closing brace*/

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

