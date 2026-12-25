/*************************************************************************/
/* INTFUNC.C - library functions for the macro interpreter		 */
/*									 */
/* (C) Copyright  1986	 Marc Adler    All Rights Reserved		 */
/*************************************************************************/

#include "int.h"
#include "defs.h"
#ifndef UNIX
#include <dos.h>
#endif

extern int   Is_Interpreting;

/****************************************************************************/
/*************** functions to interface to ME functions *********************/
/****************************************************************************/

#ifndef UNIX
#undef	MAXCHARS
#define MAXCHARS 256
#endif
#define VARARGS  0x7FFF

/* The PRIM_INFO structure describes an entry in the primitives[] table */
typedef struct _primitives
{
  int  (pascal *func)();/* pointer to the function to invoke  */
  int  rettype; 	/* data type of return value (if any) */
  int  numargs; 	/* number of arguments (or VARARGS)   */
  int  argtype[3];	/* the type of each argument	      */
} PRIM_INFO;

PRIM_INFO primitives[] =
{
  {  p_assign_key,NUMBER, VARARGS		    },
  {  p_atoi,	  NUMBER, 1, STRING		    },
  {  p_attach_window, 0,  2, NUMBER, NUMBER	    },
  {  p_bell,	  0,	  0			    },
  {  p_block_cmd, 0,	  1, NUMBER		    },
  {  p_buf_modified,NUMBER,0			    },
  {  p_change_option,0,   2, STRING, NUMBER	    },
  {  p_chr,	  STRING, 1, NUMBER		    },
  {  p_clear_pos, 0,	  0			    },
  {  p_col_cmd,   0,	  1, NUMBER		    },
  {  p_command,   NUMBER, 1, NUMBER		    },
  {  p_create_buf,NUMBER, 1, STRING		    },
  {  p_create_window,NUMBER, VARARGS		    },
  {  p_currbuf,   NUMBER, 0			    },
  {  p_currchar,  NUMBER, 0			    },
  {  p_currcol,   NUMBER, 0			    },
  {  p_currtext,  STRING, 0			    },
  {  p_currln,	  NUMBER, 0			    },
  {  p_date,	  STRING, 0			    },
  {  p_delete_buf,NUMBER, 1, NUMBER,		    },
  {  p_delete_file,0,	  1, STRING,		    },
  {  p_filename,  STRING, 0			    },
  {  p_find_buf,  NUMBER, 1, STRING		    },
  {  p_get_bufmod,NUMBER, 1, NUMBER		    },
  {  p_get_key_assignment, STRING, VARARGS	    },
  {  p_get_rawchar,NUMBER,0			    },
  {  p_getchar,   NUMBER, 0			    },
  {  p_getstr,	  STRING, VARARGS		    },
  {  p_get_winsize,NUMBER,0			    },
  {  p_getbufnum, NUMBER, 0			    },
  {  p_getenv,	  STRING, 1, STRING		    },
  {  p_index,	  NUMBER, 2, STRING, STRING	    },
  {  p_is_bof,	  NUMBER, 0			    },
  {  p_is_bol,	  NUMBER, 0			    },
  {  p_is_eof,	  NUMBER, 0			    },
  {  p_is_eol,	  NUMBER, 0			    },
  {  p_is_linemarked, NUMBER, 0 		    },
  {  p_itoa,	  STRING, 1, NUMBER		    },
  {  p_kybd_defaults,0,   0			    },
  {  p_get_kid,   NUMBER, 0			    },
  {  p_KeymapPop, NUMBER, 1, NUMBER		    },
  {  p_KeymapPush,NUMBER, 0			    },
  {  p_set_kid,   NUMBER, 1, NUMBER		    },
  {  p_lastln,	  NUMBER, 0			    },
  {  p_ltrim,	  0,	  1, STRING		    },
  {  p_markcol,   NUMBER, 0			    },
  {  p_markline,  NUMBER, 0			    },
  {  p_message,   0,	  VARARGS		    },
  {  p_next_buf,  NUMBER, 1, NUMBER		    },
  {  p_next_filespec,STRING, 0			    },
  {  p_repstr,	  STRING, 2, STRING, NUMBER	    },
  {  p_restore_pos,0,	  0			    },
  {  p_rtrim,	  0,	  1, STRING		    },
  {  p_save_pos,  0,	  0			    },
  {  p_search_str,NUMBER, 2, STRING, STRING	    },
  {  p_set_bufmod,NUMBER, 2, NUMBER, NUMBER	    },
  {  p_set_filespec,NUMBER,1,STRING		    },
  {  p_set_wincolor,0,	  1, NUMBER		    },
  {  p_set_winsize,NUMBER,1, NUMBER		    },
  {  p_setpicknum,NUMBER, 1, NUMBER		    },
  {  p_setcol,	  NUMBER, 1, NUMBER		    },
  {  p_setcount,  0,	  1, NUMBER		    },
  {  p_setcurrbuf,NUMBER, 1, NUMBER,		    },
  {  p_setprompt, 0,	  1, NUMBER		    },
  {  p_show_buf,  NUMBER, 1, NUMBER		    },
  {  p_sprintf,   STRING, VARARGS		    },
  {  p_strcat,	  STRING, 2, STRING, STRING	    },
  {  p_strlen,	  NUMBER, 1, STRING		    },
  {  p_substr,	  STRING, 3, STRING, NUMBER, NUMBER },
  {  p_tabs,	  0,	  1, STRING		    },
  {  p_time,	  STRING, 0			    },
  {  p_tonum,	  NUMBER, 1, STRING		    },
  {  p_ungetc,	  0,	  1, NUMBER		    },
};

#define NUM_PRIMITIVES	(sizeof(primitives) / sizeof(PRIM_INFO))

