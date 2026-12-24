/****************************************************************************\
 * INTSYM.C - symbol table routines for the macro compiler                  *
 *                                                                          *
 * (C) Copyright 1986   Marc Adler    All Rights Reserved                   *
 *                                                                          *
 *                                                                          *
\****************************************************************************/

#include "int.h"
#include "ytab.h"

SYMBOL *Symtab;
int SymMaxSpace = NSYMBOLS;
int Sym_sp = 1;
int Sym_start = 1;    /* start of the symbols for the current program */

PROGRAM *Programs;
int MaxProgramSpace;
int LastProg = 0;

extern int ProgMaxSpace;


/* init_prog - called once to allocate memory for the Prog and Symtable */
init_prog()
{
  Prog = (PROG *) emalloc(PROGSIZE * sizeof(PROG));
  ProgMaxSpace = PROGSIZE;
  Prog_sp = 0;

  Programs = (PROGRAM *) emalloc(NPROGS * sizeof(PROGRAM));
  MaxProgramSpace = NPROGS;

  Symtab = (SYMBOL *) emalloc(NSYMBOLS * sizeof(SYMBOL));
  SymMaxSpace = NSYMBOLS;
  Sym_start = Sym_sp = 1;
}


/* local_lookup - finds a symbol of the function which is being defined */
local_lookup(s)
  register char *s;
{
  register int  sp;
  register char *nam;

  for (sp = Sym_start;  sp < Sym_sp;  sp++)
  {
    nam = Symtab[sp].name;
    if (nam && !strcmp(nam, s))  return(sp);
#ifdef STRUCT
    /* The members of a structure are found by member_lookup() only */
    if (Symtab[sp].type == STRUCT && Symtab[sp].u.record_end > sp)
      sp = Symtab[sp].u.record_end - 1;
#endif
  }
  return(0);
}


/* ylookup - tries to find string s in the symbol table. We search through */
/*   the portion of the symbol table belonging to the currently defined    */
/*   program. If the symbol isn't found there, search through the other    */
/*   part of the symbol table to see if it's a global variable.            */
ylookup(s)
  register char *s;
{
  register int  sp;
  register char *nam;
  extern int ParseState;

  if ((sp = local_lookup(s)) != 0)
    return(sp);

  if (ParseState == STRUCT)
    return(0);

  for (sp = 1;  sp < Sym_start;  sp++)     /* look for globals */
  {
    nam = Symtab[sp].name;
    if (Symtab[sp].scope == GLOBAL && nam && !strcmp(nam, s))  return(sp);
  }
  return(0);
}

#ifdef STRUCT
/* member_lookup(name) - looks up a structure reference "x.y" */
member_lookup(rootname)
  char *rootname;
{
  char *member_name, *nam;
  int  sym, record_end;
  extern char *strchr();
  
  if ((member_name = strchr(rootname, '.')) == NULL)
    goto bye;
    
  *member_name++ = '\0';     /* close off root name from member name */
  if ((sym = ylookup(rootname)) == 0 || Symtab[sym].type != STRUCT)
    goto bye;
    
  /* We want to search the region in the symbol table bounded by the */
  /* address of the record and the address of its last member.       */
  for (record_end = Symtab[sym++].u.record_end;  sym < record_end;  sym++)
  {
    nam = Symtab[sym].name;
    if (nam && !strcmp(nam, member_name))
      return(sym);
  }
  
bye:
  return(0);
}    
#endif /* STRUCT */


/* litlookup - looks up a literal in the symbol table. If found, returns a  */
/* pointer to the symbol table entry. This allows us to store literals once.*/
litlookup(type, n, s)
  int type;             /* NUMBER or STRING */
  register int  n;      /* if NUMBER, the number to look for */
  register char *s;     /* if STRING, the string to look for */
{
  register int  sp;
  SYMBOL *sym;

  for (sp = 1;  sp < Sym_sp;  sp++)     /* look through the entire table */
  {
    sym = &Symtab[sp];
    if (sym->type == type)
      if (type == NUMBER)
      {
        if (sym->u.nval == n) return(sp);
      }
      else
        if (sym->u.sval && !strcmp(sym->u.sval, s))  return(sp);
  }
  return(0);
}

