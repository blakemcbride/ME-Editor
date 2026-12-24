#include <stdio.h>
#include "defs.h"
#include "int.h"

typedef struct cfuncs
{
  char *funcname;
  int  (cdecl *funcaddr)();
  int  is_strret;
  char *args;
} CFUNC_TABLE;
extern CFUNC_TABLE C_functions[];

#ifdef OS2
#define INCL_DOS
#define INCL_DOSMISC
#define INCL_DOSMODULEMGR
#include <os2.h>
PPFN FindCFuncInDLL(char *);
#endif

union retval
{
#ifdef UNIX
  long n;
#else
  int  n;
#endif
  char *s;
};

#ifdef UNIX
/*
  cfunccall - calls a C function with the arguments from the interpreter's
    stack. The last argument comes first in arglist[]. All the arguments
    travel in 64-bit registers, whether they are integers or pointers.
*/
static union retval cfunccall(funcaddr, arglist, calling_DLL)
  int   (*funcaddr)();
  DATUM **arglist;
  int   calling_DLL;
{
  union retval ret;
  long  a[16];
  int   i, n;

  memset(a, 0, sizeof(a));
  for (n = 0;  arglist[n];  n++)  ;
  for (i = 0;  i < n;  i++)
  {
    DATUM *d = arglist[n - 1 - i];
    if (d->type == STRING)
      a[i] = (long) d->sval;
    else if (d->type == ADDR)
      a[i] = (long) d->u_num.aval;
    else if (d->type == LONG || d->type == UNSIGNED+LONG)
      a[i] = d->u_num.lval;
    else
      a[i] = d->u_num.nval;
  }
  ret.n = (*(long (*)()) funcaddr)(a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7]);
  return ret;
}
#endif

pascal Cfunc_call(progname, nargs)
  UCHAR *progname;
  int  nargs;
{
  int     i, calling_DLL = NO;
  DATUM   *arglist[16];
  CFUNC_TABLE *cf, tmpcf;
#ifdef OS2
  union retval uret, CFUNCCALL();
#elif defined(UNIX)
  union retval uret;
#else
  union retval uret, cfunccall();
#endif

  if ((cf = find_Cfunc(progname)) == NULL)
  {
#ifdef OS2
    PPFN f;
    char is_OS2;

    DosGetMachineMode(&is_OS2);

    if (is_OS2 && (f = FindCFuncInDLL(progname)) != NULL)
    {
      cf = &tmpcf;
      cf->funcaddr = (int (cdecl *)()) f;
      cf->is_strret = NO;
      calling_DLL = YES;
    }
    else
#endif
    {
    char msg[80];
    sprintf(msg,"FATAL ERROR - function %.40s not found", progname);
    execerror(msg);
    return NO;
    }
  }

#ifdef UNIX
  if (!strcmp(progname, "fast_insert"))
    NeedWindow();
#endif

  if (nargs > 8)
    execerror("Too many arguments to a C function");

  if (calling_DLL)
    for (i = nargs-1;  i >= 0;  arglist[i--] = pop())  ;
  else
    for (i = 0;  i < nargs;  arglist[i++] = pop())  ;
  arglist[nargs] = NULL;

  /* The function would take a number as the address of a string */
  if (!calling_DLL)
    for (i = 0;  cf->args[i];  i++)
      if (cf->args[i] == 's' &&
          (i >= nargs || arglist[nargs-1-i]->type != STRING))
      {
        char msg[80];
        sprintf(msg, "Argument %d of %.40s must be a string", i+1, progname);
        execerror(msg);
      }
      else if (cf->args[i] == 'n' && i < nargs &&
               arglist[nargs-1-i]->type == STRING)
        str_to_num(arglist[nargs-1-i]);

#ifdef OS2
  uret = CFUNCCALL(cf->funcaddr, arglist, calling_DLL);
#else
  uret = cfunccall(cf->funcaddr, arglist, calling_DLL);
#endif

  if (cf->is_strret)
    push(STRING, 0, (uret.s) ? uret.s : "");
  else
    push(NUMBER, (int) uret.n, NULL);
}


CFUNC_TABLE *pascal find_Cfunc(name)
  UCHAR *name;
{
  register CFUNC_TABLE *cf;
  
  for (cf = C_functions;  cf->funcname;  cf++)
    if (!strcmp(cf->funcname, name))
      return(cf);
  return(NULL);
}


#ifdef OS2

typedef struct dllinfo
{
  char     *dll_name;
  unsigned dll_handle;
  unsigned dll_flags;
#define DLL_LOADED 0x0001
} DLLINFO;

#define MAXDLLS 16
DLLINFO DLLInfo[MAXDLLS];
int CurrDLL = 0;
char DLLSloaded = NO;

LoadDynLinkLibs()
{
  unsigned modh, h;
  char     failbuf[64];
  char     dllname[64];
  unsigned rc;
  char *dlls = getenv("MEDLLS");

  DLLSloaded++;

  if (dlls == NULL)
  {
    err("No MEDLLS environment variable");
    return;
  }
  
  while ((dlls = env_parse(dlls, dllname)) != NULL && CurrDLL < MAXDLLS)
  {
    if (!(rc = DosLoadModule((char far *) failbuf, sizeof(failbuf), 
                            (char far *) dllname, (unsigned far *) &modh)))
    {
      DLLInfo[CurrDLL].dll_handle = modh;
      DLLInfo[CurrDLL].dll_name = strsave(dllname);
      DLLInfo[CurrDLL].dll_flags |= DLL_LOADED;
      CurrDLL++;
    }
  }
}


PPFN FindCFuncInDLL(funcname)
  char *funcname;
{
  int (pascal far *f)();
  DLLINFO *dll;

  if (!DLLSloaded)
    LoadDynLinkLibs();

  for (dll = DLLInfo;  dll < DLLInfo + CurrDLL;  dll++)
  {
    if ((dll->dll_flags & DLL_LOADED) &&
        DosGetProcAddr(dll->dll_handle, (char far *) funcname, 
                                        (PPFN) &f) == 0)
    {
      return (PPFN) f;
    }
  }
  return (PPFN) NULL;
}

#endif /* OS2 */