#ifdef UNIX
/* The primitives which cannot be used before there is a file, and those */
/*   which need a window too                                             */
static int (pascal *text_prims[])() =
{
  p_buf_modified, p_currchar, p_currtext, p_filename, p_is_eof, p_is_eol,
  p_is_linemarked, p_markcol, p_markline, p_save_pos, p_setcol
};
static int (pascal *window_prims[])() =
{
  p_block_cmd, p_col_cmd, p_create_window
};
#endif

/* long_to_str - writes a long, or an unsigned long, into buf */
static long_to_str(d, buf)
  DATUM *d;
  char  *buf;
{
  sprintf(buf, (d->type == LONG) ? "%ld" : "%lu", d->u_num.ulval);
}

/* str_to_num - converts a string to an integer: its number, or the code of */
/*   its first character                                                    */
str_to_num(d)
  DATUM *d;
{
  d->type = NUMBER;
  d->u_num.nval = (isdigit(d->sval[0])) ? atoi(d->sval) : d->sval[0];
}

pascal do_args(funccode, nargs)
  int  funccode;
  int  nargs;
{
  int  i;
  int  type;
  int  *atype;	/* used to access the expected argument types */
  DATUM *d;
  DATUM *arglist[10];
  PRIM_INFO *prim;
  int	is_varargs;

  prim = &primitives[funccode-1];
#ifdef UNIX
  for (i = 0;  i < sizeof(text_prims)/sizeof(text_prims[0]);  i++)
    if (prim->func == text_prims[i])
      NeedBuffer();
  for (i = 0;  i < sizeof(window_prims)/sizeof(window_prims[0]);  i++)
    if (prim->func == window_prims[i])
      NeedWindow();
#endif
  is_varargs = (prim->numargs == VARARGS);

  if (nargs != prim->numargs && !is_varargs)
    execerror("FATAL ERROR - wrong number of arguments to a primitive");

  if (nargs >= sizeof(arglist)/sizeof(arglist[0]))
    execerror("Too many arguments to a primitive");

  /* The arguments are put on the stack from left to right. We put them */
  /* in the arglist in reverse order.					*/
  for (i=nargs-1, atype=prim->argtype+i;  i >= 0;  i--, atype--)
  {
    d = pop();		    /* pointer to the next argument on the stack */
    if (d->type == ADDR)
      execerror("Only a C function can be given an address");

    /* If the argument on the stack is not of the expected type, convert */
    if (!is_varargs  &&  (type = d->type) != *atype)
    {
      if (type == NUMBER && *atype == STRING)
      {
	/* convert from integer to string */
	d->type = STRING;
	if (d->sval == NULL)
	  d->sval = emalloc(MAXCHARS);
	sprintf(d->sval, "%d", d->u_num.nval);
      }
      else if ((type == LONG || type == UNSIGNED+LONG) && *atype == STRING)
      {
	/* convert from long to string */
	if (d->sval == NULL)
	  d->sval = emalloc(MAXCHARS);
	long_to_str(d, d->sval);
	d->type = STRING;
      }
      else if ((type == LONG || type == UNSIGNED+LONG) && *atype == NUMBER)
      {
	d->u_num.nval = (int) d->u_num.lval;
	d->type = NUMBER;
      }
      else if (type == STRING && *atype == NUMBER)
      {
	str_to_num(d);
      }
    }

    arglist[i] = d;	 /* put the (possibly modified) arg in the arglist */
  }

  arglist[nargs] = NULL;
  (*prim->func) (arglist);
  return YES;
}


/* do_edfunc - this is called when express() detects that we have called */
/*  an editor command (as opposed to a primitive or a user-written func) */
pascal do_edfunc(funccode, nargs)
  int funccode;
  int nargs;
{
  int i;
  int inscmd;
  DATUM *d;
  char nbuf[30];
  char *insstr = "";
  extern int bp;
  int  base = bp;
  int  exiting = IS_STATE(EXITING);

#ifdef UNIX
  CheckCommand(funccode);
#endif

  /* ctags() does nothing, but its arguments must go */
  if (funccode == 0)
  {
    while (nargs--)
      pop();
    return;
  }

  /* See if we are processing an insert() command */
  inscmd = (funccode == _INSCHAR);

  while (nargs--)
  {
    d = pop();			/* get an argument off the stack */
    if (d->type == ADDR)
      execerror("Only a C function can be given an address");
    if (d->type == NUMBER)	/* we have a numerical arg */
    {
      sprintf(nbuf, "%d", d->u_num.nval);
      if (inscmd)
	insstr = nbuf;
      else
      {
	PushArg(nbuf);
      }
    }
    else if (d->type == LONG || d->type == UNSIGNED+LONG)
    {
      long_to_str(d, nbuf);
      if (inscmd)
	insstr = nbuf;
      else
      {
	PushArg(nbuf);
      }
    }
    else if (d->type == STRING)
    {
      if (inscmd)
	insstr = d->sval;
      else
      {
	PushArg(d->sval);
      }
    }
  }

  /* Call the editor to perform the command */
  if (inscmd)
  {
    /* A hook may be run meanwhile, which overwrites the stack */
    insstr = strsave(insstr);
    InsertString(insstr, YES);
    free(insstr);
  }
  else
  {
    FunccodeDispatch(funccode);
    /* What exit() was given is asked for when the macro has ended */
    if (exiting || !IS_STATE(EXITING))
      DropArgs(base);
  }

  if (RetValueSet)	/* the editor set a return value? */
  {
    if (ReturnValue.rettype == NUMBER)
      push(NUMBER, ReturnValue.u.intret, NULL);
    else
      push(STRING, 0, ReturnValue.u.strret);
    RetValueSet = NO;
  }
}


