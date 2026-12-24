#include "int.h"

#define  code2(c1,c2)      code(c1);  code(c2)
#define  code3(c1,c2,c3)   code(c1);  code(c2);  code(c3)
#define  MAXFUNCLEVEL    10

#define CURRSWITCHTYPE  Symtab[CurrSwitch->var].type

int linectr = 1;
int numargs[MAXFUNCLEVEL];
int calltype[MAXFUNCLEVEL];
int funclevel = -1;
int TypeOfCall;
int nparams;
int GlobalsOn = 0;     /* set to TRUE if we're processing global decls */
int LoopLevel = 0;     /* current level of loop nesting (for breaks)   */
int LoopDepth = 0;     /* the same without switches (for continues)    */
int ParseState = 0;

/* The parser keeps a chain of "else if" and the cases of a switch there */
#ifdef UNIX
#define YYMAXDEPTH      10000
#endif

SWITCHSTMT *CurrSwitch;

# define NUMBER 257
# define NVAR 258
# define UNVAR 259
# define LVAR 260
# define ULVAR 261
# define STRING 262
# define SVAR 263
# define WHILE 264
# define FOR 265
# define IF 266
# define ELSE 267
# define BREAK 268
# define CONTINUE 269
# define ASSIGN 270
# define CALL 271
# define RETURN 272
# define SWITCH 273
# define CASE 274
# define DEFAULT 275
# define GOTO 276
# define JMP 277
# define JZ 278
# define DEREF 279
# define ASSIGN_STR 280
# define ASSIGN_NUM 281
# define ASSIGN_NARRAY 282
# define ASSIGN_SARRAY 283
# define SWAP 284
# define EDFUNCTION 285
# define PRIMITIVE 286
# define MACROCALL 287
# define STR 288
# define INT 289
# define UNSIGNED 290
# define LONG 291
# define ADD_ASSN 292
# define SUB_ASSN 293
# define MUL_ASSN 294
# define DIV_ASSN 295
# define MOD_ASSN 296
# define OR 297
# define AND 298
# define BITOR 299
# define BITXOR 300
# define EQ 301
# define NE 302
# define GT 303
# define GE 304
# define LT 305
# define LE 306
# define LSHIFT 307
# define RSHIFT 308
# define UNARYMINUS 309
# define NOT 310
# define BITNOT 311
# define INC 312
# define DEC 313
# define CLRSTACK 500
# define ADDR 501
# define ADDR2 502
# define STRUCT 503
#define yyclearin yychar = -1
#define yyerrok yyerrflag = 0
extern int yychar;
extern int yyerrflag;
#ifndef YYMAXDEPTH
#define YYMAXDEPTH 150
#endif
#ifndef YYSTYPE
#define YYSTYPE int
#endif
YYSTYPE yylval, yyval;
typedef int yytabelem;
# define YYERRCODE 256



/* start_struct - the symbols from here on are the members of a structure */
static int StructStart, StructGlobals;

start_struct(sym)
  int sym;
{
  extern int Sym_start, Sym_sp, IsNewSymbol;
  char msg[MAXCHARS + 40];

  if (ParseState == STRUCT)
    execerror("a struct cannot contain another one", NULL);
  if (!IsNewSymbol)             /* the members must come right after it */
  {
    sprintf(msg, "the name %s is already used", Symtab[sym].name);
    execerror(msg, NULL);
  }

  Symtab[sym].type  = STRUCT;
  Symtab[sym].scope = (GlobalsOn) ? GLOBAL : LOCAL;
  StructStart   = Sym_start;
  StructGlobals = GlobalsOn;
  Sym_start  = Sym_sp;
  ParseState = STRUCT;
}

end_struct()
{
  extern int Sym_start;

  Sym_start  = StructStart;     /* find the symbols before it again */
  GlobalsOn  = StructGlobals;
  ParseState = 0;
}


/* add_param - the arguments go to the symbols which start with the first */
/*   parameter, so each parameter must have its own                       */
add_param(sym)
  int sym;
{
  char msg[MAXCHARS + 40];

  if (Symtab[sym].scope == PARAM)
  {
    sprintf(msg, "the parameter %s is there twice", Symtab[sym].name);
    execerror(msg, NULL);
  }
  change_scope(sym, PARAM);
}


/* declare - gives a declared name its type, and its width if it is an array */
#define MAXWIDTH  100000000

declare(sym, type, width, is_array)
  int sym, type, width, is_array;
{
  SYMBOL *sp = &Symtab[sym];
  char   msg[MAXCHARS + 40];
  extern int InParamDecls;

  if (is_array && (width <= 0 || width > MAXWIDTH))
  {
    sprintf(msg, "the size of the array %s is wrong", sp->name);
    execerror(msg, NULL);
  }
  if (sp->declared && (sp->type != type || sp->array_width != width))
  {
    sprintf(msg, "%s is declared twice, and not as the same", sp->name);
    execerror(msg, NULL);
  }
  if (InParamDecls && sp->scope != PARAM && ParseState != STRUCT)
  {
    yyplace();
    printf("warning: %s is not a parameter, so it is a local variable\n", sp->name);
  }
  sp->declared = YES;
  change_type(sym, type);
  change_array_width(sym, width);
  if (GlobalsOn)
    change_scope(sym, GLOBAL);
}


/* need_array - only an array can be used with a subscript */
need_array(sym)
  int sym;
{
  char msg[MAXCHARS + 40];

  if (!Symtab[sym].array_width)
  {
    sprintf(msg, "%s is not an array", Symtab[sym].name);
    execerror(msg, NULL);
  }
}


/* no_array - an array can only be used with a subscript */
no_array(sym)
  int sym;
{
  char msg[MAXCHARS + 40];

  if (Symtab[sym].array_width)
  {
    sprintf(msg, "the array %s needs a subscript", Symtab[sym].name);
    execerror(msg, NULL);
  }
}


/* need_first - a list may be empty, but not in front of a comma */
need_first(n)
  int n;                /* how many there are before the comma */
{
  if (n == 0)
    execerror("there is nothing in front of the first comma", NULL);
}

setup_call()
{
  if (++funclevel >= MAXFUNCLEVEL)
    execerror("Function calls are nested too deep", NULL);
  numargs[funclevel]  = 0;
  calltype[funclevel] = TypeOfCall;
}


#ifdef UNIX
#define MAXBREAKS	5000
#else
#define MAXBREAKS	128
#endif

int  brsp = 0;
struct
{
  int brkstmt;        /* ptr to the break stmt to resolve   */
  int level;          /* loop level where the break occured */
} BreakList[MAXBREAKS];

addbreak(stmt)
  int stmt;
{
  if (LoopLevel == 0)
    execerror("break is not in a loop or switch", NULL);
  if (brsp >= MAXBREAKS)
  {
    execerror("Maximum number of break statements exceeded.", NULL);
  }

  BreakList[brsp].brkstmt = stmt;
  BreakList[brsp].level   = LoopLevel;
  brsp++;
}

resolve_breaks()
{
  for (brsp--;  brsp >= 0 && BreakList[brsp].level == LoopLevel;  brsp--)
    Prog[BreakList[brsp].brkstmt + 1] = Prog_sp;
  brsp++;
}


int  contsp = 0;

struct
{
  int contstmt;       /* ptr to the continue stmt to resolve   */
  int level;          /* loop depth where the continue occured */
} ContinueList[MAXBREAKS];

