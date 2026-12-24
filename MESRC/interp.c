/***************************************************************************\
* INTERP.C - driver for the macro program interpreter. Reads and interprets *
*           a compiled ".exm" file created by the macro program compiler.   *
*                                                                           *
* (C) Copyright 1986   Marc Adler    All Rights reserved                    *
\***************************************************************************/

#include "int.h"
#include "defs.h"
#include <setjmp.h>

#define NSTACK  64

/* important - if you change the grammar, then make sure that the */
/*     ordering of the relational ops is EQ, NE, GT, GE, LT, LE   */
#define IS_OP_RELATIONAL(op)    (op >= EQ && op <= LE)

DATUM stack[NSTACK];
int   stacksp = 0;
int   Oldstacksp = 0;

PROG   *Prog2;
SYMBOL *Symtab2;

int   Is_Interpreting = NO;     /* how deep the macro calls are nested */
char  IsReturning     = 0;
char  IsBreaking      = NO;
BOOLEAN bHookStatusHelp = FALSE;
extern char insmode, putting, GetRawInput, OnStatusLine, ClrToEOL, SplittingVertically;
extern BOOLEAN IsUndoing;
extern int  PromptInsmode;
jmp_buf intjmp;
static char TopInsmode;         /* insmode when the outermost macro began */
static int  NewInsmode = -1;    /* what a macro has set the option "in" to, or -1 */

PROGDEF *Programs = NULL;
PROGDEF *Hooks[MAXHOOKS];
char HookBusy[MAXHOOKS]; /* YES while the hook is being run */
static int  CurrHook = -1;      /* the innermost hook which is being run */

#ifdef UNIX
#define MAXCALLS  1000          /* a macro may call itself this deep */
#endif


pascal LoadMacro()
{
  SYMBOL  *savesymtab;
  PROG    *saveprog;

  /* If we are already doing a macro and we get a "loadmacro()" call, */
  /* then read_prog() will create a new Prog2 and a new Symtab2. We   */
  /* need to save the addresses of the current Prog2 and Symtab2.     */
  if (Is_Interpreting)
  {
    savesymtab = Symtab2;
    saveprog   = Prog2;
  }

  interpret(NO, NULL);

  if (Is_Interpreting)
  {
    Symtab2 = savesymtab;
    Prog2   = saveprog;
  }
}


/* load_default_macros - done at startup. Searches the MEMACROS environment */
/*             variable for a list of macro names, and loads in each macro. */
pascal load_default_macros()
{
  char *macros = getenv("MEMACROS");
  char *macname;

  if (macros == NULL)  return;
  macname = emalloc(strlen(macros) + 1);
  
  while ((macros = env_parse(macros, macname)) != NULL)
    interpret(YES, macname);
  free(macname);
}


/* run_command - executes an editor command by its index. The words in args are */
/*   its arguments, which are put back as do_edfunc() does.                    */
static run_command(edfunc, args)
  int  edfunc;
  char *args;
{
  extern int bp;
  int  base    = bp;
  int  exiting = IS_STATE(EXITING);
  char *delimiters = ";, \t";          /* as in env_parse() */
  char *s;

  CheckCommand(EdFunctions[edfunc].keynum);

  /* The first one must be on top, so begin with the last one */
  while (args && *args)
  {
    s = args + strlen(args);
    while (s > args && strchr(delimiters, s[-1]))
      *--s = '\0';
    while (s > args && !strchr(delimiters, s[-1]))
      s--;
    if (*s)
      PushArg(s);
    *s = '\0';
  }

  (*EdFunctions[edfunc].funcaddr)();
  if (exiting || !IS_STATE(EXITING))    /* exit() needs them later */
    DropArgs(base);
}


