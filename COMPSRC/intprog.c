/****************************************************************************\
 * INTPROG.C - driver and auxilliary routines for the macro compiler        *
 *                                                                          *
 * (C) Copyright 1986   Marc Adler    All Rights Reserved                   *
 *                                                                          *
 *                                                                          *
\****************************************************************************/

#include "int.h"
#include "ytab.h"
#ifdef MSC
#include <sys\types.h>
#include <sys\stat.h>
#define O_RAW  O_BINARY
#endif

char *drop_extension();


PROG *Prog;
int  Prog_sp = 0;
int  ProgMaxSpace;

FILE *ifd;
int  outfd;
char *OutName = NULL;           /* the output file, once it is open */

extern PROGRAM *Programs;
extern int     LastProg;

extern int yynerrs;
extern int yydebug;
int    dumpsyms;
int    dumptext = 0;


main(argc, argv)
  int  argc;
  char **argv;
{
  FILE *fopen();
  int  i = 1;
#ifdef UNIX
  char fname[MAXCHARS+8], srcname[MAXCHARS+8];
#else
  char fname[120];
#endif

  /* interpret any arguments on the command line */
  if (i < argc && *(argv[i]) == '-')
  {
    if (argv[i][1] == 'd')  yydebug++;
    if (argv[i][1] == 's')  dumpsyms++;
    if (argv[i][1] == 't')  dumptext++;
    i++;
  }

  if (i >= argc)
  {
    printf("What is the name of the file? ");
#ifdef UNIX
    if (!fgets(fname, MAXCHARS, stdin))
      exit(0);
    fname[strcspn(fname, "\r\n")] = '\0';
    if (!*fname)
      exit(0);
#else
    if (!gets(fname) || !*fname)
      exit(0);
#endif
  }
  else
  {
#ifdef UNIX
    if (strlen(argv[i]) >= MAXCHARS)
      execerror("File name is too long", NULL);
#endif
    strcpy(fname, argv[i]);
  }

  if (!include_file(fname))
    exit(1);

#ifdef UNIX
  strcpy(srcname, fname);
#endif
  drop_extension(fname);
  strcat(fname, ".exm");
#ifdef UNIX
  if (!strcmp(srcname, fname))
    execerror("The macro source file must not have the extension .exm", NULL);
#endif

#ifdef MSC
  if ((outfd= open(fname,O_RAW|O_CREAT|O_TRUNC|O_WRONLY,S_IREAD|S_IWRITE)) < 0)
#else
  if ((outfd = open(fname, O_RAW|O_CREAT|O_TRUNC|O_WRONLY, 0666)) < 0)
#endif
    execerror("Can't open output file", NULL);
  OutName = fname;

  init_getbuf();
  init_prog();

  if (!yyparse() && !yynerrs)     /* compiled without fail */
  {
    write_prog(outfd);
    printf("The compiled macro is in file %s\n", fname);
    exit(0);
  }

#ifdef UNIX
  close(outfd);
  unlink(fname);         /* don't leave an empty .exm file behind */
#endif
  exit(1);
}

/* code - places value p on the Program list */
code(p)
  PROG p;
{
  if (Prog_sp >= ProgMaxSpace)
  {
    int  newsize = (ProgMaxSpace <<= 1) * sizeof(PROG);

    if ((Prog = (PROG *) realloc((char *) Prog, newsize)) == NULL)
      execerror("Fatal error - Program too big");
    memset(&Prog[Prog_sp], 0, (ProgMaxSpace >> 1) * sizeof(PROG));
  }

  if (yydebug)
    printf("CODE - pushing %d at location %d\n", p, Prog_sp);
  Prog[Prog_sp++] = p;
  return(Prog_sp - 1);
}

/* execerror - prints a fatal message, then dies */
execerror(msg, s)
  char *msg, *s;
{
  if (OutName)                  /* say where it was in the source */
  {
    yyplace();
    printf("%s\n", msg);
    close(outfd);
    unlink(OutName);            /* don't leave an unfinished .exm file */
  }
  else
    fprintf(stderr, "%s\n", msg);
  exit(1);
}

