/****************************************************************************\
 * INTLEX.C - lexical analyzer for the macro language                       *
 *                                                                          *
 * (C) Copyright 1986   Marc Adler    All Rights Reserved                   *
 *                                                                          *
 *                                                                          *
\****************************************************************************/

#include "int.h"
#include "ytab.h"

#ifdef NEWINT
#define YYLVAL   yylval.stmt
#else
#define YYLVAL   yylval
#endif


KEYWORD ed_functions[] =
{
"append_line",  _APPLINE,
"assn_keymac",  _ASSNKEYMAC,
"backspace",    DELETE,
"bookmark",     _BOOKMARK,
"bottom",       _BOTTOM,
"brace_match",  _BRACEMATCH,
"capture",      _DEFNMACRO,
"capture_dos",  _DOSTRAP,
"change_color", _CHG_COLOR,
"change_filename",_CHG_BUFNAME,
"change_window_size", _GROW_WIN,
"chg_picknum",  _CHGPICKNUM,
"clear_mark",   _INITMARK,
"close_window", _CLWINDOW,
"colmark",      _RMARK,
"copy",         _COPY,
"ctags",        0x00, 
"cut",          _PICK_CLEAR,
"cut_append",   _PICK_NOCLE,
"delchar",      _DELCHAR,
"deleol",       _DELEOL,
"delline",      _DELLINE,
"delword",      _DELWORD,
"domacro",      _PROGRAM,
"down",         _DOWN,
"duplicate",    _DUPLINE,
"exit",         CTRL_D,
"explode_window",_EXPLODE,
"fsearch",      _FSEARCH,
"fsubst",       _FSUBST,
"gen_macro",    _GENMACRO,
"gobof",        _GOFIRSTLINE,
"gobol",        _GOBLINE,
"goeof",        _GOLASTLINE,
"goeol",        _GOELINE,
"goline",       _GOLINE,
"help",         _HELP,
"home",         _HOME,
"ignore_case",  _CHG_CASE,
"insert",       _INSCHAR,
"insline",      _INSLINE,
"left",         _LEFT,
"loadmacro",    _PROGRAM,
"mark",         _MARK,
"markgroup",    _MARKLRANGE,
"markline",     _MARKLINE,
"nextpara",     _NEXTPARA,
"nextscreen",   _NEXTSCREEN,
"nextwindow",   _GOWINDOW,
"nextword",     _NEXTWORD,
"open_vertical",_SPLITV,
"open_window",  _SPLIT,
"options",      _OPTIONS,
"os_command",   _UNIX,
"paste",        _PUT,
"play_macro",   _PLAYMACRO,
"prevpara",     _PREVPARA,
"prevscreen",   _PREVSCREEN,
"prevwindow",   _GOPREVWIN,
"prevword",     _PREVWORD,
"quote",        _QUOTE,
"readfile",     _READ,
"reedit",       _REEDIT,
"refresh",      _REFRESH,
"right",        _RIGHT,
"right_margin", _RMARGIN,
"rsearch",      _RSEARCH,
"rsubst",       _RSUBST,
"set_tabs",     _SETTABS,
"show_binding", _KEYTOFUNC,
"show_memory",  _PR_MEMORY,
"test_keys",    _TESTKEYS,
"toggle_7_bit", _SEVENBIT,
"toggle_ega",   _EGASWITCH,
"undo",         _UNDO,
"unexplode_window", _UNXPLODE,
"up",           _UP,
"version",      _VERSION,
"wordwrap",     _WORDWRAP,
"writefile",    _WRITE,
"writepick",    _WRITEBUF
};

