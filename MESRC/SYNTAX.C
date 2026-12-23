/***************************************************************************/
/* SYNTAX.C - sets/tests word delimiters for next/prev/delete-word         */
/*                                                                         */
/*                                                                         */
/* (C) Copyright 1988   Marc Adler     All rights Reserved                 */
/***************************************************************************/

#ifdef TC
#include <mem.h>
#else
#include <memory.h>
#endif

#pragma intrinsic(memset)

#define EOL		(char *) 0

char *WordDelimiters = 0;


pascal InitSyntaxTables()
{
  extern char *pascal emalloc(); 

  if (!WordDelimiters)
    WordDelimiters = emalloc(256);
  /*
    Make every character except alphanumeric characters a word delimiter.
  */
  memset(WordDelimiters +  0,  1, 256); 
  memset(WordDelimiters + 'A', 0, 26);
  memset(WordDelimiters + 'a', 0, 26);
  memset(WordDelimiters + '0', 0, 10);
}

char *pascal MoveToDelimiter(char *pos)
{
  for (  ;  *pos && !WordDelimiters[*pos];  pos++) ;
  return (*pos) ? pos : EOL;
}

char *pascal MovePastDelimiter(char *pos)
{
  for (  ;  *pos && WordDelimiters[*pos];  pos++) ;
  return (*pos) ? pos : EOL;
}

char *pascal BackToDelimiter(char *pos, char *limit)
{
  for (  ;  !WordDelimiters[*pos];  pos--)
    if (pos <= limit)  return EOL;
  return pos;
}

char *pascal BackPastDelimiter(char *pos, char *limit)
{
  for (  ;  WordDelimiters[*pos];  pos--)
    if (pos <= limit)  return EOL;
  return pos;
}

/***************************************************************************/
/*                                                                         */
/*                MACRO LANGUAGE INTERFACE TO SYNTAX TABLES                */
/*                                                                         */
/***************************************************************************/

p_setdelim(delims, val)
  char *delims;
  register int  val;
{
  register int  c;
  
  while ((c = *delims++))
    WordDelimiters[c] = val;
}

p_clrdelim(val)
{
  memset(WordDelimiters, val, 256);
}

p_initdelim()
{
  InitSyntaxTables();
}