addContinue(stmt)
  int stmt;
{
  if (LoopDepth == 0)
    execerror("continue is not in a loop", NULL);
  if (contsp >= MAXBREAKS)
  {
    execerror("Maximum number of continue statements exceeded.", NULL);
  }

  ContinueList[contsp].contstmt = stmt;
  ContinueList[contsp].level    = LoopDepth;
  contsp++;
}

resolveContinues(loopstart)
  int  loopstart;
{
  /* A switch does not count here, as continue is for the loop around it */
  for (contsp--; contsp>=0 && ContinueList[contsp].level>=LoopDepth; contsp--)
    Prog[ContinueList[contsp].contstmt+1] = loopstart;
  contsp++;
  LoopDepth--;
}

/* check_case - each value can have only one case. A value is in the symbol */
/*   table only once.                                                       */
check_case(value)
  int value;
{
  register CASESTMT *ca;

  for (ca = CurrSwitch->cases;  ca;  ca = ca->next)
    if (ca->value == value)
      execerror("a switch has two cases with the same value", NULL);
}

generate_cases()
{
  register CASESTMT *ca;
  int is_svar = (CURRSWITCHTYPE == SVAR);
  
  for (ca = CurrSwitch->cases;  ca;  ca = ca->next)
  {
    code2(CURRSWITCHTYPE, CurrSwitch->var);
    code2((is_svar) ? STRING : NUMBER, ca->value);
    code(NE);
    code2(JZ, ca->case_begin);
  }
  if (CurrSwitch->default_begin)
  {
    code2(JMP, CurrSwitch->default_begin);
  }
}

/*************************** LABEL STUFF **********************************/

LABELINFO *LabelList = NULL;


LABELINFO *LabelLookup(name)
  char *name;
{
  register LABELINFO *p;
  
  for (p = LabelList;  p && strcmp(p->labelname, name);  p = p->next)  ;
  return p;
}

LABELINFO *LabelInstall(name, addr)
  char *name;
  unsigned addr;
{
  register LABELINFO *p;
  
  p = (LABELINFO *) emalloc(sizeof(LABELINFO));
  p->labelname = strsave(name);
  p->addr = addr;
  p->next = LabelList;
  LabelList = p;
  return p;
}

LabelAddGoto(p, addr)
  LABELINFO *p;
  unsigned  addr;
{
  GOTOINFO *g;
  
  g = (GOTOINFO *) emalloc(sizeof(GOTOINFO));
  g->addr = addr;
  g->next = p->gotos;
  p->gotos = g;
}

LabelResolveGotos(p, addr)
  LABELINFO *p;
  unsigned  addr;
{
  GOTOINFO *g, *g2;
  
  for (g = p->gotos;  g;  g = g2)
  {
    g2 = g->next;
    Prog[g->addr] = addr;
    free(g);
  }
  p->gotos = NULL;
}

/* define_labels - gives their address to the labels which were just read. */
/*   The parser calls this when it shifts a token. NOTE: the call was put  */
/*   into the parser in ytab.c by hand, after "valid shift".               */
define_labels()
{
  register LABELINFO *p;
  extern int LabelsPending;

  if (!LabelsPending)
    return;
  for (p = LabelList;  p;  p = p->next)
    if (p->addr == LABEL_PENDING)
    {
      p->addr = Prog_sp;
      LabelResolveGotos(p, Prog_sp);
    }
  LabelsPending = NO;
}

LabelCleanup()
{
  register LABELINFO *p, *p2;
  
  for (p = LabelList;  p;  p = p2)
  {
    if (p->addr == -1)
    {
      char msg[MAXCHARS + 40];
      sprintf(msg, "Undefined label %s", p->labelname);
      execerror(msg);
    }

    p2 = p->next;
    free(p->labelname);
    free(p);
  }
  LabelList = NULL;
}

yytabelem yyexca[] ={
-1, 1,
	0, -1,
	258, 9,
	288, 9,
	289, 9,
	290, 9,
	291, 9,
	503, 9,
	-2, 0,
-1, 78,
	40, 30,
	-2, 114,
	};
# define YYNPROD 130
# define YYLAST 1010
yytabelem yyact[]={

    43,     9,    10,    11,    12,    86,    19,    66,    20,   186,
   187,    97,    67,   199,   208,   202,    95,    93,    42,    94,
   203,    96,   140,    79,    80,    81,    49,   145,   140,    79,
    80,    81,    33,    25,    24,    22,    86,    18,    66,    34,
    30,   200,   168,    67,    90,    40,   143,    21,   118,    39,
    35,   189,   134,   188,    29,    26,    62,    49,   212,   111,
   211,    17,   233,   194,   210,   166,   165,    86,   114,    66,
   113,    91,   215,   204,    67,    97,    16,   242,    82,     4,
    95,    97,   133,   119,   171,    96,    95,    93,    49,    94,
    60,    96,   174,   213,   146,    97,   214,    86,     5,    66,
    95,    93,   142,    94,    67,    96,   121,    31,    28,    86,
   122,    66,   112,   127,     3,    65,    67,    41,   115,    37,
    27,    60,    38,    44,    64,    97,    98,   139,   141,    61,
    95,    93,   201,    94,   185,    96,   184,    97,    98,   144,
    85,    74,    95,    93,    59,    94,    36,    96,    58,    97,
    98,    57,    60,   207,    95,    93,    54,    94,    84,    96,
   197,    72,   186,   187,    13,     9,    10,    11,    12,   170,
     8,     7,     6,    46,    45,    32,    23,    15,    97,    98,
     2,   218,     1,    95,    93,   183,    94,     0,    96,     0,
    97,    98,     0,   217,     0,    95,    93,     0,    94,     0,
    96,     0,    97,    98,     0,     0,   192,    95,    93,     0,
    94,     0,    96,   193,     0,     0,    14,     0,     0,     0,
     0,     0,     0,   175,    77,    78,    79,    80,    81,    83,
    63,    75,    76,    56,   196,    51,    52,     0,     0,    55,
    89,     0,     0,    73,     0,     0,   195,     0,     0,     0,
     0,     0,    87,    88,   175,    77,    78,    79,    80,    81,
    83,    63,    75,    76,    56,     0,    51,    52,   219,   220,
    55,    89,     0,     0,    73,     0,   236,    69,    68,    70,
    71,   101,   102,    87,    88,    48,    77,    78,    79,    80,
    81,    83,    63,    75,    76,    56,   237,    51,    52,     0,
   241,    55,    89,   240,   245,    73,   229,     0,    69,    68,
    70,    71,     0,   124,    87,    88,    77,    78,    79,    80,
    81,    83,    63,   239,     0,     0,     0,   226,    77,    78,
    79,    80,    81,    83,    63,     0,   230,     0,     0,    69,
    68,    70,    71,   123,    87,    88,   120,   103,   104,   105,
   106,   101,   102,     0,    97,    98,    87,    88,   181,    95,
    93,     0,    94,     0,    96,     0,     0,     0,    97,    69,
    68,    70,    71,    95,    93,     0,    94,     0,    96,     0,
    14,    69,    68,    70,    71,   110,   109,    99,   100,   107,
   108,   103,   104,   105,   106,   101,   102,   110,   109,    99,
   100,   107,   108,   103,   104,   105,   106,   101,   102,   110,
   109,    99,   100,   107,   108,   103,   104,   105,   106,   101,
   102,    97,    98,     0,     0,     0,    95,    93,     0,    94,
     0,    96,   117,     0,     0,     0,     0,     0,   110,   109,
    99,   100,   107,   108,   103,   104,   105,   106,   101,   102,
   110,   109,    99,   100,   107,   108,   103,   104,   105,   106,
   101,   102,   110,   109,    99,   100,   107,   108,   103,   104,
   105,   106,   101,   102,    97,    98,     0,   173,    53,    95,
    93,     0,    94,     0,    96,     0,     0,    97,    98,   182,
     0,     0,    95,    93,     0,    94,   167,    96,    97,    98,
     0,     0,     0,    95,    93,     0,    94,     0,    96,    92,
    97,    98,     0,     0,     0,    95,    93,     0,    94,     0,
    96,    97,    98,    47,     0,     0,    95,    93,     0,    94,
     0,    96,    97,    98,     0,     0,     0,    95,    93,     0,
    94,     0,    96,     0,   128,   129,   130,   131,   132,     0,
     0,   216,     0,     0,     0,    53,     0,   221,     0,     0,
     0,     0,   225,     0,   125,   126,   227,   228,     0,     0,
     0,     0,     0,   231,     0,     0,     0,   234,     0,   235,
     0,     0,     0,     0,   238,     0,     0,     0,     0,   243,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,    53,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,   110,   109,    99,   100,   107,   108,
   103,   104,   105,   106,   101,   102,    53,     0,     0,     0,
     0,     0,   107,   108,   103,   104,   105,   106,   101,   102,
     0,     0,     0,     0,     0,     0,   191,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,    53,
    53,     0,     0,    53,     0,     0,     0,     0,     0,     0,
     0,   209,     0,     0,     0,     0,    53,     0,     0,     0,
     0,   110,   109,    99,   100,   107,   108,   103,   104,   105,
   106,   101,   102,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,   232,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,   244,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,   110,   109,    99,   100,   107,   108,
   103,   104,   105,   106,   101,   102,     0,   110,   109,    99,
   100,   107,   108,   103,   104,   105,   106,   101,   102,   109,
    99,   100,   107,   108,   103,   104,   105,   106,   101,   102,
    50,     0,    99,   100,   107,   108,   103,   104,   105,   106,
   101,   102,     0,     0,   100,   107,   108,   103,   104,   105,
   106,   101,   102,     0,     0,     0,   107,   108,   103,   104,
   105,   106,   101,   102,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,   116,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,   135,   136,   137,
   138,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,   147,   148,   149,   150,   151,   152,
   153,   154,   155,   156,   157,   158,   159,   160,   161,   162,
   163,   164,     0,     0,     0,     0,     0,     0,     0,     0,
   169,     0,   172,     0,   176,   177,     0,     0,   178,     0,
     0,     0,     0,     0,   179,   180,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,   190,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,   198,     0,     0,     0,     0,     0,   205,
   206,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,   222,   223,     0,   224,     0,     0,     0,     0,
     0,     0,   172,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,   172 };