pascal p_atoi(arglist)
  DATUM *arglist[];
{
  push(NUMBER, atoi(arglist[0]->sval), NULL);
}

pascal p_bell(arglist)
  DATUM *arglist[];
{
  SoundBeep();
}

pascal p_buf_modified(arglist)
  DATUM *arglist[];
{
  push(NUMBER, CurrBuffer->buf_modified, NULL);
}

pascal p_change_option(arglist)
  DATUM *arglist[];
{
  if (change_option(arglist[0]->sval, arglist[1]->u_num.nval) &&
      !strcmp(arglist[0]->sval, "ta"))
    init_tabs();                /* as after the command "options" */
}

pascal p_chr(arglist)
  DATUM *arglist[];
{
  char buf[5];

  buf[0] =  arglist[0]->u_num.nval;
  buf[1] = '\0';
  push(STRING, 0, buf);
}

pascal p_command(arglist)
  DATUM *arglist[];
{
  int funccode = arglist[0]->u_num.nval;

  if (funccode)
    BuiltinCommand(funccode);
  RetValueSet = NO;
}

pascal p_currchar(arglist)
  DATUM *arglist[];
{
  char buf[5];

/*
  buf[0] =  currentline->text[lineidx(currentline,scr_col)];
  buf[1] = '\0';
  push(STRING, 0, buf);
*/
#ifdef VM
  char *s;
  LINE *pCl;
  MEM_DEREF_LINE(pCl, currentline);
  MEM_DEREF(s, pCl->text);
  push(NUMBER, s[lineidx(currentline,scr_col)], NULL);
#else
  push(NUMBER, currentline->text[lineidx(currentline,scr_col)], NULL);
#endif /* VM */
}

pascal p_currcol(arglist)
  DATUM *arglist[];
{
  push(NUMBER, scr_col, NULL);
}

cdecl p_currrow()
{
  return scr_row;
}

pascal p_currln(arglist)
  DATUM *arglist[];
{
  push(NUMBER, (unsigned int) currlinenum, NULL);
}

pascal p_currtext(arglist)
  DATUM *arglist[];
{
#ifdef PALMER
  char *hastabs;
#else
  char *s;
#endif

#ifdef VM
  MEM_DEREF_LINE(LINE *pCl, currentline);

#ifdef PALMER
  MEM_DEREF(char *s, pCl->text);
#ifdef NOTDEF
  if ((hastabs = strchr(s, '\t')))
    detab_line(currentline);
#endif
  push(STRING, 0, MEM_DEREF(s, pCl->text));	   /* we have have realloc'ed */
#ifdef NOTDEF
  if (hastabs)
    entab_line(currentline);
#endif

#else
  push(STRING, 0, MEM_DEREF(s, pCl->text));
#endif

#else

#ifdef PALMER
  if ((hastabs = strchr(currentline->text, '\t')))
    detab_line(currentline);
  push(STRING, 0, currentline->text);
  if (hastabs)
    entab_line(currentline);
#else
  push(STRING, 0, currentline->text);
#endif
#endif /* VM */
}

pascal p_delete_file(arglist)
  DATUM *arglist[];
{
  unlink(arglist[0]->sval);
}

pascal p_filename(arglist)
  DATUM *arglist[];
{
  push(STRING, 0, CurrBuffer->filename);
}

pascal p_get_key_assignment(arglist)
  DATUM *arglist[];
{
  int key = 0;

  if (arglist[0])               /* a string is the name of a key */
    key = (arglist[0]->type == STRING) ? KeynameToInt(arglist[0]->sval)
                                       : arglist[0]->u_num.nval;
  push(STRING, 0, (key > 0 && key <= 0xFF) ? keyname(key) : (UCHAR *) "");
}

pascal p_get_rawchar(arglist)
  DATUM *arglist[];
{
  push(NUMBER, kb(), NULL);
}

pascal p_getchar(arglist)
  DATUM *arglist[];
{
  push(NUMBER, ngetc(), NULL);
}

pascal p_getbufnum(arglist)
  DATUM *arglist[];
{
  push(NUMBER, CurrPickNum, NULL);
}

pascal p_getenv(arglist)
  DATUM *arglist[];
{
  push(STRING, 0, getenv(arglist[0]->sval));
}

pascal p_getstr(arglist)
  DATUM *arglist[];
{
  char buf[MAXCHARS];
  char *s;
  char savepr = ShowPrompts;

  p_sprintf(arglist);
  s = pop()->sval;	/* get the string which p_sprintf() pushed */
  ShowPrompts = YES;
  if (!getarg(buf, s, MAXCHARS))        /* cancelled: forget what was typed */
    *buf = '\0';
  ShowPrompts = savepr;
  push(STRING, 0, buf);
}

pascal p_index(arglist)
  DATUM *arglist[];
{
  char *s1 = arglist[0]->sval;
  char *s2 = arglist[1]->sval;
  char *t  = (*s2) ? strndx(s1, strlen(s1), s2, strlen(s2)) : s1;

  push(NUMBER, (t) ? (t - s1 + 1) : 0, NULL);
}

pascal p_is_bof(arglist)
  DATUM *arglist[];
{
  push(NUMBER, currlinenum == 1 && scr_col == 1, NULL);
}
pascal p_is_bol(arglist)
  DATUM *arglist[];
{
  push(NUMBER, scr_col == 1, NULL);
}
pascal p_is_eof(arglist)
  DATUM *arglist[];
{
  MEM_DEREF_LINE(LINE *pCl, currentline);
#ifdef PALMER
  push(NUMBER, currentline == lastline && infreespace(currentline,scr_col), NULL);
#else
  push(NUMBER, currentline == lastline && scr_col > pCl->numchars, NULL);
#endif
}
pascal p_is_eol(arglist)
  DATUM *arglist[];
{
  MEM_DEREF_LINE(LINE *pCl, currentline);
#ifdef PALMER
  push(NUMBER, infreespace(currentline,scr_col), NULL);
#else
  push(NUMBER, scr_col > pCl->numchars, NULL);
#endif
}