/* yyerror - called by yyparse() when an error is encountered */
yyyerror(errmsg)
  char *errmsg;
{
  extern int linectr;
  int c;

  printf("%s at line %d\n", errmsg, linectr);
/*
  while ((c = ngetc()) != ';' && c != EOF) ;
*/
  yynerrs++;
}


static int WriteFailed = NO;

static put_out(fd, buf, len)
  int  fd, len;
  void *buf;
{
  if (write(fd, buf, len) != len)
    WriteFailed = YES;
}

/* write_prog - writes out the executable intermediate code to an .exm file */
write_prog(outfd)
  int outfd;
{
  register int i;
  SYMBOL *sym;
  int    zero = 0;
  int    len;
  int    magic = MAGIC_21;

  /* Write out the 2-byte signature */
  put_out(outfd, &magic, sizeof(magic));

  /* Write out the # of program headers, followed by each header */
  put_out(outfd, &LastProg, sizeof(LastProg));
  put_out(outfd, &Programs[0], LastProg * sizeof(PROGRAM));

  /* Write the # of symbols, followed by each symbol. */
  put_out(outfd, &Sym_sp, sizeof(Sym_sp));
  for (i = 1;  i < Sym_sp;  i++)
  {
    sym = &Symtab[i];
    if (sym->name)       /* write the symbol name */
    {
      len = strlen(sym->name) + 1;
      put_out(outfd, &len, sizeof(len));
      put_out(outfd, sym->name, len);
    }
    else
      put_out(outfd, &zero, sizeof(zero));

    put_out(outfd, &sym->type, sizeof(sym->type));
    put_out(outfd, &sym->array_width, sizeof(sym->array_width));

    switch (sym->type)
    {
      case NUMBER :
      case NVAR   :
        put_out(outfd, &sym->u.nval, sizeof(sym->u.nval));
        break;
      case UNVAR  :
        put_out(outfd, &sym->u.unval, sizeof(sym->u.unval));
        break;
      case LVAR   :
        put_out(outfd, &sym->u.lval, sizeof(sym->u.lval));
        break;
      case ULVAR  :
        put_out(outfd, &sym->u.ulval, sizeof(sym->u.ulval));
        break;
      case STRING :
      case SVAR   :
        if (sym->u.sval)
        {
          len = strlen(sym->u.sval) + 1;
          put_out(outfd, &len, sizeof(len));
          put_out(outfd, sym->u.sval, len);
        }
        else
          put_out(outfd, &zero, sizeof(zero));
        break;
#ifdef STRUCT
      case STRUCT :
        put_out(outfd, &sym->u.record_end, sizeof(int));
        break;
#endif
    } /* switch */
  } /* for */

  /* Write out the # of elements in the Program, followed by the Program */
  put_out(outfd, &Prog_sp, sizeof(Prog_sp));
  put_out(outfd, &Prog[0], Prog_sp * sizeof(PROG));
  if (dumpsyms)
  {
    dump_prog();
    dump_symbols();
  }
  if (close(outfd) < 0)
    WriteFailed = YES;
  if (WriteFailed)
    execerror("Can't write the output file", NULL);
}

char *drop_extension(fname)
  char *fname;
{
  register char *s;
  char *strchr();

#ifdef UNIX
  /* Look only at the last component, and leave names like ".foo" alone */
  char *base = strrchr(fname, '/');
  base = (base) ? base + 1 : fname;
  if ((s = strrchr(base, '.')) != NULL && s != base)
    *s = '\0';
#else
  if ((s = strchr(fname, '.')) != NULL)
    *s = '\0';
#endif

  return(fname);
}

/* This debugging routine is defined in intdiags.c; this version is a dummy */
#ifndef INTDIAGS
dump_prog()
{
}
dump_symbols()
{
}
#endif
