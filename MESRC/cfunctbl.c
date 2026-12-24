/****************************************************************************/
/* CFUNCTBL.C - table of C functions to call in the macro language          */
/*                                                                          */
/*                                                                          */
/* (C) Copyright 1987  Marc Adler   All Rights Reserved                     */
/****************************************************************************/

#ifdef UNIX
#define NULL    0
#define cdecl
#define getcwd  me_getcwd       /* these two take other arguments in Unix */
#define mkdir   me_mkdir
#else
#define NULL    (char *) 0
#endif

typedef struct cfuncs
{
  char *funcname;       /* the name the function is known by in the macros */
  int (cdecl *funcaddr)();    /* pointer to the function to call */
  int  is_strret;       /* 1 if the function returns a string, 0 if an int */
  char *args;           /* 's' for each argument which must be a string, 'n' */
                        /*   for a number; the rest may be left out          */
} CFUNC_TABLE;

/* 1) Put the name of your external function here */
extern int scrnclr(),
           strdisp(),
           scrnpos(),
           p_interrupt(),
           HookCreate(),
           HookDelete(),
           GetLastKey(),
           p_get_option(),
           p_get_os(),
           p_get_wincolor(),
           p_get_winid(),
           p_currrow(),
           p_sleep(),
           WindowRemove(),
           p_setdelim(), p_initdelim(), p_clrdelim(),
           p_getshift(),
           p_peekw(), p_pokew(), p_peekb(), p_pokeb(),
           strupr(), strlwr(),
#ifdef PALMER
        f_isalnum(),
        f_isalpha(),
        f_isascii(),
        f_iscntrl(),
        f_isdigit(),
        f_isgraph(),
        f_islower(),
        f_isprint(),
        f_ispunct(),
        f_isspace(),
        f_isupper(),
        f_isxdigit(),
        f_tolower(),
        f_toupper(),
        pget_command(),
        pis_interpreting(),
#endif
        chdir(),
        getcwd(),
        mkdir(),
        rmdir(),
        unlink(),
        p_getdrive(),
        p_setdrive(),
        vidsetcursor(),
        FastInsertString(),
        access();

/* 2) Insert an entry here for your function. */
CFUNC_TABLE C_functions[] =
{
  /* FUNC NAME */   /* FUNC ADDRESS */   /* RET */ /* ARGS */
  /* --------- */   /* ------------ */   /* --- */
  "fast_insert",    FastInsertString,    0, "s",
  "clear_screen",   scrnclr,             0, "",  /* scrnclr() */
  "display",        strdisp,             0, "nnnns",  /* strdisp(row,col,maxcol,color,str) */
  "vidsetcursor",   vidsetcursor,        0, "nn",  /* vidsetcursor(start, end) */
  "sleep",          p_sleep,             0, "n",  /* p_sleep(int nTicks) */
  "interrupt",      p_interrupt,         0, "",  /* p_interrupt(intno, unsigned *regs) */
  "currrow",        p_currrow,           0, "",  /* scr_row */
  "move_cursor",    scrnpos,             0, "nn",  /* scrnpos(row, col) */
  "add_hook",       HookCreate,          0, "ns",  /* HookCreate(event, progname) */
  "delete_hook",    HookDelete,          0, "n",  /* HookDelete(event) */
  "get_lastkey",    GetLastKey,          0, "",  /* GetLastKey() */
  "get_option",     p_get_option,        0, "s",  /* p_get_option(name) */
  "get_os",         p_get_os,            1, "",  /* p_get_os() */
  "get_shiftstate", p_getshift,          0, "",  /* p_getshift(void)   */
  "get_window_id",  p_get_winid,         0, "",  /* p_get_winid()      */
  "get_window_color",p_get_wincolor,     0, "",  /* p_get_wincolor()   */
  "remove_window",  WindowRemove,        0, "n",  /* WindowRemove(id)   */
  "reset_word_delimiter", p_initdelim,   0, "",  /* p_initdelim()            */
  "set_word_delimiter",   p_setdelim,    0, "sn",  /* p_set_delim(delims, val) */
  "clr_word_delimiter",   p_clrdelim,    0, "n",  /* p_clr_delim(val)         */
  "peekb",          p_peekb,             0, "",  /* p_peekb(seg, off) */
  "pokeb",          p_pokeb,             0, "",  /* p_pokeb(seg, off, b) */
  "peekw",          p_peekw,             0, "",  /* p_peekw(seg, off) */
  "pokew",          p_pokew,             0, "",  /* p_pokew(seg, off, w) */
  "strupper",       strupr,              1, "s",
  "strlower",       strlwr,              1, "s",
#ifdef PALMER
  "isalnum",              f_isalnum,     0, "n",
  "isalpha",              f_isalpha,     0, "n",
  "isascii",              f_isascii,     0, "n",
  "iscntrl",              f_iscntrl,     0, "n",
  "isdigit",              f_isdigit,     0, "n",
  "isgraph",              f_isgraph,     0, "n",
  "islower",              f_islower,     0, "n",
  "isprint",              f_isprint,     0, "n",
  "ispunct",              f_ispunct,     0, "n",
  "isspace",              f_isspace,     0, "n",
  "isupper",              f_isupper,     0, "n",
  "isxdigit",             f_isxdigit,    0, "n",
  "toupper",              f_toupper,     0, "n",
  "tolower",              f_tolower,     0, "n",
  "get_command",          pget_command,  1, "",
  "is_interpreting",      pis_interpreting, 0, "",
#endif
  "access",               access,        0, "sn",
  "chdir",                chdir,         0, "s",
  "getcwd",               getcwd,        1, "",
  "mkdir",                mkdir,         0, "s",
  "rmdir",                rmdir,         0, "s",
  "unlink",               unlink,        0, "s",
  "getdrive",             p_getdrive,    0, "",
  "setdrive",             p_setdrive,    0, "n",
NULL, NULL, 0, NULL     /* the last entry must consist of NULLS */
};

/*
  An example of how to call a string function

char *my_sprintf(fmt, args)
  char *fmt;
  char **args; 
{
  char buf[256];
  _pfmt(buf, fmt, &args); 
  return buf; 
}
*/