/* interpret - loads a .exm file in for later execution, or executes an */
/*  already loaded program. This is also called from main() if the user */
/*  specified the "-l<prog>" (load prog) argument on the command line.  */
pascal interpret(starting_up, pname)
  int  starting_up;          /* YES if called from main(), NO otherwise */
  UCHAR *pname;      /* the name of the program to load in      */
{
  char    progname[MAXCHARS + 8], cmdline[MAXCHARS + 40];
  PROGDEF *p;
  MY_FILE *f;
  int     edfunc;
  char    *args;

  if (!starting_up)             /* prompt the user for the program name */
  {
    if (!getarg(cmdline, "Program name : ", MAXCHARS) || !*cmdline)
      return;
  }
  else
  {
    strncpy(cmdline, pname, MAXCHARS - 1);
    cmdline[MAXCHARS - 1] = '\0';
  }

  /* env_parse() would take blanks in front for an empty name */
  for (args = cmdline;  *args == ' ' || *args == '\t';  args++)  ;
  memmove(cmdline, args, strlen(args) + 1);
  if (!starting_up && !*cmdline)
    return;

  args = env_parse(cmdline, progname);  /* extract the macro name */

  /* If the program was already loaded, then execute it */
  if ((p = find_program(progname)) != NULL)
  {
    do_maccall(cmdline, 0, 0);
    if (CurrWindow)            /* there is none yet in an init() */
      refresh();
    DrawAllWindows();
    cursize();                 /* in case we messed the cursor thru a macro */
  }
  else
  {
    strcat(progname, ".exm");
    /* Use sysfile_open to search current dir & whole DOS path       */
    if ((f = sysfile_open(progname, O_RDONLY | O_BINARY)) == NULL)
    {
      /* If we can't find the macro file, then there is the possibility */
      /* that we want to call an editor primitive like "delline". Check */
      /* to see if the progname was really an editor function, & run it.*/

      drop_extension(progname);
      if ((edfunc = find_cmd_name(progname)) >= 0)
        if (starting_up)
        {
          CheckCommand(EdFunctions[edfunc].keynum);
          (*EdFunctions[edfunc].funcaddr)();
        }
        else
          run_command(edfunc, args);
      else if (!strcmp(progname, "insert") && !starting_up)
      {                         /* not a command, as it has no key */
        NeedWindow();
        InsertString(args ? args : "", YES);
      }
      else
        if (!starting_up)
        {
          sprintf(cmdline, "Can't open macro file [%s]", progname);
          execerror(cmdline);
        }
        else
        {                       /* there is no command loop to return to yet */
          sprintf(cmdline, "Can't open macro file [%s]", progname);
          err(cmdline);
        }
    }
    else
      read_prog(progname, f);        /* use file desciptor for speed */
  }
}


/* ExecUserMacro - called by CommandDispatch() when it detects that the */
/*             keystroke that the user pressed is bound to a user macro */
pascal ExecUserMacro(p)
  PROGDEF *p;
{
  register int count = GlobalCount;

  if (p)
  {
    while (count-- > 0)
      exec_prog(p);
    refresh();
    DrawAllWindows();
  }
}

DATUM *pascal HookRun(event)
  int  event;
{
  PROGDEF *p;
  DATUM   *d;
  int     save_stacksp = stacksp;
  int     save_hook = CurrHook;

  /* What a hook does must not start the same hook again */
  if (event >= 0 && event < MAXHOOKS && !HookBusy[event] && (p = Hooks[event]))
  {
    HookBusy[CurrHook = event] = YES;
    if (event == EVENT_STATUSHELP)
      bHookStatusHelp = TRUE;
    d = exec_prog(p);
    /*
      Re: the status help hook. The hook function must return like this :
        string szArg;
        .....
        return szArg;

      When we return from the interpreter, stack[stacksp-1] has szArg.
    */
    if (event == EVENT_STATUSHELP)
      d = (stacksp >= save_stacksp) ? &stack[stacksp-1] : NULL;
    stacksp = save_stacksp;     /* drop what the hook may have returned */
    bHookStatusHelp = FALSE;
    HookBusy[event] = NO;
    CurrHook = save_hook;
    return d;
  }
  else
    return NULL;
}

HookCreate(event, progname)
  int  event;
  UCHAR *progname;
{
  PROGDEF *p;

  /* init is freed when it has been run */
  if (event >= 0 && event < MAXHOOKS && strcmp(progname, "init") &&
      (p = find_program(progname)))
    Hooks[event] = p;
}

HookDelete(event)
  int  event;
{
  if (event >= 0 && event < MAXHOOKS)
    Hooks[event] = NULL;
}

/* KeepInsmode - the option "in" was set, maybe by a macro, which must not */
/*   put the old insert mode back when it ends                             */
KeepInsmode()
{
  if (Is_Interpreting)
    TopInsmode = NewInsmode = insmode;
}

/* InterpReset - called when a macro is left by a longjmp, which skips the */
/*   places where these are set back                                       */
pascal InterpReset()
{
  if (Is_Interpreting)
    insmode = TopInsmode;       /* as at the normal end of a macro */
  else if (PromptInsmode >= 0)
    insmode = PromptInsmode;    /* a prompt has its own mode */
  PromptInsmode = NewInsmode = -1;
  GetRawInput = OnStatusLine = Highlite = ClrToEOL = NO;
  putting = SplittingVertically = NO;
  IsUndoing = bHookStatusHelp = FALSE;
  Is_Interpreting = NO;         /* Enable message printing */
  stacksp = Oldstacksp = 0;
  ShowPrompts = YES;
  GlobalCount = 1;              /* the next key must not be repeated */
  memset(HookBusy, NO, sizeof(HookBusy));
  CurrHook = -1;
  ReplayReset();
  SubstReset();
  DropArgs(-1);

  /* The user must not type into a buffer which is not on the screen */
  if (CurrWindow && CurrWindow->buffer && CurrBuffer != CurrWindow->buffer)
  {
    CurrWindow->buffer->window = CurrWindow;
    set_currbuf(CurrWindow->buffer->buf_id);
  }
}

