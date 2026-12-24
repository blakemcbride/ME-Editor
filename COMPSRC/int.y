/****************************************************************************\
 * INT.Y - parser for the macro compiler written with a YACC grammar        *
 *                                                                          *
 * (C) Copyright 1986   Marc Adler    All Rights Reserved                   *
 *                                                                          *
 *                                                                          *
\****************************************************************************/

%{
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

%}

%token NUMBER NVAR UNVAR LVAR ULVAR STRING SVAR 
%token WHILE FOR IF ELSE BREAK CONTINUE ASSIGN CALL RETURN
%token SWITCH CASE DEFAULT
%token GOTO
%token JMP  JZ
%token DEREF ASSIGN_STR ASSIGN_NUM
%token ASSIGN_NARRAY ASSIGN_SARRAY
%token SWAP
%token EDFUNCTION PRIMITIVE MACROCALL
%token STR INT UNSIGNED LONG         /* data types */

%right '='
%right ADD_ASSN SUB_ASSN MUL_ASSN DIV_ASSN MOD_ASSN

%left  OR
%left  AND
%left  BITOR
%left  BITXOR
%left  '&'
%left  EQ NE
%left  GT GE LT LE
%left  LSHIFT RSHIFT
%left  '+' '-'
%left  '*' '/' '%'
%left  UNARYMINUS NOT BITNOT
%left  INC DEC

%token CLRSTACK 500
%token ADDR     501
%token ADDR2    502
%token STRUCT   503
%%

/*---------------------------------------------------------------------------*/

maclist : /* empty */
        | maclist macrodef
        ;

macrodef: startgbl decls endgbl
            initdef
            $funcid '(' paramlist ')'  decls  '{'  decls  list  end '}'
          {
            $$ = inst_macdef($5, nparams);
            LabelCleanup();
          }
        ;

$funcid : NVAR          { $$ = $1; }
        ;

initdef : {
            extern int AtEndOfFile;
            if (AtEndOfFile && yychar == 0)
              YYACCEPT;         /* there were only declarations at the end */
            init_def();
          }
        ;

paramlist:                    { nparams = 0; }
        | NVAR                { nparams = 1; add_param($1); }
        | paramlist ',' NVAR  { need_first(nparams);  nparams++;  add_param($3); }
        ;

/*---------------------------------------------------------------------------*/

startgbl: { GlobalsOn = 1; }
        ;
endgbl:   { GlobalsOn = 0; }
        ;

decls   : /* empty */
        | decls dcl ';'
        ;

dcl     : type NVAR           { $$ = $1;  declare($2, $1, 0, NO); }
        | type NVAR '[' NUMBER ']'
                      { $$ = $1;  declare($2, $1, Symtab[$4].u.nval, YES); }
        | dcl ',' NVAR        { $$ = $1;  declare($3, $1, 0, NO); }
        | dcl ',' NVAR '[' NUMBER ']'
                      { $$ = $1;  declare($3, $1, Symtab[$5].u.nval, YES); }
        | struct
        ;

type    : STR                 { $$ = SVAR;  }
        | INT                 { $$ = NVAR;  }
        | UNSIGNED            { $$ = UNVAR; }
        | UNSIGNED INT        { $$ = UNVAR; }
        | LONG                { $$ = LVAR;  }
        | UNSIGNED LONG       { $$ = ULVAR; }
        ;


struct  : $struct '{' endgbl decls startgbl '}'
          {
             Symtab[$1].u.record_end = Sym_sp;
             end_struct();
          }
        ;
        
$struct : STRUCT NVAR
          {
            start_struct($2);
            $$ = $2;
          }
        ;

/*---------------------------------------------------------------------------*/

call    : $func '(' $start exprlist ')'
            {
              code3(calltype[funclevel], $1, numargs[funclevel]);
              funclevel--;
              $$ = $3 - 2;    /* ptr to the place for the ptr to next stmt */
            }
        ;

$func   : calltype
            {
              setup_call();   $$ = $1;
            }
        ;

calltype: EDFUNCTION          { TypeOfCall = EDFUNCTION;  $$ = $1;  }
        | PRIMITIVE           { TypeOfCall = PRIMITIVE;   $$ = $1;  }
        | NVAR                { TypeOfCall = MACROCALL;   $$ = $1;  }
        ;

/*---------------------------------------------------------------------------*/

list    : /* empty */
        | list stmt           { $$ = $1; }
        | list error ';'      { yyerror("Syntax error", NULL);  yyerrok; }
        ;

stmtlist:                     { $$ = Prog_sp; }
        | stmtlist stmt
        ;