/* install - installs a symbol in the symbol table */
install(s, type, n, stng)
  char   *s, *stng;
  int    n;
  int    type;
{
  register SYMBOL *sp;

  if (Sym_sp >= SymMaxSpace)
  {
    int  newsize = (SymMaxSpace <<= 1) * sizeof(SYMBOL);

    if ((Symtab = (SYMBOL *) realloc((char *) Symtab, newsize)) == NULL)
      execerror("Fatal error - Too many symbols");
    memset(&Symtab[Sym_sp], 0, (SymMaxSpace >> 1) * sizeof(SYMBOL));
  }

  sp = &Symtab[Sym_sp++];
  if (s)
    sp->name = strsave(s);
  sp->type  = type;
  sp->scope = LOCAL;
  if (type == NUMBER)
    sp->u.nval = n;
  else
    sp->u.sval = stng;
  if (yydebug)
    printf("INSTALL - put %s at location %d\n", s, Sym_sp-1);
  return(Sym_sp - 1);
}


/* init_def - called when a new macro function is recognized by yyparse(). */
/* It installs the macro in the Programs structure.                        */
init_def()
{
  register PROGRAM *p;
  extern int InParamList;

  if (LastProg >= MaxProgramSpace)
  {
    int  newsize = (MaxProgramSpace <<= 1) * sizeof(PROGRAM);

    if ((Programs = (PROGRAM *) realloc((char *) Programs, newsize)) == NULL)
      execerror("Fatal Error - Maximum limit of programs exceeded");
    memset(&Programs[LastProg], 0, (MaxProgramSpace >> 1) * sizeof(PROGRAM));
  }

  p = &Programs[LastProg];   /* fill the structure */
  p->firstsym  = Sym_sp;
  p->firststmt = Prog_sp;
  Sym_start = Sym_sp;        /* the start of the symtab for local defs */
  InParamList = YES;         /* its name has been read, and '(' comes next */

  return(LastProg);
}


/* inst_macdef - this is called by yyparse() when the entire function is     */
/* defined. We put a STOP after the last statement, & complete the macro def */
inst_macdef(symindex, nparams)
  int symindex,
      nparams;
{
  register PROGRAM *p;
#ifdef UNIX
  char msg[MAXCHARS + 40];
  int  i;

  if (strlen(Symtab[symindex].name) >= sizeof(p->name))
  {
    sprintf(msg, "the function name %s is too long", Symtab[symindex].name);
    execerror(msg, NULL);
  }

  for (i = 0;  i < LastProg;  i++)
    if (!strncmp(Programs[i].name, Symtab[symindex].name,
                                              sizeof(Programs[i].name) - 1))
    {
      sprintf(msg, "function %.*s is defined twice",
              (int) sizeof(Programs[i].name) - 1, Programs[i].name);
      execerror(msg, NULL);
    }
#endif

  code(STOP);     /* make sure the macro is terminated correctly */

  p = &Programs[LastProg];    /* complete the header */
  strncpy(p->name, Symtab[symindex].name, sizeof(p->name) - 1);
  p->numparams  = nparams;
  Sym_start = Sym_sp;         /* its locals are not seen from here on */

  return(LastProg++);
}


change_scope(sym, scope)
  int  sym,
       scope;
{
  Symtab[sym].scope = scope;
}

change_type(sym, type)
  int  sym,
       type;
{
  Symtab[sym].type = type;
}

change_array_width(sym, n)
  int  sym,
       n;
{
  Symtab[sym].array_width = n;
}

char *emalloc(size)
  int size;
{
#ifdef UNIX
  char *s;
#else
  char *s, *calloc();
#endif

  if ((s = calloc(size, 1)) == NULL)
  {
    fprintf(stderr, "OUT OF MEMORY!!!\n");
    exit(1);
  }
  return s;
}

char *strsave(str)
  char *str;
{
  char *strcpy();
  char *s = emalloc(strlen(str) + 1);
  return strcpy(s, str);
}


typedef struct llist
{
  struct llist *next;
  char *data;
} LLIST;

makelist(head, element)
  LLIST **head;
  LLIST *element;
{
  register LLIST *p;
  
  if (*head != NULL)
  {
    for (p = *head;  p->next;  p = p->next)  ;
    p->next = element;
  }
  else
    *head = element;
}
