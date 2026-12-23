#include "int.h"
#include "ytab.h"

char *Instruction[] =
{
"NUMBER",
"NVAR",
"UNVAR",
"LVAR",
"ULVAR",
"STRING",
"SVAR",
"WHILE",
"FOR",
"IF",
"ELSE",
"BREAK",
"CONTINUE",
"ASSIGN",
"CALL",
"RETURN",
"SWITCH",
"CASE",
"DEFAULT",
"GOTO",
"JMP",
"JZ",
"DEREF",
"ASSIGN_STR",
"ASSIGN_NUM",
"ASSIGN_NARRAY",
"ASSIGN_SARRAY",
"SWAP",
"EDFUNCTION",
"PRIMITIVE",
"MACROCALL",
"STR",
"INT",
"UNSIGNED",
"LONG",
"ADD_ASSN",
"SUB_ASSN",
"MUL_ASSN",
"DIV_ASSN",
"MOD_ASSN",
"OR",
"AND",
"BITOR",
"BITXOR",
"EQ",
"NE",
"GT",
"GE",
"LT",
"LE",
"LSHIFT",
"RSHIFT",
"UNARYMINUS",
"NOT",
"BITNOT",
"INC",
"DEC",
};


dump_prog()
{
  int i;
  char *instr();

  printf("Dec  Hex   Code   Instruction\n");
  printf("---  ---   ----   -----------\n");

  for (i = 0;  i < Prog_sp;  i++)
    printf("%3d  %3x   %3d    %s\n", i, i, Prog[i], instr(Prog[i]));
}

char *instr(code)
  int code;
{
  static char nbuf[10];

  if (code >= NUMBER && code <= NOT)
    return(Instruction[code - NUMBER]);
  else if (code == 0)
    return("STOP");
  else if (code == 500)
    return("CLRSTACK");
  else if (code == 501)
    return("ADDR");
  else if (code == 502)
    return("ADDR2");
  else if (code == 504)
    return("JNZ");
  else
  {
    sprintf(nbuf, "%d", code);
    return(nbuf);
  }
}



dump_symbols()
{
  int  i;
  SYMBOL *sym;

  printf("\n------------------- SYMBOLS -------------------\n");

  for (i = 1;  i < Sym_sp;  i++)     /* look through the entire table */
  {
    sym = &Symtab[i];
    
    printf("%d) name [%-22s]  type=%d\n",
    i,
   (sym->name) ? (sym->name) : ((sym->type==STRING) ? sym->u.sval : "NO NAME"),
		sym->type);
  }
}