yytabelem yypact[]={

 -1000, -1000, -1000, -1000,  -287, -1000,    17,  -221, -1000, -1000,
 -1000,  -283, -1000,   -76,  -223,  -224, -1000,  -225,   -36, -1000,
 -1000, -1000, -1000,    68, -1000,   -37,  -217, -1000,  -226,  -218,
   -43,  -287,    78, -1000,   -44, -1000,   -80, -1000,  -240, -1000,
 -1000,  -123, -1000, -1000,  -287,    29,   -81, -1000,    12, -1000,
   450, -1000, -1000,    11,     9,    59,    43, -1000, -1000,    66,
 -1000, -1000,   252,    -9, -1000, -1000,    71,    71,    71,    71,
  -230,  -230,    62, -1000,   -77, -1000, -1000, -1000, -1000, -1000,
 -1000, -1000,  -236, -1000, -1000,    54, -1000, -1000, -1000, -1000,
 -1000, -1000, -1000,    71,    71,    71,    71,    71,    71,    71,
    71,    71,    71,    71,    71,    71,    71,    71,    71,    71,
    71,     7,     6, -1000, -1000, -1000,   437, -1000, -1000,    71,
    43,    71,   -33,    71,    71, -1000, -1000,    71, -1000, -1000,
 -1000, -1000, -1000,    71,    71,   317, -1000, -1000, -1000, -1000,
 -1000, -1000, -1000,  -265,   -38,   -40,    71,    38,    38, -1000,
 -1000, -1000,   331,   484,   495,    58,    58,   -26,   -26,   -26,
   -26,    44,    44,   473,   461, -1000, -1000, -1000,    -2,   165,
 -1000, -1000,   384, -1000, -1000, -1000,   153,   384,   384,   141,
   384, -1000,    71,  -112, -1000, -1000,  -242,    15,    71,    71,
   112,  -253, -1000,    -2,     5,    -1,    -3,    52,   384, -1000,
  -265,    14, -1000, -1000, -1000,   100,    88, -1000, -1000, -1000,
 -1000,    71,    71, -1000,    71, -1000, -1000, -1000, -1000, -1000,
 -1000,    71,   384,   384,   384, -1000,    -2,    -2, -1000,     3,
    -2, -1000, -1000, -1000, -1000, -1000, -1000, -1000,    71, -1000,
 -1000,    36, -1000,    -2, -1000, -1000 };
yytabelem yypgo[]={

     0,   182,   180,   114,    79,    98,   177,   176,   175,   174,
   173,   172,   171,   170,   164,   432,   161,   346,   160,   158,
   477,   110,   770,    59,   156,    48,    42,   151,   148,   144,
    84,    63,   141,    41,   140,   136,   134,   132,   129,    56,
   124,   115,   113,    78 };
yytabelem yyr1[]={

     0,     1,     1,     2,     7,     6,     8,     8,     8,     3,
     5,     4,     4,    11,    11,    11,    11,    11,    12,    12,
    12,    12,    12,    12,    13,    14,    15,    16,    19,    19,
    19,     9,     9,     9,    21,    21,    20,    20,    20,    20,
    20,    20,    20,    20,    20,    20,    20,    20,    20,    20,
    20,    25,    29,    28,    27,    32,    34,    33,    33,    33,
    35,    36,    37,    37,    24,    26,    23,    17,    10,    31,
    18,    18,    18,    30,    30,    22,    22,    22,    22,    22,
    22,    22,    22,    22,    22,    22,    22,    22,    22,    22,
    22,    22,    22,    22,    22,    22,    22,    22,    22,    22,
    22,    22,    22,    22,    22,    22,    22,    22,    22,    22,
    38,    38,    38,    38,    39,    39,    39,    39,    41,    41,
    40,    40,    40,    40,    43,    42,    42,    42,    42,    42 };