pascal p_is_linemarked(arglist)
  DATUM *arglist[];
{
  MEM_DEREF_LINE(LINE *pCl, currentline);
  push(NUMBER, IS_LINE_MARKED(pCl), NULL);
}

pascal p_itoa(arglist)
  DATUM *arglist[];
{
  char buf[MAXCHARS];

  sprintf(buf, "%d", arglist[0]->u_num.nval);
  push(STRING, 0, buf);
}

pascal p_lastln(arglist)
  DATUM *arglist[];
{
  push(NUMBER, lastlnum, NULL);
}

pascal p_ltrim(arglist)
  DATUM *arglist[];
{
  register char *s;
  char *str = arglist[0]->sval;

  for (s = str;  *s && isspace(*s);  s++) ;
  memmove(str, s, strlen(s) + 1);       /* strcpy() must not overlap */
  push(STRING, 0, str);
}

pascal p_markcol(arglist)
  DATUM *arglist[];
{
   MARK *m = &CurrBuffer->mark;
   push(NUMBER, (m->nummarks) ? m->startmark.mked_col : 0, NULL);
}

pascal p_markline(arglist)
  DATUM *arglist[];
{
   MARK *m = &CurrBuffer->mark;
   push(NUMBER, (m->nummarks) ? (int) cl_to_cln(m->startmark.mked_line) : 0, NULL);
}

pascal p_message(arglist)
  DATUM *arglist[];
{
  char *s;
  char savepr = ShowPrompts;

  p_sprintf(arglist);
  s = pop()->sval;	/* get the string which p_sprintf() pushed */
  ShowPrompts = YES;
  message(s, YES);
  ShowPrompts = savepr;
}

pascal p_repstr(arglist)
  DATUM *arglist[];
{
  char buf[MAXCHARS];
  char *str1 = arglist[0]->sval;
  int  n = arglist[1]->u_num.nval;
  int  slen = strlen(str1);
  int  len_so_far;

  buf[0] = '\0';
  if (slen > 0)
    for (len_so_far = 0;  n-- > 0 && len_so_far + slen < MAXCHARS;  len_so_far += slen)
      strcat(buf, str1);

  push(STRING, 0, buf);
}

pascal p_rtrim(arglist)
  DATUM *arglist[];
{
  char *str = arglist[0]->sval;
  char *s = str + strlen(str) - 1;

  while (s >= str && isspace(*s))  s--;
  s[1] = '\0';
  push(STRING, 0, str);
}

pascal p_search_str(arglist)
  DATUM *arglist[];
{
  char *str = arglist[0]->sval;
  char *pat = arglist[1]->sval;
  char compiled_pat[MAXPATTERN];
  int  endcol;
  int  pos;
  extern char PatHasMetachars;
  char save_metachars = PatHasMetachars;
#ifdef UNIX
  extern HANDLE hEndingLine;

  hEndingLine = (HANDLE) 0;     /* the string is not part of any buffer */
#endif

  PatHasMetachars = YES;
#ifdef UNIX
  if (CompilePattern(pat, compiled_pat) == NULL)
  {
    PatHasMetachars = save_metachars;
    push(NUMBER, -1, NULL);
    return;
  }
#else
  CompileExpr(&pat, compiled_pat);
#endif
  pos = match_one_line(str, 0, &endcol, compiled_pat, 1);
  PatHasMetachars = save_metachars;
  push(NUMBER, pos, NULL);
}

pascal p_setpicknum(arglist)
  DATUM *arglist[];
{
  int pnum = arglist[0]->u_num.nval;

  if (pnum >= 0 && pnum <= 9)    /* the last of the MAXPICKBUF is internal */
  {
    push(NUMBER, YES, NULL);	 /* success - return code 1    */
    CurrPickNum = pnum;
  }
  else				 /* failure - zero return code */
    push(NUMBER, NO, NULL);
}

#define MAXFREECOL  1000000L    /* how far setcol() goes behind a line */

pascal p_setcol(arglist)
  DATUM *arglist[];
{
  int col = arglist[0]->u_num.nval;

  if (col < 1)                  /* columns are unsigned elsewhere */
    col = 1;
#ifdef PALMER
  /* Make sure that we don't end up in the middle of a tab stop. */
  if (!GoFreeSpace || !infreespace(currentline, col))
    col = linecol(currentline, lineidx(currentline, col));
  else if (col > MAXFREECOL)    /* text there must still fit in memory */
  {
    MEM_DEREF_LINE(LINE *pCL, currentline);
    col = linecol(currentline, pCL->numchars);
    if (col < MAXFREECOL)
      col = MAXFREECOL;
  }
#endif
  push(NUMBER, scr_col = col, NULL);
}

pascal p_setcount(arglist)
  DATUM *arglist[];
{
  GlobalCount = max(arglist[0]->u_num.nval, 0);
}

pascal p_setprompt(arglist)
  DATUM *arglist[];
{
  ShowPrompts = arglist[0]->u_num.nval;
}

pascal p_set_winsize(arglist)
  DATUM *arglist[];
{
/*
  int currsize = CurrWindow->bot_corner.row - CurrWindow->top_corner.row + 1;
  push(NUMBER, WindowResize(currsize - arglist[0]->u_num.nval), NULL);
*/
}