stmt    : ';'
        | expr  ';'             { $$ = code(CLRSTACK); }
        | BREAK $jmp ';'
          {
            addbreak($2);
          }

        | CONTINUE $jmp ';'
          {
            addContinue($2);
          }

        | call  ';'             { $$ = code(CLRSTACK); }
        | goto  ';'             
        | RETURN  ';'           { $$ = code(RETURN); }
        | RETURN expr  ';'      { $$ = code(RETURN); }

        | IF cond $jz stmt
          {
            Prog[$3 + 1] = Prog_sp;
          }

        |
          IF cond $jz stmt ELSE $jmp $start stmt $start
          {
            Prog[$3 + 1] = $7;
            Prog[$6 + 1] = $9;
          }

        | switch

        | while $start cond $jz stmt $jmp $start
          {
            Prog[$4 + 1] = $7;
            Prog[$6 + 1] = $2;
            resolve_breaks();
            resolveContinues($2);
            LoopLevel--;
          }

/*
   The code we generate for FOR loops is :
           [code for expr1]
     a:    [code for test]
           JZ  next
           JMP stmt
     incr: [code for incr portion]
           JMP a
     stmt: [code for statements]
           JMP incr
     next:
*/
  | for '(' expro $clr ';' $start expro ';' $jz $jmp $start expro $clr $jmp ')'
                        $start stmt $jmp
          {
            if ($6 == $9)            /* there was no test (ie - for(;;)) */
            {
              Prog[$9]   = JMP;      /* turn the 'JZ next' into 'JMP stmt' */
              Prog[$9+1] = $16;
            }
            else                     /* there WAS a test portion       */
              Prog[$9+1] = Prog_sp;  /* when test is FALSE, goto next stmt */
            Prog[$10+ 1] = $16;      /* else goto for's stmt body      */
            Prog[$14+ 1] = $6;       /* after incr, goto start of test */
            Prog[$18+ 1] = $11;      /* after stmts, goto incr portion */
            resolve_breaks();
            resolveContinues($11);  /* continues go to the incr portion */
            LoopLevel--;
          }
        | '{' stmtlist '}'
            { $$ = $2; }
        | error
        ;


cond    : '(' expr ')'    { $$ = $2; }
        ;

for     : FOR             { LoopLevel++;  LoopDepth++; }
        ;

while   : WHILE           { LoopLevel++;  LoopDepth++; }
        ;

/*
  Code generated for a switch :
  
  {N|S}VAR
  --> ptr to switch expr
  DEREF
  --> ptr to temp var to hold switch expr
  ASSIGN_{NUM|STR}
  JMP
  --> to dispatcher
  ......
  [cases & default code]
  ......
  JMP
  --> to stmt after dispatcher
dispatcher:
  {N|S}VAR
  --> ptr to temp var
  case1 expr
  NE
  JZ
  case1 stmt
  ...
default:
  JMP
  default statement (if there is one)

*/

switch  : $switch '{' caselist '}'
          {
            SWITCHSTMT *oldsw;

            addbreak(code(JMP));        /* jump around the dispatcher */
            code(0);
            Prog[$1 + 1] = Prog_sp;     /* resolve the jump to dispatcher */
            generate_cases();
            resolve_breaks();
            oldsw = CurrSwitch;
            CurrSwitch = CurrSwitch->next;
            free(oldsw);
            LoopLevel--;
          }
        ;
        
$switch : $$switch '(' expr ')'
          {
            /* assign the expr to the temp variable */
            code3(DEREF, $1, ASSIGN_NUM);
      	    code(CLRSTACK);	/*  ASSIGN_NUM puts value back on stack  */
            /* return the of the jump to dispatcher instruction  */
            $$ = code2(JMP, 0);
          }
        ;
        
$$switch: SWITCH
          {
            SWITCHSTMT *sw = (SWITCHSTMT *) emalloc(sizeof(SWITCHSTMT));
            sw->next = CurrSwitch;
            CurrSwitch = sw;
            /* Make a temporary variable to put the switch expr into */
            $$ = CurrSwitch->var = install("CASETMP$$$", NVAR, 0, NULL);
            LoopLevel++;
          }
        ;

caselist: case
        | default
        | caselist caselist
        ;

case    : CASE switchval ':' $start stmtlist $start
          {
            CASESTMT *ca = (CASESTMT *) emalloc(sizeof(CASESTMT));
            check_case($2);
            ca->value = $2;
            ca->case_begin = $4;
            ca->case_end   = $6;
            makelist(&CurrSwitch->cases, ca);
          }
        ;

default : DEFAULT ':' $start stmtlist $start
          {
            if (CurrSwitch->default_begin)
              execerror("a switch can have only one default", NULL);
            CurrSwitch->default_begin = $3;
            CurrSwitch->default_end   = $5;
          }
        ;

switchval: NUMBER
           {
             $$ = $1;
           }
        |  STRING
           {
             CURRSWITCHTYPE = SVAR;
             $$ = $1;
           }
        ;


goto    :  GOTO
           {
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
           }
        ;

$jz     :   { $$ = code2(JZ, 0); }
        ;

$jmp    :   { $$ = code2(JMP,0); }
        ;