yytabelem yyr2[]={

     0,     0,     4,    29,     3,     1,     1,     3,     7,     1,
     1,     0,     6,     5,    11,     7,    13,     2,     3,     3,
     3,     5,     3,     5,    13,     5,    11,     3,     3,     3,
     3,     0,     5,     7,     1,     4,     2,     5,     7,     7,
     5,     4,     5,     7,     9,    19,     2,    15,    37,     7,
     2,     7,     3,     3,     9,     9,     3,     2,     2,     4,
    13,    11,     3,     3,     3,     1,     1,     1,     1,     1,
     0,     3,     7,     1,     3,     3,    13,    13,     3,     3,
     3,     7,     7,     7,     7,     7,     7,     5,     5,     7,
     7,     7,     7,     7,     7,     7,     7,     7,     7,     7,
     7,     7,     5,     7,     7,     5,     5,     5,     5,     7,
     3,     3,     9,     9,     3,     3,     3,     3,     3,     3,
     5,     5,    11,    11,     2,     3,     3,     3,     3,     3 };
yytabelem yychk[]={

 -1000,    -1,    -2,    -3,    -4,    -5,   -11,   -12,   -13,   288,
   289,   290,   291,   -14,   503,    -6,    59,    44,   258,   289,
   291,   123,   258,    -7,   258,   258,    91,    -5,    40,    91,
   257,    -4,    -8,   258,   257,    93,    -3,    41,    44,    93,
   125,    -4,   258,   123,    -4,    -9,   -10,   -20,   256,    59,
   -22,   268,   269,   -15,   -24,   272,   266,   -27,   -28,   -29,
   123,   -38,   -39,   263,   -40,   -41,    40,    45,   311,   310,
   312,   313,   -16,   276,   -32,   264,   265,   257,   258,   259,
   260,   261,   -43,   262,   -19,   -34,    38,   285,   286,   273,
   125,    59,    59,    43,    45,    42,    47,    37,    38,   299,
   300,   307,   308,   303,   304,   305,   306,   301,   302,   298,
   297,   -23,   -23,    59,    59,    59,   -22,   -15,   -25,    40,
   -17,    40,   -21,    91,    61,   312,   313,   -42,   292,   293,
   294,   295,   296,    91,    61,   -22,   -22,   -22,   -22,   -39,
   258,   -39,    40,   123,   -39,   263,    40,   -22,   -22,   -22,
   -22,   -22,   -22,   -22,   -22,   -22,   -22,   -22,   -22,   -22,
   -22,   -22,   -22,   -22,   -22,    59,    59,    59,   -26,   -22,
   -25,   -30,   -22,   -20,   125,   256,   -22,   -22,   -22,   -22,
   -22,    41,   -17,   -33,   -35,   -36,   274,   275,    91,    91,
   -22,   -20,    41,   -26,   -31,    93,    93,   -18,   -22,   125,
   -33,   -37,   257,   262,    58,   -22,   -22,    41,   267,   -20,
    59,    61,    61,    41,    44,    58,   -17,    93,    93,   -23,
   -23,   -17,   -22,   -22,   -22,   -17,   -21,   -17,   -17,   -30,
   -21,   -17,   -20,    59,   -17,   -17,   -26,   -23,   -17,   -30,
   -31,   -23,    41,   -17,   -20,   -23 };
yytabelem yydef[]={

     1,    -2,     2,    11,    10,     5,     0,     0,    17,    18,
    19,    20,    22,     0,     0,     0,    12,     0,    13,    21,
    23,    10,    25,     0,     4,    15,     0,    11,     6,     0,
     0,     9,     0,     7,     0,    14,     0,    11,     0,    16,
    24,     0,     8,    11,    31,    68,     0,    32,    50,    36,
     0,    66,    66,    78,     0,     0,     0,    46,    67,     0,
    34,    75,   111,   119,    79,    80,     0,     0,     0,     0,
     0,     0,     0,    64,     0,    53,    52,   110,    -2,   115,
   116,   117,     0,   118,    27,     0,   124,    28,    29,    56,
     3,    33,    37,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
     0,     0,     0,    40,    41,    42,     0,    78,    65,     0,
     0,    73,     0,     0,     0,   106,   108,     0,   125,   126,
   127,   128,   129,     0,     0,     0,    87,    88,   102,   105,
   114,   107,    67,     0,   120,   121,     0,    82,    83,    84,
    85,    86,    89,    90,    91,    92,    93,    94,    95,    96,
    97,    98,    99,   100,   101,    38,    39,    43,     0,     0,
    65,    69,    74,    35,    49,    50,     0,   104,   109,     0,
   103,    81,    70,     0,    57,    58,     0,     0,     0,     0,
     0,    44,    51,     0,     0,   112,   113,     0,    71,    54,
    59,     0,    62,    63,    67,     0,     0,    55,    66,    66,
    67,     0,     0,    26,     0,    67,    34,   122,   123,    67,
    67,    73,    76,    77,    72,    34,    67,     0,    47,     0,
    67,    61,    67,    65,    60,    45,    66,    67,    73,    69,
    66,     0,    67,     0,    66,    48 };
typedef struct { char *t_name; int t_val; } yytoktype;
#ifndef YYDEBUG
#	define YYDEBUG	1	/* allow debugging */
#endif

#if YYDEBUG

yytoktype yytoks[] =
{
	"NUMBER",	257,
	"NVAR",	258,
	"UNVAR",	259,
	"LVAR",	260,
	"ULVAR",	261,
	"STRING",	262,
	"SVAR",	263,
	"WHILE",	264,
	"FOR",	265,
	"IF",	266,
	"ELSE",	267,
	"BREAK",	268,
	"CONTINUE",	269,
	"ASSIGN",	270,
	"CALL",	271,
	"RETURN",	272,
	"SWITCH",	273,
	"CASE",	274,
	"DEFAULT",	275,
	"GOTO",	276,
	"JMP",	277,
	"JZ",	278,
	"DEREF",	279,
	"ASSIGN_STR",	280,
	"ASSIGN_NUM",	281,
	"ASSIGN_NARRAY",	282,
	"ASSIGN_SARRAY",	283,
	"SWAP",	284,
	"EDFUNCTION",	285,
	"PRIMITIVE",	286,
	"MACROCALL",	287,
	"STR",	288,
	"INT",	289,
	"UNSIGNED",	290,
	"LONG",	291,
	"=",	61,
	"ADD_ASSN",	292,
	"SUB_ASSN",	293,
	"MUL_ASSN",	294,
	"DIV_ASSN",	295,
	"MOD_ASSN",	296,
	"OR",	297,
	"AND",	298,
	"BITOR",	299,
	"BITXOR",	300,
	"&",	38,
	"EQ",	301,
	"NE",	302,
	"GT",	303,
	"GE",	304,
	"LT",	305,
	"LE",	306,
	"LSHIFT",	307,
	"RSHIFT",	308,
	"+",	43,
	"-",	45,
	"*",	42,
	"/",	47,
	"%",	37,
	"UNARYMINUS",	309,
	"NOT",	310,
	"BITNOT",	311,
	"INC",	312,
	"DEC",	313,
	"CLRSTACK",	500,
	"ADDR",	501,
	"ADDR2",	502,
	"STRUCT",	503,
	"-unknown-",	-1	/* ends search */
};