/* is_number - is there a number, maybe with a minus, and nothing else? */
static int is_number(s)
  char *s;
{
  if (*s == '-')
    s++;
  if (!*s)
    return(NO);
  while (isdigit(*s))
    s++;
  return(*s == '\0');
}

/* do_maccall - called by express() when a macro calls another macro */
pascal do_maccall(cmdline, funccode, nargs)
  UCHAR *cmdline;
  int     funccode;     /* symtable index to the name of the func to call */
  int     nargs;
{
  register int i, symoffset;
  char    progname[MAXCHARS], *pname;
  PROGDEF *p;
  SYMBOL  *newsymtab;
  static char *arg = NULL;

  /* The reason what we don't make arg[] an automatic variable in that we */
  /* can possibly get into stack overflow trouble                         */
  if (!arg)
    arg = emalloc(MAXCHARS);

  if (cmdline)
  {
    pname = env_parse(cmdline, progname);
    for (nargs = 0;  (pname = env_parse(pname, arg));  nargs++)
      if (is_number(arg))
      {
        long n = atol(arg);
        if (n == (int) n)
          push(NUMBER, (int) n, NULL);
        else
          push(LONG, 0, (char *) n);
      }
      else
        push(STRING, 0, arg);
  }
  else
    strcpy(progname, Symtab2[funccode].name);

  /* If the function is not a user-defined macro, then maybe it's a C func */
  if ((p = find_program(progname)) == NULL)
    return Cfunc_call(progname, nargs);

  newsymtab = p->symtab;
  symoffset = p->symtab_offset;

  /* Pop the arguments off the stack & assign them to the parameters. */
  /* Behind the parameters are the locals and constants, so drop any  */
  /* arguments for which there is no parameter.                       */
  for (i = nargs - 1;  i >= 0;  i--)
  {
    DATUM *d = pop();
    if (i < p->numparams)
      setvar(&newsymtab[symoffset+i], d);
  }

  /* Recursively call the executor with a pointer to the macro to execute.  */
  exec_prog(p);
  return YES;
}


/* exec_prog - execute program p */
DATUM *pascal exec_prog(p)
  PROGDEF *p;
{
  char    save_insmode;
  int     save_new;
  SYMBOL  *savesymtab;
  PROG    *saveprog;
  int     ostacksp;
  int     top_level_call = (Is_Interpreting == 0);
  DATUM   *d;
#ifdef PALMER
  static  inCOMMAND_EVENT; 
#endif

#ifdef UNIX
  if (Is_Interpreting >= MAXCALLS)
    execerror("Macro calls are nested too deep");
#endif

  /* We need to save the current symtable and code array in case  */
  /* we call "domacro(m)" where m is in a different file.         */
  savesymtab = Symtab2;
  saveprog   = Prog2;
  save_insmode = insmode;    /* save the state of the insert mode  */
  save_new     = NewInsmode;
  NewInsmode   = -1;

  if (top_level_call)
  {
    TopInsmode = (PromptInsmode >= 0) ? PromptInsmode : insmode;
    ShowPrompts = NO;
    if (bHookStatusHelp != TRUE)  /* accept() has pushed an argument */
      stacksp = 0;               /* initialize the stack pointer   */
    ostacksp = 0;
  }
  else
    ostacksp = Oldstacksp;

  /* The function may only take what it has put on the stack itself, and the */
  /* argument of accept()                                                   */
  Oldstacksp = (bHookStatusHelp == TRUE) ? stacksp - 1 : stacksp;

  Prog2   = p->first_stmt;   /* set the global Prog & Symtab variables */
  Symtab2 = p->symtab;

#ifdef PALMER
#ifdef NOTDEF
  set_Is_Interpreting(Is_Interpreting);
  
  if (Hooks[10] != p) 
  { 
    set_get_command(p->progname);
    if (!inCOMMAND_EVENT)
    {
      inCOMMAND_EVENT++;
      HookRun(10);
      inCOMMAND_EVENT--; 
    }
  } 
#endif
#endif
         
  Is_Interpreting++;         /* let the editor know we're in a macro   */

  /*
    Since the arg was pushed on the stack by accept(), we must pop it here.
    Do this only the first time we get here (use bHookStatusHelp as a flag).
  */
  if (bHookStatusHelp == TRUE)
  {
    d = pop();
    if (p->numparams > 0)
      setvar(&Symtab2[p->symtab_offset], d);
    bHookStatusHelp++;
  }

  d = express(p->stmt_offset);
  Is_Interpreting--;         /* restore everything to normal           */

  /* Restore the environment */
  if (top_level_call)
  {
    ShowPrompts = YES;
    sync_window();           /* the user must see the buffer he types into */
  }
  Oldstacksp = ostacksp;
  /* command(210) lasts until the macro ends, but the option stays, also */
  /* when the macros which have called this one end                       */
  if (NewInsmode < 0)
  {
    insmode = save_insmode;
    NewInsmode = save_new;
  }
  else
    insmode = NewInsmode;
  if (top_level_call)
  {
    if (NewInsmode >= 0)
      cursize();
    NewInsmode = -1;
  }
  Symtab2 = savesymtab;
  Prog2   = saveprog;
  return d;
}


