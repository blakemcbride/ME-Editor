/****************************************************************************\
 * INT.H - header file for the macro compiler                               *
 *                                                                          *
 * (C) Copyright 1986   Marc Adler    All Rights Reserved                   *
 *                                                                          *
 *                                                                          *
\****************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include <fcntl.h>
#ifdef UNIX
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#define O_RAW      0
#define iscsym(c)  (isalnum(c) || (c) == '_')
#endif

#define MAGIC_20  9875          /* magic number for signature */
#define MAGIC_21  9876          /* magic number for signature */

#define NO        0
#define YES       1
#define NPROGS    16
#ifdef UNIX
#define MAXCHARS  1024          /* must agree with MESRC/defs.h */
#else
#define MAXCHARS  256
#endif
#define NSYMBOLS  100
#define PROGSIZE  1000

typedef int PROG;

/* This structure contains header information for each defined function. */
/* This is used by the compiler and read in by the interpreter.          */
typedef struct _program
{
  char name[22];     /* the name of the function                         */
  int  firststmt;    /* index in Prog[] where the first statement begins */
  int  firstsym;     /* index in Symtab[] where first symbol begins      */
  int  numparams;    /* the number of parameters in the function         */
} PROGRAM;

/* PROGDEF is used by the interpreter to store info about the various    */
/* macros which are loaded. Since the macros may come from different     */
/* files, the PROGDEF structure contains some per-file information, such */
/* as the pointer to the enclosing macro file's symbol table and the     */
/* file's p-code array.                                                  */
typedef struct _proglist
{
  struct _proglist *next;       /* link to the next macro function   */
  PROG   *first_stmt;           /* ptr to the first stmt of the func */
  struct _symbol *symtab;       /* ptr to the symbol table           */
  char   *progname;             /* the name of the macro             */
  int    stmt_offset;           /* offset from Prog2 of first statement */
  int    symtab_offset;         /* offset from Symtab2 of first symbol  */
  int    numparams;             /* number of params to be called with   */
} PROGDEF;


/* This structure defined the symbol table information */
typedef struct _symbol
{
  char *name;       /* The name of the entry */
  int  type;        /* The type (NUMBER, NVAR, STRING, SVAR) */
  int  scope;       /* The scope of the variable */
#define LOCAL  0
#define GLOBAL 1
#define PARAM  2
  int  array_width;     /* if this is an array, this is the # of elements */
  int  declared;        /* YES if it had a declaration, not only a use */
  union             /* The value of the variable or literal */
  {
    int  nval;
    unsigned unval;
    long lval;
    unsigned long ulval;
    char *sval;

    char *bytearrayval; /* for byte array       */
    int  *narrayval;    /* for integer array    */
    unsigned *unarrayval;
    long *larrayval;
    unsigned long *ularrayval;
    char **sarrayval;   /* for string  array    */

    int  record_end;    /* for STRUCT           */
  } u;
} SYMBOL;

typedef struct defines
{
  struct defines *next;
  char   *definition;
  char   *expansion;
  int    base;                  /* where getbuf[] ended before the expansion */
} DEFSYM;

typedef struct switchstmt
{
  struct switchstmt *next;
  int    var;           /* index to var which holds result of switch expr */
  int    default_begin;
  int    default_end;
  struct casestmt *cases;
} SWITCHSTMT;

typedef struct casestmt
{
  struct casestmt *next;
  int    value;
  int    case_begin;
  int    case_end;
} CASESTMT;

typedef struct gotoinfo
{
  struct gotoinfo *next;
  unsigned addr;        /* address of the JMP to resolve */
} GOTOINFO;

typedef struct labelinfo
{
  struct labelinfo *next;
  char *labelname;      /* the name of the label */
  unsigned addr;        /* addr where the label was defined, -1 if not defn */
  GOTOINFO *gotos;      /* linked list of unresolved goto's */
} LABELINFO;
#define LABEL_PENDING  (-2)     /* the address follows with the next token */


/* This structure defines a stack entry */
typedef struct _datum
{
  int  type;
  union
  {
    int      nval;
    unsigned unval;
    long     lval;
    unsigned long ulval;
    char     *aval;
  } u_num;
  char *sval;
} DATUM;

extern SYMBOL *Symtab;
extern PROG   *Prog;
#ifndef NEWINT
extern PROG   yylval;
#endif

extern int    pc;
extern int    Prog_sp;
extern int    Sym_sp;
extern int    linectr;
extern int    yydebug;

extern FILE   *ifd;

extern char   *emalloc(int);
#ifndef UNIX
extern char   *realloc(char *, int);
#endif
extern char   *strsave(char *);
#ifdef UNIX
extern char   *yydisplay(int);
#endif

extern PROG    *Prog2;
extern SYMBOL  *Symtab2;

extern PROGDEF *Hooks[];

#define STOP  0


/* This structure is for this lexical analyzer to identify keywords */
typedef struct _keyword
{
  char *name;
  int  val;
} KEYWORD;


extern KEYWORD ed_functions[];
extern KEYWORD Reserved[];

typedef struct list
{
  struct list *next;
  PROG   label;
} LIST;

typedef struct node
{
  LIST *truelist;
  LIST *falselist;
} NODE;

#include "keys.h"


