#include <stdio.h>
#include "defs.h"
#include "int.h"

typedef struct cfuncs
{
  char *funcname;
  int  (cdecl *funcaddr)();
  int  is_strret;
} CFUNC_TABLE;
extern CFUNC_TABLE C_functions[];

#ifdef OS2
#define INCL_DOS
#define INCL_DOSMISC
#define INCL_DOSMODULEMGR
#include <os2.h>
PPFN FindCFuncInDLL(char *);
#endif

pascal Cfunc_call(progname, nargs)
  unsigned char *progname;
  int  nargs;
{
  int     i, calling_DLL = NO;
  DATUM   *arglist[16];
  CFUNC_TABLE *cf, tmpcf;
  union retval
  {
    int  n;
    char *s;
  } uret,
#ifdef OS2
    CFUNCCALL();
#else
    cfunccall();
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
    sprintf(msg,"FATAL ERROR - function %s not found", progname);
    execerror(msg);
    return NO;
    }
  }

  if (calling_DLL)
    for (i = nargs-1;  i >= 0;  arglist[i--] = pop())  ;
  else
    for (i = 0;  i < nargs;  arglist[i++] = pop())  ;
  arglist[nargs] = NULL;

#ifdef OS2
  uret = CFUNCCALL(cf->funcaddr, arglist, calling_DLL);
#else
  uret = cfunccall(cf->funcaddr, arglist, calling_DLL);
#endif

  if (cf->is_strret)
    push(STRING, 0, (uret.s) ? uret.s : "");
  else
    push(NUMBER, uret.n, NULL);
}


CFUNC_TABLE *pascal find_Cfunc(name)
  unsigned char *name;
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