/************************** EXPRESSION EVALUATOR ***************************/

#define IS_LONG(d)   ((d)->type == LONG || (d)->type == UNSIGNED+LONG)
#define IS_NUMERIC(d) ((d)->type == NUMBER || IS_LONG(d))
#define LONGVAL(d)   (IS_LONG(d) ? (d)->u_num.lval : (long) (d)->u_num.nval)

/* datum_text - returns the string, or writes the number into nbuf */
static char *datum_text(d, nbuf)
  DATUM *d;
  char  *nbuf;
{
  if (d->type == STRING)
    return (d->sval) ? d->sval : "";
  nbuf[0] = '\0';
  if (d->type == NUMBER)
    sprintf(nbuf, "%d", d->u_num.nval);
  else if (IS_LONG(d))
    sprintf(nbuf, (d->type == LONG) ? "%ld" : "%lu", d->u_num.ulval);
  return nbuf;
}

/* datum_true - a number is true unless it is 0, and a string unless it is "". */
/*   An address is always true.                                               */
static int datum_true(d)
  DATUM *d;
{
  return (d->type == NUMBER && d->u_num.nval ||
          IS_LONG(d) && d->u_num.lval ||
          d->type == ADDR ||
          d->type == STRING && d->sval && d->sval[0]);
}

/* datum_index - returns the subscript, which must be 1 or more */
static int datum_index(d)
  DATUM *d;
{
  int   index;

  index = (d->type == STRING) ? atoi(d->sval) :
          (d->type == NUMBER) ? d->u_num.nval :
          (IS_LONG(d) && d->u_num.lval > 0) ?
                (int) min(d->u_num.lval, 0x7FFFFFFFL) : 0;
  index_check(index);
  return index;
}

/* shift - C does not say what happens if n is negative or too large; here */
/*   all the bits are shifted out then                                     */
static long shift(op, a, n, bits, uns)
  int  op, bits, uns;
  long a, n;
{
  if (n < 0 || n >= bits)
    return (op == RSHIFT && !uns && a < 0) ? -1 : 0;
  if (op == LSHIFT)
    return (long) ((unsigned long) a << n);
  return (uns) ? (long) ((unsigned long) a >> n) : a >> n;
}

#ifdef UNIX
/* long_op - does an operation with at least one long. Returns NO if 'op' */
/*   isn't one. For the operators with one operand, d1 is the same as d2. */
static int long_op(op, d1, d2)
  int   op;
  DATUM *d1, *d2;
{
  long a = LONGVAL(d1), b = LONGVAL(d2), r;
  unsigned long ua = a, ub = b;
  int  uns = (d1->type == UNSIGNED+LONG || d2->type == UNSIGNED+LONG);
  int  is_truth = YES;          /* is the result 0 or 1, thus an int? */

  switch (op)
  {
    case EQ  :  r = (a == b);                    break;
    case NE  :  r = (a != b);                    break;
    case LT  :  r = uns ? (ua <  ub) : (a <  b); break;
    case LE  :  r = uns ? (ua <= ub) : (a <= b); break;
    case GT  :  r = uns ? (ua >  ub) : (a >  b); break;
    case GE  :  r = uns ? (ua >= ub) : (a >= b); break;
    case AND :  r = (a && b);                    break;
    case OR  :  r = (a || b);                    break;
    case NOT :  r = !b;                          break;
    default  :
      is_truth = NO;
      switch (op)
      {
        /* unsigned, as those wrap around */
        case '+'    :  r = ua + ub;    break;
        case '-'    :  r = ua - ub;    break;
        case '*'    :  r = ua * ub;    break;
        case '/'    :
        case '%'    :
          if (b == 0)
            execerror("Division by zero");
          if (uns)
            r = (op == '/') ? ua / ub : ua % ub;
          else if (b == -1)            /* the processor may fail here */
            r = (op == '/') ? 0 - ua : 0;
          else
            r = (op == '/') ? a / b : a % b;
          break;
        case '&'    :  r = a & b;      break;
        case BITOR  :  r = a | b;      break;
        case BITXOR :  r = a ^ b;      break;
        case LSHIFT :
        case RSHIFT :  r = shift(op, a, b, 64, uns);  break;
        case UNARYMINUS :  r = 0 - ub; break;
        case BITNOT :  r = ~b;         break;
        default     :  return NO;
      }
  }

  if (is_truth)
    push(NUMBER, (int) r, NULL);
  else
    push(uns ? UNSIGNED+LONG : LONG, 0, (char *) r);
  return YES;
}
#endif

