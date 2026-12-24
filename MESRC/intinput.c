/***************************************************************************/
/*    ROUTINES TO READ IN A PROGRAM AND INSTALL IT IN THE PROGRAM LIST     */
/***************************************************************************/

#include "int.h"
#include "defs.h"
#include <setjmp.h>

#define MAXWIDTH  100000000     /* the largest array which maccomp allows */

char *InFilePtr = NULL;
int  MacroFd;
#ifdef UNIX
static char *InFileEnd;         /* the first byte after the cached file */
#endif

/* read_prog - reads a compiled program file from file descriptor fd */
PROGDEF *pascal read_prog(macname, f)
  char *macname;
  MY_FILE *f;
{
  register int i;
  SYMBOL  *sym;
  PROGDEF *p, *init_prg;
#ifdef UNIX
  char    buf[2*MAXCHARS];
#else
  char    buf[257];
#endif
  int     nprogs, nsyms, len;
  int     magic;
  PROGRAM *programs, *prg;

#ifdef UNIX
  long    flength;
#else
  long    filelength(), flength;
#endif
  char    *FileBuf;
  HANDLE  hMem;

  MacroFd = f->_file;

  /* See if we have the magic signature */
  magic = 0;
  read(MacroFd, &magic, sizeof(magic));
  if (magic != MAGIC_21)
  {
    if (magic == MAGIC_20)
    {
      sprintf(buf, "[%.99s]: ME 2.1 can't run macros from 2.0", macname);
      execerror(buf);
    }
    else
    {
      sprintf(buf, "A bad format was encountered in macro [%.99s]", macname);
      execerror(buf);
    }
    return;
  }

  flength = filelength(MacroFd);
  if ((hMem = MEM_ALLOC((unsigned int) flength)) != (HANDLE) NULL)
  { 
    /* Cache the file */
    MEM_DEREF(FileBuf, hMem);
    read(MacroFd, InFilePtr = FileBuf, ((unsigned) flength) - sizeof(magic));
#ifdef UNIX
    InFileEnd = InFilePtr + (flength - sizeof(magic));
#endif
  }
  else
    /* Signal that the file cache is not existent */
    InFilePtr = FileBuf = NULL;

  /* Get the number of programs, then each program header */
  n_read(&nprogs, sizeof(nprogs));
#ifdef UNIX
  if (nprogs < 0 || nprogs > flength)
    bad_macro();
#endif
  programs = (PROGRAM *) emalloc(nprogs * sizeof(PROGRAM));
  n_read(programs, nprogs * sizeof(PROGRAM));

  /* Get the number of symbols, then allocate the symbol table */
  n_read(&nsyms, sizeof(nsyms));
#ifdef UNIX
  if (nsyms < 0 || nsyms > flength)
    bad_macro();
#endif
  Symtab2 = (SYMBOL *) emalloc(nsyms * sizeof(SYMBOL));
  for (i = 1;  i < nsyms;  i++)
  {
    sym = &Symtab2[i];

    /* read the name of the symbol (this is not needed, actually) */
    n_read(&len, sizeof(len));
    if (len > 0)
    {
#ifdef UNIX
      if (len >= sizeof(buf))
        bad_macro();
      buf[len] = '\0';
#endif
      n_read(buf, len);
      sym->name = strsave(buf);
    }
    else
      sym->name = NULL;

    n_read(&sym->type, sizeof(sym->type));
    n_read(&sym->array_width, sizeof(sym->array_width));
#ifdef UNIX
    if (sym->array_width < 0 || sym->array_width > MAXWIDTH)
      bad_macro();
#endif
    sym->is_long     = (sym->type == LVAR);
    sym->is_unsigned = (sym->type == ULVAR);

    if (sym->type == NUMBER || sym->type == NVAR || sym->type == UNVAR)
    { /* numerical variable */
      n_read(&sym->u.nval, sizeof(sym->u.nval));
      if (sym->array_width)
        sym->u.narrayval = (int *) emalloc(sizeof(int) * sym->array_width);
    }
    else if (sym->type == LVAR || sym->type == ULVAR)   /* long numeric */
    {
      n_read(&sym->u.lval, sizeof(sym->u.lval));
      if (sym->array_width)
        sym->u.larrayval = (long *) emalloc(sizeof(long) * sym->array_width);
    }
    else if (sym->type == STRUCT)
      n_read(&sym->u.record_end, sizeof(sym->u.record_end));
    else                              /* string variable or constant    */
    {
      n_read(&len, sizeof(len));    /* number of characters in string */
      if (len > 0)                    /* read in the (non-NULL) string  */
      {
#ifdef UNIX
        if (len >= sizeof(buf))
          bad_macro();
        buf[len] = '\0';
#endif
        n_read(buf, len);
        sym->u.sval = strsave(buf);
      }
      else
        sym->u.sval = NULL;
      if (sym->array_width)
        sym->u.sarrayval = (char **) emalloc(sizeof(char *)*sym->array_width);
    }
  }

  /* We read in the actual program block. The first two bytes is the number */
  /* of program operations, then the program elements, two bytes each.      */
  n_read(&len, sizeof(len));
#ifdef UNIX
  if (len < 0 || len > flength)
    bad_macro();
#endif
  Prog2 = (PROG *) emalloc(len * sizeof(PROG));
  n_read(&Prog2[0], len * sizeof(PROG));
  my_close(f);

  /* Free the memory allocated to the file cache */
  if (hMem)
    MEM_FREE(hMem);

  /* When we load in a program file, the function called "init" (if there */
  /* is one) is automatically executed. It is then deleted from Programs. */
  init_prg = NULL;
  for (i = 0;  i < nprogs;  i++)
  {
    prg = &programs[i];
    if (!strcmp(prg->name, "init"))   /* found an "init()" function */
      init_prg = define_prog(prg);    /* record the definition      */
    else
      define_prog(prg);               /* an ordinary function       */
  }

  if (init_prg)                       /* saw an init function       */
  {
    exec_prog(init_prg);              /* execute the function       */

    if (init_prg == Programs)         /* delete the init function   */
      Programs = Programs->next;      /*  it was the first function */
    else
    {
      for (p = Programs;  p && p->next != init_prg;  p = p->next)  ;
      p->next = init_prg->next;
    }
    free(init_prg);
  }

  free((char *) programs);
}