#ifdef UNIX
/* p_sprintf - the string which does not fit in MAXCHARS is cut off */
pascal p_sprintf(arglist)
  DATUM *arglist[];
{
  char buf[MAXCHARS], nbuf[32];
  char *b = buf, *e = buf + MAXCHARS - 1, *fmt, *s;
  int  c, argc = 1;
  DATUM *d;

  fmt = (arglist[0] == NULL) ? NULL : arglist[0]->sval;
  if (arglist[0] && arglist[0]->type == NUMBER)
    sprintf(fmt = nbuf, "%d", arglist[0]->u_num.nval);
  else if (arglist[0] && arglist[0]->type != STRING)
    long_to_str(arglist[0], fmt = nbuf);

  while (fmt && (c = *fmt++) != '\0' && b < e)
  {
    if (c != '%')
      *b++ = c;
    else if ((c = *fmt++) == '\0')
    {
      *b++ = '%';
      break;
    }
    else if (!strchr("lds", c))         /* also takes care of "%%" */
      *b++ = c;
    else
    {
      if ((d = arglist[argc]) == NULL)
        break;
      argc++;
      s = nbuf;
      if (c == 's')
        s = (d->type == STRING && d->sval) ? d->sval : "";
      else if (d->type == NUMBER)
        sprintf(nbuf, "%d", d->u_num.nval);
      else if (d->type == STRING)       /* converted as in do_args() */
        sprintf(nbuf, "%ld", (!d->sval) ? 0L : (isdigit(d->sval[0])) ?
                              atol(d->sval) : (long) d->sval[0]);
      else
        long_to_str(d, nbuf);
      if (c == 's' && d->type == NUMBER)
        sprintf(s = nbuf, "%d", d->u_num.nval);
      else if (c == 's' && d->type != STRING)
        long_to_str(d, s = nbuf);
      if (c == 'l' && *fmt == 'd')
        fmt++;
      while (*s && b < e)
        *b++ = *s++;
    }
  }

  *b = '\0';
  push(STRING, 0, buf);
}

#else

pascal p_sprintf(arglist)
  DATUM *arglist[];
{
  char buf[MAXCHARS];
  char *fmt = arglist[0]->sval;
  register char *s;
  register char *b;
  int  c;
  int  argc = 1;

  if (!fmt)  goto bye;

  for (s = fmt, b = buf;  (c = *s++);  b++)
  {
    if (c != '%')		   /* a regular character	  */
      *b = c;
    else if ((c = *s++) == '%')    /* we saw "%%", so produce '%' */
      *b = '%';
    else if (!c)		   /* the '%' was the last fmt char */
    {
      *b++ = '%';
      break;
    }
    else if (strchr("lds", c))	/* saw a format specifier %s or %d */
    {
      DATUM *d;
      if ((d = arglist[argc++]) == NULL)  break;
      if (c == 'd')
	sprintf(b, "%d", d->u_num.nval);
      else if (c == 's')
	sprintf(b, "%s", d->sval);
      else if (c == 'l')
      {
	if (*s == 'd') s++;	/* gobble up the 'd' */
	sprintf(b, "%ld", d->u_num.ulval);
      }
      b = buf + strlen(buf) - 1;
    }
    else			   /* saw % followed by a non-format spec */
      *b = c;
  }

bye:
  *b = '\0';
  push(STRING, 0, buf);
}
#endif /* UNIX */

pascal p_strcat(arglist)
  DATUM *arglist[];
{
  char buf[MAXCHARS];
  char *str1 = arglist[0]->sval;
  char *str2 = arglist[1]->sval;

  strcpy(buf, str1);
  strncat(buf, str2, MAXCHARS - 1 - strlen(buf));
  push(STRING, 0, buf);
}

pascal p_strlen(arglist)
  DATUM *arglist[];
{
  push(NUMBER, strlen(arglist[0]->sval), NULL);
}

pascal p_substr(arglist)
  DATUM *arglist[];
{
  char buf[MAXCHARS];
  char *str = arglist[0]->sval;
  int  pos  = arglist[1]->u_num.nval;
  int  n    = arglist[2]->u_num.nval;
  int  len  = max(0, min(n, MAXCHARS-1));

#ifdef UNIX
  pos = min(max(pos, 1), strlen(str) + 1);      /* stay inside of the string */
#endif
  strncpy(buf, &str[(pos <= 0) ? pos : pos-1], len);
  buf[len] = '\0';
  push(STRING, 0, buf);
}

pascal p_tabs(arglist)
  DATUM *arglist[];
{
  extern char TABS[];

  extern BOOLEAN TabsAreRegular;

  TabsAreRegular = NO;
  setmem(TABS, MAXTABS, NO);
  parse_tabstops(arglist[0]->sval);
}

pascal p_tonum(arglist)
  DATUM *arglist[];
{
  push(NUMBER, *(arglist[0]->sval), NULL);
}

pascal p_ungetc(arglist)
  DATUM *arglist[];
{
  UngetMacroKey(arglist[0]->u_num.nval);
}

/*************************** WINDOW MACROS **********************************/

pascal p_create_window(arglist)
  DATUM *arglist[];
{
  WINDOW *w;
#ifdef UNIX
  int  i;

  for (i = 0;  i < 4;  i++)
    if (arglist[i] == NULL)
      execerror("create_window needs 4 arguments");
  for (i = 0;  arglist[i];  i++)
    if (arglist[i]->type == STRING)
      arglist[i]->u_num.nval = atoi(arglist[i]->sval);
  for (i = 0;  i < 4;  i++)             /* keep it on the screen */
    arglist[i]->u_num.nval = max((i & 1) ? 0 : 1, min(arglist[i]->u_num.nval,
                                   (i & 1) ? screen.width-1 : screen.length));
#endif

  w = WindowCreate(arglist[0]->u_num.nval, arglist[1]->u_num.nval,
		   arglist[2]->u_num.nval, arglist[3]->u_num.nval);
  if (arglist[4] && w)	/* optional color argument */
    _wincolor(w, arglist[4]->u_num.nval);
  w->win_visible = NO;	/* Wait till AttachBuffer */
  w->win_flags |= WIN_CHILD;
  push(NUMBER, (w) ? w->win_id : -1, NULL);
}