char * yyreds[] =
{
	"-no such reduction-",
      "maclist : /* empty */",
      "maclist : maclist macrodef",
      "macrodef : startgbl decls endgbl initdef $funcid '(' paramlist ')' decls '{' decls list end '}'",
      "$funcid : NVAR",
      "initdef : /* empty */",
      "paramlist : /* empty */",
      "paramlist : NVAR",
      "paramlist : paramlist ',' NVAR",
      "startgbl : /* empty */",
      "endgbl : /* empty */",
      "decls : /* empty */",
      "decls : decls dcl ';'",
      "dcl : type NVAR",
      "dcl : type NVAR '[' NUMBER ']'",
      "dcl : dcl ',' NVAR",
      "dcl : dcl ',' NVAR '[' NUMBER ']'",
      "dcl : struct",
      "type : STR",
      "type : INT",
      "type : UNSIGNED",
      "type : UNSIGNED INT",
      "type : LONG",
      "type : UNSIGNED LONG",
      "struct : $struct '{' endgbl decls startgbl '}'",
      "$struct : STRUCT NVAR",
      "call : $func '(' $start exprlist ')'",
      "$func : calltype",
      "calltype : EDFUNCTION",
      "calltype : PRIMITIVE",
      "calltype : NVAR",
      "list : /* empty */",
      "list : list stmt",
      "list : list error ';'",
      "stmtlist : /* empty */",
      "stmtlist : stmtlist stmt",
      "stmt : ';'",
      "stmt : expr ';'",
      "stmt : BREAK $jmp ';'",
      "stmt : CONTINUE $jmp ';'",
      "stmt : call ';'",
      "stmt : goto ';'",
      "stmt : RETURN ';'",
      "stmt : RETURN expr ';'",
      "stmt : IF cond $jz stmt",
      "stmt : IF cond $jz stmt ELSE $jmp $start stmt $start",
      "stmt : switch",
      "stmt : while $start cond $jz stmt $jmp $start",
      "stmt : for '(' expro $clr ';' $start expro ';' $jz $jmp $start expro $clr $jmp ')' $start stmt $jmp",
      "stmt : '{' stmtlist '}'",
      "stmt : error",
      "cond : '(' expr ')'",
      "for : FOR",
      "while : WHILE",
      "switch : $switch '{' caselist '}'",
      "$switch : $$switch '(' expr ')'",
      "$$switch : SWITCH",
      "caselist : case",
      "caselist : default",
      "caselist : caselist caselist",
      "case : CASE switchval ':' $start stmtlist $start",
      "default : DEFAULT ':' $start stmtlist $start",
      "switchval : NUMBER",
      "switchval : STRING",
      "goto : GOTO",
      "$jz : /* empty */",
      "$jmp : /* empty */",
      "$start : /* empty */",
      "end : /* empty */",
      "$clr : /* empty */",
      "exprlist : /* empty */",
      "exprlist : expr",
      "exprlist : exprlist ',' expr",
      "expro : /* empty */",
      "expro : expr",
      "expr : nexpr",
      "expr : nvar '[' expr ']' '=' expr",
      "expr : SVAR '[' expr ']' '=' expr",
      "expr : call",
      "expr : addr",
      "expr : sexpr",
      "expr : '(' expr ')'",
      "expr : expr '+' expr",
      "expr : expr '-' expr",
      "expr : expr '*' expr",
      "expr : expr '/' expr",
      "expr : expr '%' expr",
      "expr : '-' expr",
      "expr : BITNOT expr",
      "expr : expr '&' expr",
      "expr : expr BITOR expr",
      "expr : expr BITXOR expr",
      "expr : expr LSHIFT expr",
      "expr : expr RSHIFT expr",
      "expr : expr GT expr",
      "expr : expr GE expr",
      "expr : expr LT expr",
      "expr : expr LE expr",
      "expr : expr EQ expr",
      "expr : expr NE expr",
      "expr : expr AND expr",
      "expr : expr OR expr",
      "expr : NOT expr",
      "expr : SVAR '=' expr",
      "expr : nvar '=' expr",
      "expr : INC nvar",
      "expr : nvar INC",
      "expr : DEC nvar",
      "expr : nvar DEC",
      "expr : nvar assn_op expr",
      "nexpr : NUMBER",
      "nexpr : nvar",
      "nexpr : nvar '[' expr ']'",
      "nexpr : SVAR '[' expr ']'",
      "nvar : NVAR",
      "nvar : UNVAR",
      "nvar : LVAR",
      "nvar : ULVAR",
      "sexpr : STRING",
      "sexpr : SVAR",
      "addr : addr_op nvar",
      "addr : addr_op SVAR",
      "addr : addr_op nvar '[' expr ']'",
      "addr : addr_op SVAR '[' expr ']'",
      "addr_op : '&'",
      "assn_op : ADD_ASSN",
      "assn_op : SUB_ASSN",
      "assn_op : MUL_ASSN",
      "assn_op : DIV_ASSN",
      "assn_op : MOD_ASSN",
};
#endif /* YYDEBUG */
/*      @(#)yaccpar     1.9     */
 
/*
** Skeleton parser driver for yacc output
*/
 
/*
** yacc user known macros and defines
*/
#define YYERROR         goto yyerrlab
#define YYACCEPT        return(0)
#define YYABORT         return(1)
#define YYBACKUP( newtoken, newvalue )\
{\
        if ( yychar >= 0 || ( yyr2[ yytmp ] >> 1 ) != 1 )\
        {\
                yyerror( "syntax error - cannot backup", NULL );\
                goto yyerrlab;\
        }\
        yychar = newtoken;\
        yystate = *yyps;\
        yylval = newvalue;\
        goto yynewstate;\
}
#define YYRECOVERING()  (!!yyerrflag)
#ifndef YYDEBUG
#       define YYDEBUG  1       /* make debugging available */
#endif
 
/*
** user known globals
*/
int yydebug;                    /* set to 1 to get debugging */
 
/*
** driver internal defines
*/
#define YYFLAG          (-1000)
 
/*
** global variables used by the parser
*/
YYSTYPE yyv[ YYMAXDEPTH+1 ];    /* value stack, the first is not used */
int yys[ YYMAXDEPTH+1 ];        /* state stack, the first is not used */
char *yydisplay();
 
YYSTYPE *yypv;                  /* top of value stack */
int *yyps;                      /* top of state stack */
 
int yystate;                    /* current state */
int yytmp;                      /* extra var (lasts between blocks) */
 
int yynerrs;                    /* number of errors */
int yyerrflag;                  /* error recovery flag */
int yychar;                     /* current input token number */
 
 
 