char *primitives[] =
{
  "assign_key",
  "atoi",
  "attach_window",
  "bell",
  "block_command",
  "buffer_modified",
  "change_option",
  "chr",
  "clear_positions",
  "column_command",
  "command",
  "create_buffer",
  "create_window",
  "currbuf",
  "currchar",
  "currcol",
  "currline",
  "currlinenum",
  "date",
  "delete_buffer",
  "delete_file",
  "filename",
  "find_buffer",
  "get_buffer_modified",
  "get_key_assignment",
  "get_raw_char",
  "get_tty_char",
  "get_tty_str",
  "get_window_size",
  "getbufnum",
  "getenv",
  "index",
  "is_bof",
  "is_bol",
  "is_eof",
  "is_eol",
  "is_linemarked",
  "itoa",
  "keyboard_defaults",
  "keyboard_id",
  "keyboard_pop",
  "keyboard_push",
  "keyboard_set",
  "lastlinenum",
  "ltrim",
  "marked_col",
  "marked_line",
  "message",
  "next_buffer",
  "next_filespec",
  "repstr",
  "restore_position",
  "rtrim",
  "save_position",
  "search_string",
  "set_buffer_modified",
  "set_filespec",
  "set_window_color",
  "set_window_size",
  "setbufnum",
  "setcol",
  "setcount",
  "setcurrbuf",
  "setprompt",
  "show_buffer",
  "sprintf",
  "strcat",
  "strlen",
  "substr",
  "tabs",
  "time",
  "tonum",
  "ungetc",
};

KEYWORD Reserved[] =
{
  "break",    BREAK,
  "case",     CASE,
  "continue", CONTINUE,
  "default",  DEFAULT,
  "else",     ELSE,
  "for",      FOR,
  "goto",     GOTO,
  "if",       IF,
  "int",      INT,
  "long",     LONG,
  "return",   RETURN,
  "string",   STR,
#ifdef STRUCT
  "struct",   STRUCT,
#endif
  "switch",   SWITCH,
  "unsigned", UNSIGNED,
  "while",    WHILE
};

#define EDFUNCSIZE   (sizeof(ed_functions) / sizeof(KEYWORD))
#define RESSIZE      (sizeof(Reserved) / sizeof(KEYWORD))
#define NUM_PRIMITIVES  (sizeof(primitives) / sizeof(char *))

char PreprocChar = '#';
char *BadEOFMsg  = "Fatal Error - Unexpected EOF encountered";

int LabelsPending = NO;         /* YES if there are labels without address */
static int InDeclaration = NO;  /* YES between a type like 'int' and the ';' */
int IsNewSymbol;                /* was the last name not known before? */
int AtEndOfFile = NO;           /* YES if all of the source has been read */
int InParamList = NO;           /* YES from the name of a function to the ')' */
int InParamDecls = NO;          /* and from there to the '{' */

static int LastToken = 0, TokenBefore = 0;      /* the last two */
static int next_token();

/* yylex - gives the next token to yyparse() */
yylex()
{
  int token = next_token();

  TokenBefore = LastToken;
  return LastToken = token;
}

/* behind_unary_minus - is the last token a minus with nothing to its left */
/*   from which it could be subtracted?                                    */
static int behind_unary_minus()
{
  if (LastToken != '-')
    return(NO);
  switch (TokenBefore)
  {
    case NUMBER :  case STRING :  case NVAR :  case UNVAR :  case LVAR :
    case ULVAR  :  case SVAR   :  case INC  :  case DEC   :
    case ')'    :  case ']'    :
      return(NO);
  }
  return(YES);
}

/* directive_name - reads up to the name behind a directive and returns the */
/*   first character of that. It must be on the same line.                  */
static int directive_name(directive)
  char *directive;
{
  int  c, c2;
  char msg[80];

  for (;;)
  {
    while ((c = ngetc()) != '\n' && c != EOF && isspace(c))  ;
    if (c != '/')
      break;
    if ((c2 = ngetc()) != '*')
    {
      nungetc(c2);
      break;
    }
    eat_comment();
  }
  if (c == '\n' || c == EOF)
  {
    sprintf(msg, "there is no name behind #%s", directive);
    execerror(msg, NULL);
  }
  return(c);
}