pascal p_attach_window(arglist)
  DATUM *arglist[];
{
  WINDOW  *w = find_window(arglist[0]->u_num.nval);
  BUFINFO *b = find_buffer(arglist[1]->u_num.nval);

  if (w && b)
  {
    if (CurrWindow && CurrBuffer)	/* don't do this upon editor startup */
      save_world(SAVE);
    AttachBufferToWindow(w, b);
    save_world(RESTORE);
    cursor_goto(scr_row = w->top_corner.row, scr_col = 1);
    DrawOneWindow(w, YES);
  }
}

pascal p_set_wincolor(arglist)
  DATUM *arglist[];
{
  if (CurrWindow)
  {
    int oldcolor = CurrWindow->color;
    _wincolor(CurrWindow, arglist[0]->u_num.nval);
    push(NUMBER, oldcolor, NULL);
    DrawAllWindows();
  }
}

cdecl p_get_wincolor()		/* This is an external C function */
{
  return CurrWindow ? CurrWindow->color : 0;
}

cdecl p_get_winid()
{
  return CurrWindow ? CurrWindow->win_id : 0;
}

pascal p_get_winsize(arglist)
  DATUM *arglist[];
{
  WINDOW *w = CurrWindow;
  push(NUMBER, (w) ? (w->bot_corner.row - w->top_corner.row + 1) : 0, NULL);
}


pascal p_create_buf(arglist)
  DATUM *arglist[];
{
  push(NUMBER, create_buffer(arglist[0]->sval), NULL);
}

pascal p_currbuf(arglist)
  DATUM *arglist[];
{
  push(NUMBER, (CurrBuffer) ? CurrBuffer->buf_id : 0, NULL);
}

pascal p_delete_buf(arglist)
  DATUM *arglist[];
{
#ifdef UNIX
  int     id = arglist[0]->u_num.nval;
  BUFINFO *b = find_buffer(id), *next;
  WINDOW  *w;
  int     had_window = (CurrWindow != NULL);

  if (b == NULL)
  {
    push(NUMBER, NO, NULL);
    return;
  }

  /* The buffer to go to if this one is in the only window. Not a pick buffer, */
  /*   which may be the current one: there must always be another buffer.     */
  next = (CurrBuffer != b && CurrBuffer && CurrBuffer->buf_id > 0) ? CurrBuffer
                                                                   : next_buffer(b);
  if (next == NULL || next == b)
    next = BufferList;

  if (had_window)
  {
    /* The only buffer must stay, and so must one in a window whose place */
    /* no other window can take                                           */
    unxplode_win();
    for (w = WindowList;  w && (w->buffer != b || ObscureWindow(w, NO));
         w = w->next_window)  ;
    if (w || next == b || next == NULL)
    {
      push(NUMBER, NO, NULL);
      return;
    }
  }

  if (CurrBuffer)
    save_world(SAVE);
  delete_buffer(id);

  /* Do not leave the editor without a current window or buffer */
  if (had_window)
    if (CurrWindow == NULL)
    {
      CurrBuffer = NULL;
      show_buffer(next->buf_id);
    }
    else if (CurrBuffer == NULL)
      set_currbuf(CurrWindow->buffer->buf_id);
  push(NUMBER, YES, NULL);
#else
  push(NUMBER, delete_buffer(arglist[0]->u_num.nval), NULL);
#endif
}

pascal p_find_buf(arglist)
  DATUM *arglist[];
{
  BUFINFO *b = find_bfname(arglist[0]->sval);
  push(NUMBER, b ? b->buf_id : 0, NULL);
}

pascal p_next_buf(arglist)
  DATUM *arglist[];
{
  BUFINFO *b = next_buffer(find_buffer(arglist[0]->u_num.nval));
  push(NUMBER, b ? b->buf_id : 0, NULL);
}

pascal p_setcurrbuf(arglist)
  DATUM *arglist[];
{
  push(NUMBER, set_currbuf(arglist[0]->u_num.nval), NULL);
}

pascal p_show_buf(arglist)
  DATUM *arglist[];
{
  push(NUMBER, show_buffer(arglist[0]->u_num.nval), NULL);
}

pascal p_set_bufmod(arglist)
  DATUM *arglist[];
{
  BUFINFO *b;

  /* arglist[0] is the buffer id   */
  /* arglist[1] is the new setting */

  if ((b = find_buffer(arglist[0]->u_num.nval)) == NULL)
    push(NUMBER, -1, NULL);			/* error */
  else
  {
    int oldmod = b->buf_modified;
    b->buf_modified = (arglist[1]->u_num.nval) ? 1 : 0;
    push(NUMBER, oldmod, NULL);        /* push old value */
  }
}

pascal p_get_bufmod(arglist)
  DATUM *arglist[];
{
  BUFINFO *b;

  /* arglist[0] is the buffer id   */
  push(NUMBER, !(b=find_buffer(arglist[0]->u_num.nval)) ? -1 : b->buf_modified, NULL);
}


pascal p_clear_pos(arglist)
  DATUM *arglist[];
{
  clear_positions();
}

pascal p_restore_pos(arglist)
  DATUM *arglist[];
{
  restore_position(YES);
}