PROGDEF *pascal define_prog(prg)
  PROGRAM *prg;
{
  PROGDEF *p;

  p = (PROGDEF *) emalloc(sizeof(PROGDEF));
  p->progname = strsave(prg->name);
  p->symtab   = Symtab2;
  p->first_stmt = Prog2;
  p->next = Programs;
  p->stmt_offset   = prg->firststmt;
  p->symtab_offset = prg->firstsym;
  p->numparams     = prg->numparams;
  Programs = p;
  return(p);
}


pascal key_to_funcname()
{
  int  c;
  char *funcname;

  message("Key to function name - press <ESC> to exit", NO);
  do
  {
    while ((c = kb()) == 0) ;
    funcname = keyname(c);
    message(funcname ? funcname : "No function found", NO);
  } while (c != ESC);
  fix_cursor();
  CursorMsg_and_Restore();
}

UCHAR *pascal keyname(key)
  int key;
{
  char keys[10];

  keys[0] = key;
  keys[1] = '\0';
  return GetKeyAssignment(keys);
}


#ifdef UNIX
bad_macro()
{
  execerror("That macro file is damaged");
}
#endif

/* n_read - my replacement for read() - reads from an in-core buffer */
n_read(buf, len)
  char *buf;
  int  len;
{
  if (InFilePtr)
  {
#ifdef UNIX
    if (len < 0 || len > InFileEnd - InFilePtr)
      bad_macro();
#endif
    memcpy(buf, InFilePtr, len);
    InFilePtr += len;
  }
  else
    read(MacroFd, buf, len);
}