/* get_file_name - reads the name behind an #include, without its quotes */
static get_file_name(buf)
  char *buf;
{
  int  c, close;
  char *s;

  c = directive_name("include");
  if (c != '"' && c != '<')
  {
    nungetc(c);
    get_token(buf);
    return;
  }
  close = (c == '<') ? '>' : '"';
  for (s = buf;  (c = ngetc()) != close;  *s++ = c)
  {
    if (c == '\n' || c == EOF)
      execerror("the name behind #include has no closing quote", NULL);
    if (s >= buf + MAXCHARS - 1)
      execerror("the name is too long", NULL);
  }
  *s = '\0';
  if (s == buf)
    execerror("there is no name behind #include", NULL);
}

/* next_token - lexical analyzer used by yylex(). */
static int next_token()
{
  int  c;
  int  num;
  char buf[MAXCHARS], lowbuf[MAXCHARS], *p;
  int  sym;
  LABELINFO *lbl, *LabelLookup();
  unsigned xtoi();
  extern int bp, GlobalsOn;
  int  tokpos;          /* the place of the token in the put-back buffer */

start:
  /* span whitespace && non ascii characters */
  if ((c = eat_whitespace()) == EOF)
  {
    AtEndOfFile = YES;
    return (0);
  }
  if (c == '\0')                /* the parser would take it for the end */
    execerror("there is a null character in the source", NULL);
  tokpos = bp + 1;
  define_done(tokpos);

  if (c == PreprocChar)
  {
    nungetc(get_alpha_token(buf));
    if (!strcmp(buf, "define"))
    {
      char expansion[MAXCHARS];
      int  c2, quote = 0;       /* the quote of the string we are in */

      c = directive_name("define");
      nungetc(c);
      if (!iscsym(c))
        execerror("there is no name behind #define", NULL);
      nungetc(get_alpha_token(buf));     /* get the macro token */
      /* and the expansion, which may be empty but is on the same line */
      while ((c = ngetc()) != '\n' && c != EOF && isspace(c))  ;
      for (p = expansion;  c != '\n' && c != EOF;  c = ngetc())
      {
        /* A comment counts as a blank. It may end on a later line. */
        if (c == '/' && !quote)
        {
          if ((c2 = ngetc()) == '*')
          {
            eat_comment();
            c = ' ';
          }
          else
            nungetc(c2);
        }
        else if (quote && c == '\\')      /* the next one is no quote */
        {
          if (p < expansion + MAXCHARS - 1)
            *p++ = c;
          if ((c = ngetc()) == '\n' || c == EOF)
            break;
        }
        else if (c == quote)
          quote = 0;
        else if (!quote && (c == '"' || c == '\''))
          quote = c;
        if (p < expansion + MAXCHARS - 1)
          *p++ = c;
      }
      *p = '\0';
      define_install(buf, expansion);    /* install it */
    }
    else if (!strcmp(buf, "include"))
    {
      get_file_name(buf);
      include_file(buf);
    }
    else
    {
      char msg[MAXCHARS + 40];
      sprintf(msg, "unknown directive #%s", buf);
      execerror(msg, NULL);
    }
    goto start;
  }

  /* check for a numerical constant */
  if (isdigit(c))
  {
    int ishex = NO;

    if (c == '0')
      if ((c = ngetc()) == 'x' || c == 'X')
      {
        ishex = YES;
        goto getnum;
      }

    nungetc(c);
getnum:
    for (p = buf;  p < buf + MAXCHARS - 1;  *p++ = c)
    {
      c = ngetc();
      if (ishex && !isxdigit(c) || !ishex && !isdigit(c))
        break;
    }
    *p = '\0';
    nungetc(c);
    /* 2147483648 is allowed as it is needed with a minus, but it is stored */
    /* as a negative number, so it must not be subtracted from another one  */
    for (p = buf;  *p == '0' && p[1];  p++)  ;
    if (ishex && !*buf)
      execerror("there are no digits behind 0x", NULL);
    if (ishex ? strlen(p) > 8 : strlen(p) > 10 || strtoul(p, NULL, 10) >
                                2147483647UL + behind_unary_minus())
    {
      char msg[MAXCHARS + 40];
      sprintf(msg, "the number %s%s is too large", (ishex) ? "0x" : "", buf);
      execerror(msg, NULL);
    }
    num = (ishex) ? xtoi(buf) : (int) strtoul(buf, NULL, 10);

n:  if ((sym = litlookup(NUMBER, num, NULL)) == 0)
      YYLVAL = install(NULL, NUMBER, num, NULL);
    else
      YYLVAL = sym;
    return(NUMBER);
  }

  if (c == '\'')
  {
    num = ngetc();    /* get the character     */
    if (num == '\\')  /* escaped character     */
      num = esc(ngetc());
    if (ngetc() != '\'')             /* get the closing quote */
      execerror("missing ' behind a character", NULL);
    goto n;           /* install it as a number*/
  }

  /* check for a string constant */
  if (c == '"') {
    for (p = buf;  (c = ngetc()) != '"';  *p++ = c)
    {
      if (c == '\n' || c == EOF) {
        sprintf(buf, "missing quote in line %d", linectr);
        execerror(buf, NULL);
      }
      if (c == '\0')
        execerror("there is a null character in the source", NULL);
      if (p >= buf+MAXCHARS-1)
        execerror("the string is too long", NULL);
      if (p > buf && p[-1] == '\0')     /* the rest would be lost */
        execerror("there is text behind a \\0 in the string", NULL);
      if (c == '\\')
        c = esc(ngetc());  /* may have '\b', '\n', '\t' or '\nnn' */
    } /* for */
    *p = '\0';
    if ((sym = litlookup(STRING, 0, buf)) == 0)
      YYLVAL = install(NULL, STRING, 0, strsave(buf));
    else
      YYLVAL = sym;
    return (STRING);
  }

  /* check for a variable name or reserved word */
  if (iscsym(c))
  {
    DEFSYM *defsym, *check_define();

    nungetc(c);
    c = get_alpha_token(buf);
    nungetc(c);

    /* Do not expand a name within its own expansion, which would never end */
    if ((defsym = check_define(buf)) != NULL && defsym->base < 0)
    {
      defsym->base = bp;
      nungets(defsym->expansion);
      goto start;
    }

    /* See if we have a label. If we do, process it. */
    strcpy(lowbuf, buf);    strlower(lowbuf);
    if ((c = eat_whitespace()) == ':' && strcmp(lowbuf, "default"))
    {
      extern LABELINFO *LabelInstall(), *LabelLookup();
      if ((lbl = LabelLookup(buf)) == NULL)     /* first instance */
        lbl = LabelInstall(buf, -1);            /* add it to label list */
      else if (lbl->addr != (-1))               /* Defined already */
        execerror("Label multiply defined");
      /* The parser may still have to finish the statement before this one, */
      /* so the address is only known when it takes the token which follows. */
      lbl->addr = LABEL_PENDING;
      LabelsPending = YES;
      goto start;
    }
#ifdef STRUCT
    else if (c == '.')                  /* we have a structure member "x.y" */
    {
      char *s, name[2*MAXCHARS + 40];
      s = buf + strlen(buf);
      *s++ = '.';                       /* append the "." */
      if (s >= buf + MAXCHARS)
        execerror("the name is too long", NULL);
      c = get_name(s, (int) (buf + MAXCHARS - s));    /* get the member name */
      nungetc(c);
      
      sprintf(name, "%s is not in a struct", buf);
      if ((YYLVAL = member_lookup(buf)) <= 0)
        execerror(name, NULL);
      return (Symtab[YYLVAL].type);
    }
#endif /* STRUCT */
    else                /* Next symbol not ':' - not a label */
      nungetc(c);

    /* Ugh!!! Should we translate ALL alphanumeric strings to lower and */
    /* let the user not worry about case sensitivity? Let's just do it  */
    /* on pre-defined symbols (reserved words, primitive, ed functions) */
    strcpy(lowbuf, buf);    strlower(lowbuf);

    if ((c = check_reserved_word(lowbuf, Reserved, RESSIZE)) >= 0)
    {
      c = Reserved[c].val;
      if (c == STR || c == INT || c == UNSIGNED || c == LONG ||
          c == STRUCT)
        InDeclaration = YES;
      return(c);
    }
    if ((c = check_reserved_word(lowbuf, ed_functions, EDFUNCSIZE)) >= 0)
    {
      YYLVAL = ed_functions[c].val;       /* we have an editor function */
      return(EDFUNCTION);
    }
    if ((c = find_primitive(lowbuf)))     /* do we have an editor primitive? */
    {
      YYLVAL = c;
      return(PRIMITIVE);
    }
    /* A parameter or a local hides the global with the same name */
    if (InParamList || InDeclaration && !GlobalsOn)
      sym = local_lookup(buf);
    else
      sym = ylookup(buf);
    IsNewSymbol = (sym == 0);
    if (sym == 0)                         /* assume we have a variable */
      YYLVAL = install(buf, NVAR, 0, NULL);   /* declare it as an NVAR */
    else
      YYLVAL = sym;          /* already declared - return ptr to symtab */
    return (Symtab[YYLVAL].type);
  }

  /* check for an operator, or other character */
  switch (c) {
    case '>' :  return (follow2('=', GE, '>', RSHIFT, GT));
    case '<' :  return (follow2('=', LE, '<', LSHIFT, LT));
    case '=' :  return (follow('=', EQ, '='));
    case '!' :  return (follow('=', NE, NOT));
    case '|' :  return (follow('|', OR, BITOR));
    case '&' :  return (follow('&', AND,'&'));
    case '/' :  if ((c = ngetc()) == '*')
                {
                  eat_comment();
                  goto start;
                }
                else if (c == '=')
                  return(DIV_ASSN);
                else
                {
                  nungetc(c);
                  return('/');
                }
    case '+' :  return(follow('=', ADD_ASSN, '+'));
    case '-' :  return(follow('=', SUB_ASSN, '-'));
    case '*' :  return(follow('=', MUL_ASSN, '*'));
    case '%' :  return(follow('=', MOD_ASSN, '%'));
    case '~' :  return (BITNOT);
    case '^' :  return (BITXOR);
    case ')' :  if (InParamList)
                  InParamDecls = YES;
                InParamList = NO;    return (c);
    case '{' :  InParamDecls = NO;   return (c);
    case ';' :  InDeclaration = NO;  return (c);
    default  :  return (c);
  }
}