DATUM *pascal express(p)
  int p;
{
  DATUM  *d1, *d2;
  int    op, n;
  SYMBOL *sym;
  int    ops_are_numeric;
  char   *addr;

#ifdef UNIX
  CheckBreak();                 /* for a macro which is run many times */
#endif

  for ( ;  (op = Prog2[p]) != STOP;  p++)
  {
    switch (op)
    {

      case NUMBER :
      case NVAR   :
      case STRING :
      case SVAR   :
                    /* Since the type of a variable can change dynamically,   */
                    /* then look at the symbol table entry for the up-to-date */
                    /* information on the type. (ie - ignore the prog stack). */
                    sym = &Symtab2[Prog2[++p]];
                    if (sym->type == NUMBER || sym->type == NVAR || sym->type == UNVAR)
                    {
                      if (sym->array_width)
                      {
                        int  index = datum_index(pop());
                        int  width = sym->array_width;
                        int  n;

                        n = sym->u.narrayval[index>=width?width-1:index-1];
                        push(NUMBER, n, NULL);
                      }
                      else
                        push(NUMBER, sym->u.nval, NULL);
                    }
                    else if (sym->type == ULVAR || sym->type == LVAR || sym->type == LONG)
                    {
                      if (sym->array_width)
                      {
                        int  index = datum_index(pop());
                        int  width = sym->array_width;
                        long l;
                        unsigned long ul;

                        index = (index >= width) ? width-1 : index-1;
                        if (sym->type == ULVAR)
                          push(UNSIGNED+LONG, 0, (char *) sym->u.ularrayval[index]);
                        else
                          push(LONG, 0, (char *) sym->u.larrayval[index]);
                      }
                      else
                      {
                        if (sym->type == ULVAR)
                          push(UNSIGNED+LONG, 0, (char *) sym->u.ulval);
                        else
                          push(LONG, 0, (char *) sym->u.lval);
                      }
                    }
                    else if (sym->type == ADDR)
                    {
                      push(ADDR, 0, sym->u.sval);
                    }
                    else   /* STRING or SVAR */
                    {
                      if (sym->array_width)
                      {
                        int  index = datum_index(pop());
                        int  width = sym->array_width;
                        char *s;

                        s = sym->u.sarrayval[index>=width?width-1:index-1];
                        if (s == NULL)
                          s = "";
                        push(STRING, 0, s);
                      }
                      else
                        push(STRING, 0, (sym->u.sval==NULL) ? "" : sym->u.sval);
                    }
                    continue;

      case ADDR     :
      case ADDR2    :
                    sym = &Symtab2[Prog2[++p]];
                    addr = (char *) &sym->u.nval;
                    if (sym->array_width)
                    {
                      if (op == ADDR2)
                      {
                        int index = datum_index(pop());  /* they start at 1 */
                        index = min(index, sym->array_width) - 1;
                        switch (sym->type)
                        {
                          case NVAR :
                          case UNVAR :
                            addr = (char *) &sym->u.narrayval[index];
                            break;
                          case LVAR  :
                          case ULVAR :
                            addr = (char *) &sym->u.larrayval[index];
                            break;
                          case SVAR :
                            addr = (char *) &sym->u.sarrayval[index];
                            break;
                        }
                      }
                      else
                        addr = (char *) sym->u.narrayval;
                    }
                    push(ADDR, 0, (char *) addr);
                    continue;

      case SWAP     :
                    if (stacksp >= 2)
                    {
                      DATUM tmp;             /* the types may differ too */
                      tmp = stack[stacksp-1];
                      stack[stacksp-1] = stack[stacksp-2];
                      stack[stacksp-2] = tmp;
                    }
                    continue;
                    
      case CLRSTACK : 
                    stacksp = Oldstacksp;
                    continue;

      case INC      :
      case DEC      :
                    sym = &Symtab2[Prog2[++p]];
                    if (sym->array_width)
                      execerror("An array needs a subscript");
                    if (sym->type == SVAR)
                      execerror("++ and -- can't be used on a string");
                    if (sym->type == LVAR || sym->type == ULVAR)
                      sym->u.lval += ((op == INC) ? 1 : -1);
                    else
                      sym->u.nval += ((op == INC) ? 1 : -1);
                    continue;

      case DEREF    : /* push the address of the symbol */
                    push(NUMBER, Prog2[++p], NULL);
                    continue;

      case JZ       :
      case JNZ      :
      case JMP      :
#ifdef UNIX
                    CheckBreak();    /* so that no loop can lock us up */
#endif
                    p++;
                    if (op != JMP)
                    {
                      int rc;
                      d1 = pop();
                      rc = datum_true(d1);
                      if (op == JZ && rc  ||  op == JNZ && !rc)
                        continue;  /* result of JZ was 1 - don't take jump */
                    }
                    p = Prog2[p] - 1;           /* - 1 to compensate for */
                    continue;                   /*  p++ in for loop      */

      case PRIMITIVE:
      case EDFUNCTION:
      case MACROCALL:
        /*            function    # of args  */
        if (op == PRIMITIVE)
          do_args(Prog2[p+1], Prog2[p+2]);
        else if (op == EDFUNCTION)
          do_edfunc(Prog2[p+1], Prog2[p+2]);
        else /* MACROCALL */
          do_maccall(NULL, Prog2[p+1], Prog2[p+2]);
        p += 2;
        continue;

      case RETURN   :
        /* 
           We *must* return NULL here if we have something like "return expr;".
           The caller will do a pop() to access the returned expression.
           Anything else which the function has left there must go.
        */
        if (stacksp > Oldstacksp + 1)
        {
          DATUM tmp;
          tmp = stack[Oldstacksp];
          stack[Oldstacksp] = stack[stacksp-1];
          stack[stacksp-1] = tmp;
          stacksp = Oldstacksp + 1;
        }
        return NULL;

    } /* switch */

    /* we have a (possibly) binary operator */
    d2 = pop();
    if (op != UNARYMINUS && op != NOT && op != BITNOT)
    {
      d1 = pop();
      ops_are_numeric = (d1->type == NUMBER && d2->type == NUMBER);
    }
#ifdef UNIX
    else
      d1 = d2;

    if ((IS_LONG(d1) || IS_LONG(d2)) && IS_NUMERIC(d1) && IS_NUMERIC(d2) &&
        long_op(op, d1, d2))
      continue;
#endif

    /* Special fast handling of a relational operator */
    if (IS_OP_RELATIONAL(op))
    {
      int n1, n2;
      int result;

      if (ops_are_numeric)
      {
        n1 = d1->u_num.nval;    n2 = d2->u_num.nval;
      }
      else if (d1->type == ADDR && d2->type == ADDR)
      {
        n1 = (d1->u_num.aval > d2->u_num.aval) - (d1->u_num.aval < d2->u_num.aval);
        n2 = 0;
      }
      else
      {
        char nbuf1[32], nbuf2[32];
        n1 = strcmp(datum_text(d1, nbuf1), datum_text(d2, nbuf2));
        n2 = 0;
      }

      if      (op == EQ)   result = (n1 == n2);
      else if (op == NE)   result = (n1 != n2);
      else if (op == LT)   result = (n1 <  n2);
      else if (op == LE)   result = (n1 <= n2);
      else if (op == GT)   result = (n1 >  n2);
      else if (op == GE)   result = (n1 >= n2);

      push(NUMBER, result, NULL);
      continue;
    }

    if (op == AND || op == OR || op == NOT)
    {
      push(NUMBER, (op == NOT) ? !datum_true(d2) :
                   (op == AND) ? (datum_true(d1) && datum_true(d2)) :
                                 (datum_true(d1) || datum_true(d2)), NULL);
      continue;
    }

    if (op != ASSIGN_NUM && op != ASSIGN_STR &&
        op != ASSIGN_NARRAY && op != ASSIGN_SARRAY &&
        (d1->type != NUMBER || d2->type != NUMBER))
      execerror("That operator can only be used on numbers");

    switch (op)
    {
      case ASSIGN_NUM:
      case ASSIGN_STR:
                  sym = setvar(&Symtab2[d2->u_num.nval], d1);
                  if (sym->type == NVAR)
                    push(NUMBER, sym->u.nval, NULL);
                  else if (sym->type == ULVAR)
                    push(UNSIGNED+LONG, 0, (char *) sym->u.ulval);
                  else if (sym->type == LVAR)
                    push(LONG, 0, (char *) sym->u.lval);
                  else if (sym->type == SVAR)
                    push(STRING, 0, sym->u.sval);
                  else if (sym->type == ADDR)   /* maybe not of a string */
                    push(ADDR, 0, sym->u.sval);
                  break;
      case ASSIGN_NARRAY :
      case ASSIGN_SARRAY :
                  sym = &Symtab2[Prog2[++p]];
                  set_array_var(sym, datum_index(d1), d2);
                  /* The result is what the element holds now */
                  n = min(datum_index(d1), sym->array_width) - 1;
                  if (sym->type == NVAR || sym->type == UNVAR)
                    push(NUMBER, sym->u.narrayval[n], NULL);
                  else if (sym->type == LVAR || sym->type == ULVAR)
                    push((sym->type == LVAR) ? LONG : UNSIGNED+LONG, 0,
                         (char *) sym->u.larrayval[n]);
                  else if (d2->type == NUMBER)
                    push(NUMBER, d2->u_num.nval, NULL);
                  else if (IS_LONG(d2))
                    push(d2->type, 0, (char *) d2->u_num.lval);
                  else
                    push(STRING, 0, (d2->type == STRING) ? d2->sval : "");
                  break;
      case '+'  :
                  if (ops_are_numeric)
                    push(NUMBER, d1->u_num.nval + d2->u_num.nval, NULL);
                  break;
      case '-'  :
                  if (ops_are_numeric)
                    push(NUMBER, d1->u_num.nval - d2->u_num.nval, NULL);
                  break;
      case '*'  :
                  if (ops_are_numeric)
                    push(NUMBER, d1->u_num.nval * d2->u_num.nval, NULL);
                  break;
      case '/'  :
      case '%'  :
                  if (d2->type == NUMBER)
                    if (d2->u_num.nval == 0)
                      execerror("Division by zero");
                  if (ops_are_numeric && d2->u_num.nval == -1)
                    push(NUMBER,              /* the processor may fail here */
                         (op == '/') ? (int) (0 - d1->u_num.unval) : 0, NULL);
                  else if (ops_are_numeric)
                    push(NUMBER,
                        (op == '/') ? (d1->u_num.nval/d2->u_num.nval) : (d1->u_num.nval%d2->u_num.nval),
                        NULL);
                  break;
      case UNARYMINUS :
                  push(NUMBER, -(d2->u_num.nval), NULL);
                  break;

      case '&'  :
                  if (ops_are_numeric)
                    push(NUMBER, d1->u_num.nval & d2->u_num.nval, NULL);
                  break;
      case BITOR:
                  if (ops_are_numeric)
                    push(NUMBER, d1->u_num.nval | d2->u_num.nval, NULL);
                  break;
      case BITXOR:
                  if (ops_are_numeric)
                    push(NUMBER, d1->u_num.nval ^ d2->u_num.nval, NULL);
                  break;
      case BITNOT     :
                  push(NUMBER, ~(d2->u_num.nval), NULL);
                  break;

      case LSHIFT:
                  if (ops_are_numeric)
                    push(NUMBER, (int) shift(op, (long) d1->u_num.nval,
                                 (long) d2->u_num.nval, 32, NO), NULL);
                  break;
      case RSHIFT:
                  if (ops_are_numeric)
                    push(NUMBER, (int) shift(op, (long) d1->u_num.nval,
                                 (long) d2->u_num.nval, 32, NO), NULL);
                  break;

      default   :
                  execerror("Bad instruction");
    }
  } /* for */

bye:
  return (stacksp > Oldstacksp) ? pop() : NULL;
}