pascal p_save_pos(arglist)
  DATUM *arglist[];
{
  save_position();
}


pascal p_block_cmd(arglist)
  DATUM *arglist[];
{
  Block_Cmd(arglist[0]->u_num.nval, NO);
}

pascal p_col_cmd(arglist)
  DATUM *arglist[];
{
  Block_Cmd(arglist[0]->u_num.nval, YES);
}

pascal p_KeymapPush(arglist)
  DATUM *arglist[];
{
  push(NUMBER, KeymapPush(), NULL);
}
pascal p_KeymapPop(arglist)
  DATUM *arglist[];
{
  push(NUMBER, KeymapPop(arglist[0]->u_num.nval), NULL);
}
pascal p_set_kid(arglist)
  DATUM *arglist[];
{
  push(NUMBER, KeymapSetCurr(arglist[0]->u_num.nval), NULL);
}
pascal p_get_kid(arglist)
  DATUM *arglist[];
{
  push(NUMBER, KeymapGetID(), NULL);
}

/***************************************************************************/
/*									   */
/*	 FILE SEARCHING ROUTINES FOR THE MACRO LANGUAGE 		   */
/*									   */
/***************************************************************************/

#ifdef OS2
#define INCL_DOS
#define INCL_DOSFILEMGR
#define INCL_DOSINFOSEG
#include <os2.h>
static FILEFINDBUF	  FileDTA;
static unsigned hDir;
#endif /* OS2 */

#ifdef DOS
#ifdef TC
#include <dir.h>
static struct ffblk FileDTA;
#else
static struct find_t FileDTA;
#endif /* TC */
#endif /* DOS */

#ifdef UNIX
#include <time.h>
#endif /* UNIX */


char   DTApending = NO;

pascal p_set_filespec(arglist)
  DATUM *arglist[];
{
  char *fname = arglist[0]->sval;
  int  rc;
  unsigned searchcnt = 1;

#ifdef UNIX
  if (!FileFindFirst(fname))
#endif

#ifdef OS2
  hDir = 1;
  if (DosFindFirst(fname, (PHDIR) &hDir, (USHORT) 0x00, &FileDTA,
		   sizeof(FileDTA), (PUSHORT) &searchcnt, (ULONG) 0))
#endif /* OS2 */

#ifdef DOS
#ifdef TC
  if (findfirst(fname, &FileDTA, 0) != 0)
#else
  if (_dos_findfirst(fname, _A_NORMAL, &FileDTA) != 0)
#endif
#endif /* DOS */
    rc = NO;
  else
  {
    rc = YES;
    DTApending = YES;
  }
  push(NUMBER, rc, NULL);
}

pascal p_next_filespec(arglist)
  DATUM *arglist[];
{
  unsigned searchcnt = 1;

#ifdef UNIX
  push(STRING, 0, FileFindNext());
#else
  if (DTApending)
    DTApending = NO;

#ifdef OS2
  else if (DosFindNext(hDir, &FileDTA, sizeof(FileDTA), &searchcnt) != 0)
  {
    FileDTA.achName[0] = '\0';
    DosFindClose(hDir);
  }
  push(STRING, 0, FileDTA.achName);
#endif /* OS2 */

#ifdef DOS
#ifdef TC
  else if (findnext(&FileDTA) != 0)
    FileDTA.ff_name[0] = '\0';
  push(STRING, 0, FileDTA.ff_name);
#else
  else if (_dos_findnext(&FileDTA) != 0)
    FileDTA.name[0] = '\0';
  push(STRING, 0, FileDTA.name);
#endif /* TC */
#endif /* DOS */
#endif /* UNIX */
}

pascal p_date()
{
  char buf[16];

#ifdef OS2
  DATETIME dt;
  DosGetDateTime(&dt);
  sprintf(buf, "%02d/%02d/%02d", dt.month, dt.day, dt.year);
#endif /* OS2 */

#ifdef DOS
  _strdate(buf);
#endif

#ifdef UNIX
  long now;
  struct tm *tm;

  time(&now);
  tm = localtime(&now);
  sprintf(buf, "%02d/%02d/%02d", tm->tm_mon+1, tm->tm_mday, tm->tm_year%100);
#endif

  push(STRING, 0, buf);
}

pascal p_time()
{
  char buf[9];

#ifdef OS2

  DATETIME dt;
  DosGetDateTime(&dt);
  sprintf(buf, "%02d:%02d:%02d", dt.hours, dt.minutes, dt.seconds);
#endif /* OS2 */

#ifdef DOS
  _strtime(buf);
#endif

#ifdef UNIX
  long now;
  struct tm *tm;

  time(&now);
  tm = localtime(&now);
  sprintf(buf, "%02d:%02d:%02d", tm->tm_hour, tm->tm_min, tm->tm_sec);
#endif

  push(STRING, 0, buf);
}

#ifdef DOS

#ifdef TC
_strtime(char *buf)
{
  struct time now;

  gettime(&now);
  sprintf(buf,"%02d:%02d:%02d",now.ti_hour,now.ti_min,now.ti_sec);
}
_strdate(char *buf)
{
  struct date now;

  getdate(&now);
  sprintf(buf,"%02d/%02d/%02d",now.da_mon,now.da_day,now.da_year+80);
}
#endif /* TC */
#endif /* DOS */

#ifdef DOS
cdecl p_interrupt(intno, regs)
  int	   intno;
  unsigned *regs;
{
  /*
    'regs' is laid out as follows
    regs[0] = ax     regs[4] = si
    regs[1] = bx     regs[5] = di
    regs[2] = cx     regs[6] = cflag
    regs[3] = dx
  */
  union  REGS dosregs;
  int	 rc;

  memcpy(&dosregs, regs, sizeof(dosregs));
  rc = int86(intno, &dosregs, &dosregs);
  memcpy(regs, &dosregs, sizeof(dosregs));
  push(NUMBER, rc, NULL);
}
#else
cdecl p_interrupt(intno, regs)
  int	   intno;
  unsigned *regs;
{
  return 0;                     /* the caller pushes it */
}
#endif