/* get_label_name - reads the name behind a goto. The parser has not read a */
/*   token there, so comments and #defines have to be handled here.         */
get_label_name(buf)
  char *buf;
{
  DEFSYM *defsym, *check_define();
  extern int bp;
  int  c, c2;

  for (;;)
  {
    c = eat_whitespace();
    define_done(bp + 1);
    if (c == '/')
    {
      if ((c2 = ngetc()) == '*')
      {
        eat_comment();
        continue;
      }
      nungetc(c2);
    }
    if (c == EOF || !iscsym(c))
      execerror("goto needs the name of a label", NULL);
    nungetc(c);
    nungetc(get_alpha_token(buf));
    if ((defsym = check_define(buf)) == NULL || defsym->base >= 0)
      return;
    defsym->base = bp;
    nungets(defsym->expansion);
  }
}

get_token(buf)
  char *buf;
{
  register char *s, *limit;
  register int  c;

  nungetc(eat_whitespace());

  limit = buf + MAXCHARS - 1;
  for (s = buf;  s < limit && (c=ngetc()) != EOF && !isspace(c);  *s++ = c) ;
  *s = '\0';

  if (c == EOF)
    yyerror(BadEOFMsg);
  return(c);
}

get_alpha_token(buf)
  char *buf;
{
  return get_name(buf, MAXCHARS);
}