SYMBOL *pascal setvar(sym, d)
  SYMBOL *sym;         /* Symbol table entry to assign  */
  DATUM  *d;           /* the new value of the variable */
{
  char *s;

  if (sym->array_width)         /* the value is a pointer to the elements */
    execerror("An array needs a subscript");

  switch (d->type)
  {
    case NUMBER :
      /* A long may hold a string now, but it still was declared as a long */
      if (sym->type == ULVAR || sym->type == LVAR ||
          sym->is_long || sym->is_unsigned)
      {
        sym->u.ulval = (unsigned long) d->u_num.nval;
        sym->type = (sym->is_unsigned) ? ULVAR : LVAR;
      }
      else
      {
        sym->u.nval = d->u_num.nval;
        sym->type   = NVAR;
      }
      break;
    case STRING :
      s = sym->u.sval;
      if (s && (sym->type == SVAR || sym->type == STRING))
        free(s);                         /* get rid of old value */
      sym->u.sval = strsave(d->sval);    /* save new value of string */
      sym->type   = SVAR;
      break;
    case LONG   :
      sym->u.lval = d->u_num.lval;
      sym->type   = (sym->is_unsigned) ? ULVAR : LVAR;
      break;
    case UNSIGNED+LONG   :
      sym->u.ulval = d->u_num.ulval;
      sym->type   = (sym->is_long) ? LVAR : ULVAR;
      break;
    case ADDR :
      sym->u.sval = d->u_num.aval;
      sym->type   = ADDR;
      break;
  }
  return sym;
}