$start  :   { $$ = Prog_sp;      }
        ;

end     :   { code(STOP);  $$ = Prog_sp; }
        ;

$clr    :   { $$ = code(CLRSTACK); }
        ;

/*---------------------------------------------------------------------------*/

exprlist:
        | expr               { numargs[funclevel] = 1; }
        | exprlist ',' expr  { need_first(numargs[funclevel]);  numargs[funclevel]++; }
        ;

expro   : /* empty */     { $$ = Prog_sp; }
        | expr            { $$ = $1;      }
        ;

expr    : nexpr           { $$ = $1; }
        | nvar '[' expr ']' '=' expr
                          { need_array($1);  $$ = code2(ASSIGN_NARRAY, $1);   }
        | SVAR '[' expr ']' '=' expr
                          { need_array($1);  $$ = code2(ASSIGN_SARRAY, $1);   }
        | call            { $$ = $1; }
        | addr            { $$ = $1; }
        | sexpr           { $$ = $1; }
        | '(' expr ')'    { $$ = $2; }
        | expr '+' expr   { $$ = code('+'); }
        | expr '-' expr   { $$ = code('-'); }
        | expr '*' expr   { $$ = code('*'); }
        | expr '/' expr   { $$ = code('/'); }
        | expr '%' expr   { $$ = code('%'); }
        | '-' expr %prec UNARYMINUS { $$=$2;  code(UNARYMINUS); }
        | BITNOT expr %prec BITNOT { $$=$2;  code(BITNOT); }
        | expr '&' expr   { $$ = code('&'); }
        | expr BITOR  expr{ $$ = code(BITOR);   }
        | expr BITXOR expr{ $$ = code(BITXOR);  }
        | expr LSHIFT expr{ $$ = code(LSHIFT);  }
        | expr RSHIFT expr{ $$ = code(RSHIFT);  }
        | expr GT  expr   { $$ = code(GT);  }
        | expr GE  expr   { $$ = code(GE);  }
        | expr LT  expr   { $$ = code(LT);  }
        | expr LE  expr   { $$ = code(LE);  }
        | expr EQ  expr   { $$ = code(EQ);  }
        | expr NE  expr   { $$ = code(NE);  }
        | expr AND expr   { $$ = code(AND); }
        | expr OR  expr   { $$ = code(OR);  }
        | NOT  expr       { $$ = $2;  code(NOT); }
        | SVAR '=' expr   { no_array($1);  $$ = code3(DEREF, $1, ASSIGN_STR);   }
        | nvar '=' expr   { no_array($1);  $$ = code3(DEREF, $1, ASSIGN_NUM);   }
        | INC nvar 
          /* Increment the var, then put the result back on the stack */
          { no_array($2);  $$ = code2(INC, $2);  code2(NVAR, $2); }
        | nvar INC
          { no_array($1);  $$ = code2(NVAR, $1);  code2(INC, $1); }
        | DEC nvar
          { no_array($2);  $$ = code2(DEC, $2);  code2(NVAR, $2); }
        | nvar DEC
          { no_array($1);  $$ = code2(NVAR, $1);  code2(DEC, $1); }
        | nvar assn_op expr
          { 
            no_array($1);
            code2(NVAR, $1);
            if ($2 != '+' && $2 != '*')
              code(SWAP);
            code($2);
            $$ = code3(DEREF, $1, ASSIGN_NUM);  /* leaves the value */
          }
        ;

nexpr   : NUMBER            { $$ = code2(NUMBER, $1); }
        | nvar              { no_array($1);  $$ = code2(NVAR, $1);   }
        | nvar '[' expr ']' { need_array($1);  $$ = code2(NVAR, $1);    }
        | SVAR '[' expr ']' { need_array($1);  $$ = code2(SVAR, $1);    }
        ;

nvar    : NVAR              { $$ = $1; }
        | UNVAR             { $$ = $1; }
        | LVAR              { $$ = $1; }
        | ULVAR             { $$ = $1; }
        ;

sexpr   : STRING          { $$ = code2(STRING, $1); }
        | SVAR            { no_array($1);  $$ = code2(SVAR,   $1); }
        ;

addr    : addr_op nvar              { $$ = code2(ADDR,  $2); }
        | addr_op SVAR              { $$ = code2(ADDR,  $2); }
        | addr_op nvar '[' expr ']' { need_array($2);  $$ = code2(ADDR2, $2); }
        | addr_op SVAR '[' expr ']' { need_array($2);  $$ = code2(ADDR2, $2); }
        ;

addr_op : '&' %prec UNARYMINUS
        ;

assn_op : ADD_ASSN        { $$ = '+'; }
        | SUB_ASSN        { $$ = '-'; }
        | MUL_ASSN        { $$ = '*'; }
        | DIV_ASSN        { $$ = '/'; }
        | MOD_ASSN        { $$ = '%'; }
        ;

%%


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