/* get_name - reads a name into buf, which has room for 'size' characters */
get_name(buf, size)
  char *buf;
  int  size;
{
  register char *s, *limit;
  register int  c;

  nungetc(eat_whitespace());

  limit = buf + size - 1;
  for (s = buf;  (c=ngetc()) != EOF && iscsym(c);  *s++ = c)
    if (s >= limit)
      execerror("the name is too long", NULL);
  *s = '\0';

  if (c == EOF)
    yyerror(BadEOFMsg);
  return(c);
}

/* eat_whitespace - reads the input file while blanks, tabs & newlines */
/*                  Returns the next non-white character.              */
int eat_whitespace()
{
  register int c;

  /* span whitespace && non ascii characters */
  while (isspace(c = ngetc()) && c != EOF)  ;
  return(c);
}

/* xtoi - converts a hex string to an unsigned integer */
unsigned xtoi(xstr)
  char *xstr;
{
  unsigned sum = 0;
  register c;
  
  while ((c = *xstr++) && isxdigit(c))
  {
    c = (isalpha(c)) ? (toupper(c) - 'A' + 10) : (c - '0');
    sum = (sum << 4) + c;
  }
  return sum;
}

/* strlower - makes a string all lower case */
strlower(str)
  char *str;
{
  register char *s;

  for (s = str;  *s;  s++)
    *s = tolower(*s);
}