/***************************************************************************/
/*									   */
/*		      The SLEEP() function				   */
/*									   */
/***************************************************************************/

p_sleep(nTicks)
  int  nTicks;
{
#ifdef UNIX
  unsigned long finalTime;

  finalTime = BIOSGetTime() + max(nTicks, 0);
  ScreenFlush();
  while (BIOSGetTime() < finalTime)
  {
    usleep(10000);
    CheckBreak();
    HookRun(EVENT_SLEEPING);
    ScreenFlush();
  }
  return 0;
#endif

#ifdef DOS
  unsigned long finalTime;
  unsigned long pascal BIOSGetTime();

  if (nTicks <= 0)
    return FALSE;

  finalTime = BIOSGetTime() + nTicks;

  while (BIOSGetTime() < finalTime)
    HookRun(EVENT_SLEEPING);
#endif

#ifdef OS2
  SEL ldt_seg, gdt_seg;
  PGINFOSEG pGdt;
  PLINFOSEG pLdt;
  ULONG finalTime;
  
  if (nTicks <= 0)
    return FALSE;

  DosGetInfoSeg((PSEL) &gdt_seg, (PSEL) &ldt_seg);
  pGdt = MAKEPGINFOSEG(gdt_seg);
  pLdt = MAKEPLINFOSEG(ldt_seg);

  finalTime = pGdt->msecs + nTicks;

  do
  {
    HookRun(EVENT_SLEEPING);
    DosGetInfoSeg((PSEL) &gdt_seg, (PSEL) &ldt_seg);
    pGdt = MAKEPGINFOSEG(gdt_seg);
    pLdt = MAKEPLINFOSEG(ldt_seg);
  } while (pGdt->msecs < finalTime);

#endif
}


#ifndef UNIX                    /* it is in UNIX.C */
/* BIOSGetTime - return the current PC time */
unsigned long pascal BIOSGetTime()
{
#ifdef DOS
  unsigned long currtime;
  union REGS in, out;

  in.h.ah = 0;
  int86(0x1A, &in, &out);
  return currtime = ((unsigned long) out.x.cx << 16) | out.x.dx;
#endif
}
#endif /* UNIX */



#ifdef PALMER
static char *pcommand_str;
static int interpreting;

set_get_command(str)
  char *str;
{
  pcommand_str = str;
}
set_Is_Interpreting(is)
  int is;
{
  interpreting = is;
}
char *pget_command()
{
  return pcommand_str;
}
pis_interpreting()
{
  return interpreting;
}
#endif	/* PALMER */


char *cdecl p_get_os()
{
#ifdef DOS
  return "DOS";
#endif
#ifdef OS2
  char c;
  DosGetMachineMode(&c);
  return c ? "OS2" : "DOS";
#endif
#ifdef UNIX
  return "UNIX";
#endif
}

#ifdef UNIX
/* There is no way to get at the memory and the drives of the PC */
p_peekb(seg, off)     { return 0; }
p_peekw(seg, off)     { return 0; }
p_pokeb(seg, off, b)  { return 0; }
p_pokew(seg, off, w)  { return 0; }
p_getdrive()          { return 'C'; }
p_setdrive(drive)     { return 26; }
#else

p_peekb(seg, off)
  unsigned seg, off;
{
  char far *s;

#ifdef MSC
  FP_SEG(s) = seg;
  FP_OFF(s) = off;
#endif

#ifdef TC
  s = MK_FP(seg, off);
#endif

  return * (char far *) s;
}

p_peekw(seg, off)
  unsigned seg, off;
{
  unsigned far *s;

#ifdef MSC
  FP_SEG(s) = seg;
  FP_OFF(s) = off;
#endif

#ifdef TC
  s = MK_FP(seg, off);
#endif

  return * (unsigned far *) s;
}

p_pokeb(seg, off, b)
  unsigned seg, off;
  BYTE b;
{
  char far *s;
  BYTE oldbyte;

#ifdef MSC
  FP_SEG(s) = seg;
  FP_OFF(s) = off;
#endif

#ifdef TC
  s = MK_FP(seg, off);
#endif

  oldbyte = * (char far *) s;
  * (char far *) s = b;
  return oldbyte;
}


p_pokew(seg, off, w)
  unsigned seg, off;
  WORD w;
{
  WORD far *s;
  WORD oldword;

#ifdef MSC
  FP_SEG(s) = seg;
  FP_OFF(s) = off;
#endif

#ifdef TC
  s = MK_FP(seg, off);
#endif

  oldword = * (WORD far *) s;
  * (WORD far *) s = w;
  return oldword;
}


p_getdrive()
{
  int drive;

#ifdef DOS
  _dos_getdrive(&drive);
#endif

#ifdef OS2
  ULONG  ulDriveMap;
  DosQCurDisk(&drive, &ulDriveMap);
#endif /* OS2 */

  push(NUMBER, drive + 'A' - 1, NULL);
}

p_setdrive(int drive)
{
  int numdrives;
  int rc;

#ifdef DOS
  _dos_setdrive(toupper(drive) - 'A' + 1, &numdrives);
  push(NUMBER, numdrives, NULL);
#endif

#ifdef OS2
  rc = DosSelectDisk(toupper(drive) - 'A' + 1);
  push(NUMBER, rc, NULL);
#endif /* OS2 */
}
#endif /* UNIX */