SYMBOL *pascal set_array_var(sym, index, d)
  SYMBOL *sym;
  int    index;
  DATUM  *d;
{
  int    width = sym->array_width;
  char   *s, nbuf[32];

  if (!width)
    execerror("Array assignment to a non-array");
  if (d->type == ADDR)
    execerror("An array can't hold an address");

  if (index >= width)
    index = width;

  /* An element keeps its type, so the value is converted */
  switch (sym->type)
  {
    case NVAR  :
    case UNVAR :
      sym->u.narrayval[index-1] = (d->type == STRING) ? atol(d->sval)
                                                      : LONGVAL(d);
      break;
    case LVAR  :
    case ULVAR :
      sym->u.larrayval[index-1] = (d->type == STRING) ? atol(d->sval)
                                                      : LONGVAL(d);
      break;
    case SVAR  :
      s = sym->u.sarrayval[index-1];
      if (s)  free(s);                   /* get rid of old value */
      sym->u.sarrayval[index-1] =        /* save new value of string */
                  strsave(datum_text(d, nbuf));
      break;
  }
}

pascal index_check(index)
  int  index;
{
  if (index <= 0)
    execerror("Bad subscript value for array");
}

/* push - pushes a data item onto the interpreter's stack */
pascal push(type, n, s)
  int  type;
  int  n;
  UCHAR *s;
{
  DATUM *stk = &stack[stacksp];

  if (stacksp >= NSTACK)
  {
    stacksp = 0;
    execerror("Interpreter stack too deep");
  }

  switch (type)
  {
    case NUMBER :
      stk->u_num.nval = n;
      break;
    case LONG   :
      stk->u_num.lval = (long) s;
      break;
    case UNSIGNED+LONG :
      stk->u_num.ulval = (unsigned long) s;
      break;
    case STRING :
      if (stk->sval == NULL)            /* no string space yet */
        stk->sval = emalloc(MAXCHARS);
#ifdef UNIX
      me_strncpy0(stk->sval, (s) ? s : "", MAXCHARS); /* may be the same */
#else
      strncpy(stk->sval, (s) ? s : "", MAXCHARS);
#endif
      break;
    case ADDR   :
      stk->u_num.aval = s;
      break;
  }

  stk->type = type;
  stacksp++;
}