/* eat_comment - gobbles up a C style comment */
eat_comment()
{
  register int c;
#ifdef UNIX
  extern void *CurrFileInfo;
  extern char *source_name();
  void *file = CurrFileInfo;
  int  line  = linectr;
  char name[MAXCHARS];

  strncpy(name, source_name(), MAXCHARS - 1);
  name[MAXCHARS - 1] = '\0';
#endif

  while ((c = ngetc()) != EOF)
#ifdef UNIX
    if (CurrFileInfo != file)   /* an #include file ended in the comment */
      break;
    else
#endif
    if (c == '*')
      if ((c = ngetc()) == '/')   /* we got the end of comment */
        break;
      else
        nungetc(c);

#ifdef UNIX
  if (c != '/' || CurrFileInfo != file)
  {
    char msg[MAXCHARS + 80];
    sprintf(msg, "the comment which starts in %s(%d) has no end", name, line);
    execerror(msg, NULL);
  }
#endif
}

/* esc - returns the actual value of an escaped character */
esc(c)
  register int c;
{
  if (isdigit(c))       /* '\nnn', a decimal code of up to three digits */
  {
    int i, sum = c - '0', n = (c == '0') ? 3 : 2;

    /* This used to drop the first digit, so that people wrote \0nnn: */
    /* a zero may have three more.                                     */
    for (i = 0;  i < n && isdigit(c = ngetc());  i++)
      if (sum * 10 + c - '0' > 255)
        break;
      else
        sum = sum * 10 + c - '0';
    if (i < n)
      nungetc(c);
    return(sum);
  }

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

/* follow - returns YES if the next character on the input stream is 'yesc' */
follow(c, yesc, noc)
  int c, yesc, noc;
{
  int c2 = ngetc();

  if (c2 == c)
    return(yesc);

  /* Special case for "++" and "--" */
  if (noc == '+' && c2 == '+')
    return(INC);
  if (noc == '-' && c2 == '-')
    return(DEC);

  nungetc(c2);      /* put the 'bad' character back on the input stream */
  return(noc);
}

/* follow2 - returns YES if the next character on the input stream is 'yesc' */
follow2(c1, c1token, c2, c2token, noc)
{
  int ch = ngetc();

  if (ch == c1)
    return(c1token);
  if (ch == c2)
    return(c2token);

  nungetc(ch);      /* put the 'bad' character back on the input stream */
  return(noc);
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

/* find_primitive - does a linear search through the primitive list */
int find_primitive(name)
  char *name;
{
  register int i;

  for (i = 0;  i < NUM_PRIMITIVES;  i++)
    if (!strcmp(primitives[i], name))
      return(i+1);          /* add 1 so we can't return 0 on success */
  return(0);
}


/**************************************************************************/

#define GETBUFSIZE 100
#ifdef UNIX
int  *getbuf;    /* ints, so that EOF and character 255 stay distinct */
#else
char *getbuf;    /* for putting back chars on the input stack */
#endif
int  MAXBP;      /* max memory allocated to getbuf */
int  bp = -1;    /* current position in getbuf     */

char yylinebuf[256];
char *yytext = yylinebuf;

#ifndef UNIX
char *RE_ALLOC();
#endif


/* init_getbuf - alloc's an area to receive push-backed characters */
init_getbuf()
{
#ifdef UNIX
  getbuf = (int *) emalloc((MAXBP = GETBUFSIZE) * sizeof(int));
#else
  getbuf = emalloc(MAXBP = GETBUFSIZE);
#endif
}

/* nungetc - pushes on char onto the input stack */
nungetc(c)
  int  c;
{
  if (++bp >= MAXBP)                    /* out of stack space  */
#ifdef UNIX
  {
    if ((getbuf = (int *) realloc(getbuf, (MAXBP <<= 1) * sizeof(int))) == NULL)
      execerror("Out of memory", NULL);
  }
#else
    getbuf = RE_ALLOC(getbuf, &MAXBP);  /* get some more space */
#endif
  getbuf[bp] = c;                       /* and push the char   */
}


/* nungets - pushes a string back onto the input stack */
nungets(s)
  register char *s;
{
  register char *t;

  for (t = s + strlen(s) - 1;  t >= s;  nungetc(*t--))  ;
}

/* ngetc - this is the main routine which reads in characters */
#ifdef UNIX
int LastFileChar = '\n';       /* last character read from the current file */

/* This version reads one character at a time, so lines can have any length, */
/* the text after an #include is not read ahead of the included file, and    */
/* the last line does not need a linefeed. DOS line ends are accepted.       */
ngetc()
{
  int c;
  extern int dumptext;

  if (bp >= 0)
    return getbuf[bp--];

  while (ifd != NULL)
  {
    if (LastFileChar == '\n')
      yytext = yylinebuf;       /* starting a new line */

    while ((c = getc(ifd)) == '\r')  ;
    if (c == EOF || c == 0x1A)  /* end of file, or a DOS end-of-file mark */
    {
      if (LastFileChar != '\n')
        return LastFileChar = '\n';
      pop_file();
      continue;
    }

    if (LastFileChar == '\n')
      linectr++;
    if (yytext < yylinebuf + sizeof(yylinebuf) - 1)
      *yytext++ = c;
    *yytext = '\0';
    if (dumptext && c == '\n')
      printf("%d: %s", linectr, yylinebuf);
    return LastFileChar = c;
  }
  return EOF;
}
#else
ngetc()
{
  register c;
  static   int firsttime = 1;
  static   int last_c = 0;
  extern   int dumptext;

  if (firsttime)
  {
    if (!fgets(yytext = yylinebuf, sizeof(yylinebuf), ifd))
      goto got_eof;
    firsttime = 0;
    if (dumptext)
    {
      yywhere();
      printf("%s", yylinebuf);
    }
  }

  if (bp >= 0)
    c = getbuf[bp--];
  else if ((c = *yytext++) == '\n')
  {
    if (!fgets(yytext = yylinebuf, sizeof(yylinebuf), ifd))
      goto got_eof;
    linectr++;
    if (dumptext)
    {
      yywhere();
      printf("%s", yylinebuf);
    }
  }

  if (c == EOF)
  {
got_eof:
    firsttime = 1;
    /*
      If the file ended without a terminating linefeed, then put one there!
    */
    if (last_c != '\n')
    {
      c = '\n';
      linectr++;
    }
    else
      c = pop_file() ? ngetc() : EOF;
  }
  return last_c = c;
}

/* RE_ALLOC - allocates more space for a character array. The  */
/*            new max size of the array, which is old max * 2. */
char *RE_ALLOC(oldbuf, newmax)
  char *oldbuf;
  int  *newmax;
{
  char *newbuf;
  int newsize;

  newbuf = emalloc(newsize = (*newmax) << 1);
  strncpy(newbuf, oldbuf, *newmax);
  free(oldbuf);
  *newmax = newsize;
  return (newbuf);
}
#endif /* UNIX */