/*
** yyparse - return 0 if worked, 1 if syntax error not recovered from
*/
int
yyparse()
{
        register YYSTYPE *yypvt;        /* top of value stack for $vars */
 
        /*
        ** Initialize externals - yyparse may be called more than once
        */
        yypv = &yyv[0];
        yyps = &yys[0];
        yystate = 0;
        yytmp = 0;
        yynerrs = 0;
        yyerrflag = 0;
        yychar = -1;
 
        goto yystack;
        {
                register YYSTYPE *yy_pv;        /* top of value stack */
                register int *yy_ps;            /* top of state stack */
                register int yy_state;          /* current state */
                register int  yy_n;             /* internal state number info */
 
                /*
                ** get globals into registers.
                ** branch to here only if YYBACKUP was called.
                */
        yynewstate:
                yy_pv = yypv;
                yy_ps = yyps;
                yy_state = yystate;
                goto yy_newstate;
 
                /*
                ** get globals into registers.
                ** either we just started, or we just finished a reduction
                */
        yystack:
                yy_pv = yypv;
                yy_ps = yyps;
                yy_state = yystate;
 
                /*
                ** top of for (;;) loop while no reductions done
                */
        yy_stack:
                /*
                ** put a state and value onto the stacks
                */
#if YYDEBUG
                /*
                ** if debugging, look up token value in list of value vs.
                ** name pairs.  0 and negative (-1) are special values.
                ** Note: linear search is used since time is not a real
                ** consideration while debugging.
                */
                if ( yydebug )
                {
                        register int yy_i;
 
                        printf( "State %d, token ", yy_state );
                        if ( yychar == 0 )
                                printf( "end-of-file\n" );
                        else if ( yychar < 0 )
                                printf( "-none-\n" );
                        else
                        {
                                for ( yy_i = 0; yytoks[yy_i].t_val >= 0;
                                        yy_i++ )
                                {
                                        if ( yytoks[yy_i].t_val == yychar )
                                                break;
                                }
                                printf( "%s\n", yytoks[yy_i].t_name );
                        }
                }
#endif /* YYDEBUG */
                if ( ++yy_ps >= &yys[ YYMAXDEPTH ] )    /* room on stack? */
                {
                        yyerror( "yacc stack overflow", NULL );
                        YYABORT;
                }
                *yy_ps = yy_state;
                *++yy_pv = yyval;
 
                /*
                ** we have a new state - find out what to do
                */
        yy_newstate:
                if ( ( yy_n = yypact[ yy_state ] ) <= YYFLAG )
                        goto yydefault;         /* simple state */
#if YYDEBUG
                /*
                ** if debugging, need to mark whether new token grabbed
                */
                yytmp = yychar < 0;
#endif
                if ( ( yychar < 0 ) && ( ( yychar = yylex() ) < 0 ) )
                        yychar = 0;             /* reached EOF */
#if YYDEBUG
                if ( yydebug && yytmp )
                {
                        register int yy_i;
 
                        printf( "Received token " );
                        if ( yychar == 0 )
                                printf( "end-of-file\n" );
                        else if ( yychar < 0 )
                                printf( "-none-\n" );
                        else
                        {
                                for ( yy_i = 0; yytoks[yy_i].t_val >= 0;
                                        yy_i++ )
                                {
                                        if ( yytoks[yy_i].t_val == yychar )
                                                break;
                                }
                                printf( "%s\n", yytoks[yy_i].t_name );
                        }
                }
#endif /* YYDEBUG */
                if ( ( ( yy_n += yychar ) < 0 ) || ( yy_n >= YYLAST ) )
                        goto yydefault;
                if ( yychk[ yy_n = yyact[ yy_n ] ] == yychar )  /*valid shift*/
                {
                        define_labels();        /* see int.y */
                        yychar = -1;
                        yyval = yylval;
                        yy_state = yy_n;
                        if ( yyerrflag > 0 )
                                yyerrflag--;
                        goto yy_stack;
                }
 
        yydefault:
                if ( ( yy_n = yydef[ yy_state ] ) == -2 )
                {
#if YYDEBUG
                        yytmp = yychar < 0;
#endif
                        if ( ( yychar < 0 ) && ( ( yychar = yylex() ) < 0 ) )
                                yychar = 0;             /* reached EOF */
#if YYDEBUG
                        if ( yydebug && yytmp )
                        {
                                register int yy_i;
 
                                printf( "Received token " );
                                if ( yychar == 0 )
                                        printf( "end-of-file\n" );
                                else if ( yychar < 0 )
                                        printf( "-none-\n" );
                                else
                                {
                                        for ( yy_i = 0;
                                                yytoks[yy_i].t_val >= 0;
                                                yy_i++ )
                                        {
                                                if ( yytoks[yy_i].t_val
                                                        == yychar )
                                                {
                                                        break;
                                                }
                                        }
                                        printf( "%s\n", yytoks[yy_i].t_name );
                                }
                        }
#endif /* YYDEBUG */
                        /*
                        ** look through exception table
                        */
                        {
                                register int *yyxi = yyexca;
 
                                while ( ( *yyxi != -1 ) ||
                                        ( yyxi[1] != yy_state ) )
                                {
                                        yyxi += 2;
                                }
                                while ( ( *(yyxi += 2) >= 0 ) &&
                                        ( *yyxi != yychar ) )
                                        ;
                                if ( ( yy_n = yyxi[1] ) < 0 )
                                        YYACCEPT;
                        }
                }
 
                /*
                ** check for syntax error
                */
                if ( yy_n == 0 )        /* have an error */
                {
                        /* no worry about speed here! */
                        switch ( yyerrflag )
                        {
                        int yyn;
                        case 0:         /* new error */
    if ((yyn = yypact[yystate]) > YYFLAG && yyn < YYLAST)
    {
      register int x;
      for (x = (yyn > 0) ? yyn : 0;  x < YYLAST;  x++)
        if (yychk[yyact[x]] == x - yyn && x - yyn != YYERRCODE)
          yyerror(NULL, yydisplay(x - yyn));
    }
    yyerror(NULL, NULL);
                                goto skip_init;
                        yyerrlab:
                                /*
                                ** get globals into registers.
                                ** we have a user generated syntax type error
                                */
                                yy_pv = yypv;
                                yy_ps = yyps;
                                yy_state = yystate;
                                yynerrs++;
                        skip_init:
                        case 1:
                        case 2:         /* incompletely recovered error */
                                        /* try again... */
                                yyerrflag = 3;
                                /*
                                ** find state where "error" is a legal
                                ** shift action
                                */
                                while ( yy_ps > yys )
                                {
                                        yy_n = yypact[ *yy_ps ] + YYERRCODE;
                                        if ( yy_n >= 0 && yy_n < YYLAST &&
                                                yychk[yyact[yy_n]] == YYERRCODE)                                        {
                                                /*
                                                ** simulate shift of "error"
                                                */
                                                yy_state = yyact[ yy_n ];
                                                goto yy_stack;
                                        }
                                        /*
                                        ** current state has no shift on
                                        ** "error", pop stack
                                        */
#if YYDEBUG
#       define _POP_ "Error recovery pops state %d, uncovers state %d\n"
                                        if ( yydebug )
                                                printf( _POP_, *yy_ps,
                                                        yy_ps[-1] );
#       undef _POP_
#endif
                                        yy_ps--;
                                        yy_pv--;
                                }
                                /*
                                ** there is no state on stack with "error" as
                                ** a valid shift.  give up.
                                */
                                YYABORT;
                        case 3:         /* no shift yet; eat a token */
#if YYDEBUG
                                /*
                                ** if debugging, look up token in list of
                                ** pairs.  0 and negative shouldn't occur,
                                ** but since timing doesn't matter when
                                ** debugging, it doesn't hurt to leave the
                                ** tests here.
                                */
                                if ( yydebug )
                                {
                                        register int yy_i;
 
                                        printf( "Error recovery discards " );
                                        if ( yychar == 0 )
                                                printf( "token end-of-file\n" );
                                        else if ( yychar < 0 )
                                                printf( "token -none-\n" );
                                        else
                                        {
                                                for ( yy_i = 0;
                                                        yytoks[yy_i].t_val >= 0;
                                                        yy_i++ )
                                                {
                                                        if ( yytoks[yy_i].t_val
                                                                == yychar )
                                                        {
                                                                break;
                                                        }
                                                }
                                                printf( "token %s\n",
                                                        yytoks[yy_i].t_name );
                                        }
                                }
#endif /* YYDEBUG */
                                if ( yychar == 0 )      /* reached EOF. quit */
                                        YYABORT;
                                yychar = -1;
                                goto yy_newstate;
                        }
                }/* end if ( yy_n == 0 ) */
                /*
                ** reduction by production yy_n
                ** put stack tops, etc. so things right after switch
                */
#if YYDEBUG
                /*
                ** if debugging, print the string that is the user's
                ** specification of the reduction which is just about
                ** to be done.
                */
                if ( yydebug )
                        printf( "Reduce by (%d) \"%s\"\n",
                                yy_n, yyreds[ yy_n ] );
#endif
                yytmp = yy_n;                   /* value to switch over */
                yypvt = yy_pv;                  /* $vars top of value stack */
                /*
                ** Look in goto table for next state
                ** Sorry about using yy_state here as temporary
                ** register variable, but why not, if it works...
                ** If yyr2[ yy_n ] doesn't have the low order bit
                ** set, then there is no action to be done for
                ** this reduction.  So, no saving & unsaving of
                ** registers done.  The only difference between the
                ** code just after the if and the body of the if is
                ** the goto yy_stack in the body.  This way the test
                ** can be made before the choice of what to do is needed.
                */
                {
                        /* length of production doubled with extra bit */
                        register int yy_len = yyr2[ yy_n ];
 
                        if ( !( yy_len & 01 ) )
                        {
                                yy_len >>= 1;
                                yyval = ( yy_pv -= yy_len )[1]; /* $$ = $1 */
                                yy_state = yypgo[ yy_n = yyr1[ yy_n ] ] +
                                        *( yy_ps -= yy_len ) + 1;
                                if ( yy_state >= YYLAST ||
                                        yychk[ yy_state =
                                        yyact[ yy_state ] ] != -yy_n )
                                {
                                        yy_state = yyact[ yypgo[ yy_n ] ];
                                }
                                goto yy_stack;
                        }
                        yy_len >>= 1;
                        yyval = ( yy_pv -= yy_len )[1]; /* $$ = $1 */
                        yy_state = yypgo[ yy_n = yyr1[ yy_n ] ] +
                                *( yy_ps -= yy_len ) + 1;
                        if ( yy_state >= YYLAST ||
                                yychk[ yy_state = yyact[ yy_state ] ] != -yy_n )
                        {
                                yy_state = yyact[ yypgo[ yy_n ] ];
                        }
                }
                                        /* save until reenter driver code */
                yystate = yy_state;
                yyps = yy_ps;
                yypv = yy_pv;
        }
        /*
        ** code supplied by user is placed in this switch
        */
        switch( yytmp )
        {
                
case 3:{
            yyval = inst_macdef(yypvt[-9], nparams);
            LabelCleanup();
          } break;
case 4:{ yyval = yypvt[-0]; } break;
case 5:{
            extern int AtEndOfFile;
            if (AtEndOfFile && yychar == 0)
              YYACCEPT;         /* there were only declarations at the end */
            init_def();
          } break;
case 6:{ nparams = 0; } break;
case 7:{ nparams = 1; add_param(yypvt[-0]); } break;
case 8:{ need_first(nparams);  nparams++;  add_param(yypvt[-0]); } break;
case 9:{ GlobalsOn = 1; } break;
case 10:{ GlobalsOn = 0; } break;
case 13:{ yyval = yypvt[-1];  declare(yypvt[-0], yypvt[-1], 0, NO); } break;
case 14:{ yyval = yypvt[-4];  declare(yypvt[-3], yypvt[-4], Symtab[yypvt[-1]].u.nval, YES); } break;
case 15:{ yyval = yypvt[-2];  declare(yypvt[-0], yypvt[-2], 0, NO); } break;
case 16:{ yyval = yypvt[-5];  declare(yypvt[-3], yypvt[-5], Symtab[yypvt[-1]].u.nval, YES); } break;
case 18:{ yyval = SVAR;  } break;
case 19:{ yyval = NVAR;  } break;
case 20:{ yyval = UNVAR; } break;
case 21:{ yyval = UNVAR; } break;
case 22:{ yyval = LVAR;  } break;
case 23:{ yyval = ULVAR; } break;
case 24:{
             Symtab[yypvt[-5]].u.record_end = Sym_sp;
             end_struct();
          } break;
case 25:{
            start_struct(yypvt[-0]);
            yyval = yypvt[-0];
          } break;
case 26:{
              code3(calltype[funclevel], yypvt[-4], numargs[funclevel]);
              funclevel--;
              yyval = yypvt[-2] - 2;    /* ptr to the place for the ptr to next stmt */
            } break;
case 27:{
              setup_call();   yyval = yypvt[-0];
            } break;
case 28:{ TypeOfCall = EDFUNCTION;  yyval = yypvt[-0];  } break;
case 29:{ TypeOfCall = PRIMITIVE;   yyval = yypvt[-0];  } break;
case 30:{ TypeOfCall = MACROCALL;   yyval = yypvt[-0];  } break;
case 32:{ yyval = yypvt[-1]; } break;
case 33:{ yyerror("Syntax error", NULL);  yyerrok; } break;
case 34:{ yyval = Prog_sp; } break;
case 37:{ yyval = code(CLRSTACK); } break;
case 38:{
            addbreak(yypvt[-1]);
          } break;
case 39:{
            addContinue(yypvt[-1]);
          } break;
case 40:{ yyval = code(CLRSTACK); } break;
case 42:{ yyval = code(RETURN); } break;
case 43:{ yyval = code(RETURN); } break;
case 44:{
            Prog[yypvt[-1] + 1] = Prog_sp;
          } break;
case 45:{
            Prog[yypvt[-6] + 1] = yypvt[-2];
            Prog[yypvt[-3] + 1] = yypvt[-0];
          } break;
case 47:{
            Prog[yypvt[-3] + 1] = yypvt[-0];
            Prog[yypvt[-1] + 1] = yypvt[-5];
            resolve_breaks();
            resolveContinues(yypvt[-5]);
            LoopLevel--;
          } break;
case 48:{
            if (yypvt[-12] == yypvt[-9])             /* there was no test (ie - for(;;)) */
            {
              Prog[yypvt[-9]]   = JMP;      /* turn the 'JZ next' into 'JMP stmt' */
              Prog[yypvt[-9]+1] = yypvt[-2];
            }
            else                     /* there WAS a test portion       */
              Prog[yypvt[-9]+1] = Prog_sp;  /* when test is FALSE, goto next stmt */
            Prog[yypvt[-8]+ 1] = yypvt[-2];      /* else goto for's stmt body      */
            Prog[yypvt[-4]+ 1] = yypvt[-12];       /* after incr, goto start of test */
            Prog[yypvt[-0]+ 1] = yypvt[-7];      /* after stmts, goto incr portion */
            resolve_breaks();
            resolveContinues(yypvt[-7]);  /* continues go to the incr portion */
            LoopLevel--;
          } break;
case 49:{ yyval = yypvt[-1]; } break;
case 51:{ yyval = yypvt[-1]; } break;
case 52:{ LoopLevel++;  LoopDepth++; } break;
case 53:{ LoopLevel++;  LoopDepth++; } break;
case 54:{
            SWITCHSTMT *oldsw;

            addbreak(code(JMP));        /* jump around the dispatcher */
            code(0);
            Prog[yypvt[-3] + 1] = Prog_sp;     /* resolve the jump to dispatcher */
            generate_cases();
            resolve_breaks();
            oldsw = CurrSwitch;
            CurrSwitch = CurrSwitch->next;
            free(oldsw);
            LoopLevel--;
          } break;
case 55:{
            /* assign the expr to the temp variable */
            code3(DEREF, yypvt[-3], ASSIGN_NUM);
      	    code(CLRSTACK);	/*  ASSIGN_NUM puts value back on stack  */
            /* return the of the jump to dispatcher instruction  */
            yyval = code2(JMP, 0);
          } break;
case 56:{
            SWITCHSTMT *sw = (SWITCHSTMT *) emalloc(sizeof(SWITCHSTMT));
            sw->next = CurrSwitch;
            CurrSwitch = sw;
            /* Make a temporary variable to put the switch expr into */
            yyval = CurrSwitch->var = install("CASETMP$$$", NVAR, 0, NULL);
            LoopLevel++;
          } break;
case 60:{
            CASESTMT *ca = (CASESTMT *) emalloc(sizeof(CASESTMT));
            check_case(yypvt[-4]);
            ca->value = yypvt[-4];
            ca->case_begin = yypvt[-2];
            ca->case_end   = yypvt[-0];
            makelist(&CurrSwitch->cases, ca);
          } break;
case 61:{
            if (CurrSwitch->default_begin)
              execerror("a switch can have only one default", NULL);
            CurrSwitch->default_begin = yypvt[-2];
            CurrSwitch->default_end   = yypvt[-0];
          } break;
case 62:{
             yyval = yypvt[-0];
           } break;
case 63:{
             CURRSWITCHTYPE = SVAR;
             yyval = yypvt[-0];
           } break;
case 64:{
              LABELINFO *p;
              char buf[MAXCHARS];
              get_label_name(buf);
              code(JMP);
              if ((p = LabelLookup(buf)) == NULL)
              {
                p = LabelInstall(buf, -1);
                LabelAddGoto(p, Prog_sp);
                code(0);
              }
              else
              {
                if (p->addr == -1)
                {
                  LabelAddGoto(p, Prog_sp);
                  code(0);
                }
                else
                  code(p->addr);
              }
           } break;
case 65:{ yyval = code2(JZ, 0); } break;
case 66:{ yyval = code2(JMP,0); } break;
case 67:{ yyval = Prog_sp;      } break;
case 68:{ code(STOP);  yyval = Prog_sp; } break;
case 69:{ yyval = code(CLRSTACK); } break;
case 71:{ numargs[funclevel] = 1; } break;
case 72:{ need_first(numargs[funclevel]);  numargs[funclevel]++; } break;
case 73:{ yyval = Prog_sp; } break;
case 74:{ yyval = yypvt[-0];      } break;
case 75:{ yyval = yypvt[-0]; } break;
case 76:{ need_array(yypvt[-5]);  yyval = code2(ASSIGN_NARRAY, yypvt[-5]);   } break;
case 77:{ need_array(yypvt[-5]);  yyval = code2(ASSIGN_SARRAY, yypvt[-5]);   } break;
case 78:{ yyval = yypvt[-0]; } break;
case 79:{ yyval = yypvt[-0]; } break;
case 80:{ yyval = yypvt[-0]; } break;
case 81:{ yyval = yypvt[-1]; } break;
case 82:{ yyval = code('+'); } break;
case 83:{ yyval = code('-'); } break;
case 84:{ yyval = code('*'); } break;
case 85:{ yyval = code('/'); } break;
case 86:{ yyval = code('%'); } break;
case 87:{ yyval=yypvt[-0];  code(UNARYMINUS); } break;
case 88:{ yyval=yypvt[-0];  code(BITNOT); } break;
case 89:{ yyval = code('&'); } break;
case 90:{ yyval = code(BITOR);   } break;
case 91:{ yyval = code(BITXOR);  } break;
case 92:{ yyval = code(LSHIFT);  } break;
case 93:{ yyval = code(RSHIFT);  } break;
case 94:{ yyval = code(GT);  } break;
case 95:{ yyval = code(GE);  } break;
case 96:{ yyval = code(LT);  } break;
case 97:{ yyval = code(LE);  } break;
case 98:{ yyval = code(EQ);  } break;
case 99:{ yyval = code(NE);  } break;
case 100:{ yyval = code(AND); } break;
case 101:{ yyval = code(OR);  } break;
case 102:{ yyval = yypvt[-0];  code(NOT); } break;
case 103:{ no_array(yypvt[-2]);  yyval = code3(DEREF, yypvt[-2], ASSIGN_STR);   } break;
case 104:{ no_array(yypvt[-2]);  yyval = code3(DEREF, yypvt[-2], ASSIGN_NUM);   } break;
case 105:{ no_array(yypvt[-0]);  yyval = code2(INC, yypvt[-0]);  code2(NVAR, yypvt[-0]); } break;
case 106:{ no_array(yypvt[-1]);  yyval = code2(NVAR, yypvt[-1]);  code2(INC, yypvt[-1]); } break;
case 107:{ no_array(yypvt[-0]);  yyval = code2(DEC, yypvt[-0]);  code2(NVAR, yypvt[-0]); } break;
case 108:{ no_array(yypvt[-1]);  yyval = code2(NVAR, yypvt[-1]);  code2(DEC, yypvt[-1]); } break;
case 109:{ 
            no_array(yypvt[-2]);
            code2(NVAR, yypvt[-2]);
            if (yypvt[-1] != '+' && yypvt[-1] != '*')
              code(SWAP);
            code(yypvt[-1]);
            yyval = code3(DEREF, yypvt[-2], ASSIGN_NUM);  /* leaves the value */
          } break;
case 110:{ yyval = code2(NUMBER, yypvt[-0]); } break;
case 111:{ no_array(yypvt[-0]);  yyval = code2(NVAR, yypvt[-0]);   } break;
case 112:{ need_array(yypvt[-3]);  yyval = code2(NVAR, yypvt[-3]);    } break;
case 113:{ need_array(yypvt[-3]);  yyval = code2(SVAR, yypvt[-3]);    } break;
case 114:{ yyval = yypvt[-0]; } break;
case 115:{ yyval = yypvt[-0]; } break;
case 116:{ yyval = yypvt[-0]; } break;
case 117:{ yyval = yypvt[-0]; } break;
case 118:{ yyval = code2(STRING, yypvt[-0]); } break;
case 119:{ no_array(yypvt[-0]);  yyval = code2(SVAR,   yypvt[-0]); } break;
case 120:{ yyval = code2(ADDR,  yypvt[-0]); } break;
case 121:{ yyval = code2(ADDR,  yypvt[-0]); } break;
case 122:{ need_array(yypvt[-3]);  yyval = code2(ADDR2, yypvt[-3]); } break;
case 123:{ need_array(yypvt[-3]);  yyval = code2(ADDR2, yypvt[-3]); } break;
case 125:{ yyval = '+'; } break;
case 126:{ yyval = '-'; } break;
case 127:{ yyval = '*'; } break;
case 128:{ yyval = '/'; } break;
case 129:{ yyval = '%'; } break;
        }
        goto yystack;           /* reset registers in driver code */
}