/* pop - pop a data entry off the interpreter's stack */
DATUM *pascal pop()
{
  if (stacksp <= Oldstacksp)    /* what is below belongs to the caller */
    execerror("Interpreter stack underflow");
  return &stack[--stacksp];
}


/* execerror - this is called when we get an interpreter error. We */
/*  print an error message, then longjmp back to the main loop.    */
pascal execerror(msg)
  UCHAR *msg;
{
  extern jmp_buf savej;
  char buf[MAXCHARS + 40];
  int  hook = CurrHook;

  InterpReset();

  /* A hook which failed would fail again at once, and lock us up */
  if (hook >= 0 && Hooks[hook])
  {
    HookDelete(hook);
    sprintf(buf, "%.900s - hook %d is removed", msg, hook);
    msg = buf;
  }
  err(msg);
  longjmp(savej, 2);
}


pascal set_keystroke()
{
  PROGDEF *p;
  int     k;
  char    name[MAXCHARS], keys[10];

  if (!getarg(name, "Which macro? ", MAXCHARS) || !*name)  return;

  if ((p = find_program(name)) != NULL || find_cmd_name(name) >= 0)
  {
    message("Press the key to invoke the macro:", NO);
    if ((k = ngetc()) != '\r')
    {
      keys[0] = k;  keys[1] = '\0';
      AssignKey(name, keys);
    }
    CursorMsg_and_Restore();
  }
  else
    err("That macro has not been loaded");
}


PROGDEF *pascal find_program(name)
  UCHAR *name;
{
  register PROGDEF *p;

  for (p = Programs;  p && strcmp(name, p->progname);  p = p->next)  ;
  return p;
}

