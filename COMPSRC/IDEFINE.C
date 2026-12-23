/****************************************************************************\
 * IDEFINE.C - processes #define and #include for the macro language        *
 *                                                                          *
 * (C) Copyright 1986   Marc Adler    All Rights Reserved                   *
 *                                                                          *
 *                                                                          *
\****************************************************************************/

#include "int.h"
#include "ytab.h"

DEFSYM *DefSymtab = NULL;               /* Symbol table for the defines */


/* check_define - checks if a token has been #defined */
DEFSYM *check_define(word)
  char *word;
{
  register DEFSYM *d;

  for (d = DefSymtab;  d && strcmp(word, d->definition);  d = d->next)  ;
  return(d);
}

/* define_install - adds a macro def to the define symbol table */
define_install(definition, expansion)
  char *definition,
       *expansion;
{
  register DEFSYM *d;
  
  d = (DEFSYM *) emalloc(sizeof(DEFSYM));
  d->definition = strsave(definition);
  d->expansion  = strsave(expansion);
  d->next = DefSymtab;
  DefSymtab = d;
}


typedef struct fileinfo         /* nested file info for the compiler */
{
  struct fileinfo *prevfile;
  char   *filename;
  FILE   *fp;
  int    linectr;
} FILEINFO;

FILEINFO *CurrFileInfo = NULL;

include_file(filename)
  char *filename;
{
  FILE *f;
  char *strchr();
  
  if (strchr("<\"", *filename))
  {
    char *s;
    filename++;
    if ((s = strchr(filename, '>')) || (s = strchr(filename, "\"")))
      *s = '\0';
  }

  if ((f = fopen(filename, "r")) == NULL)
  {
    char msg[80];
    sprintf(msg, "Can't open file %s ", filename);
    yyerror(msg);
    return(NO);
  }

  push_file(filename, f);
  return(YES);
}

push_file(filename, fp)
  char *filename;
  FILE *fp;
{
  FILEINFO *fi;
  
  fi = (FILEINFO *) emalloc(sizeof(FILEINFO));
  fi->filename = strsave(filename);
  fi->fp = fp;
  fi->prevfile = CurrFileInfo;
  if (CurrFileInfo)                   /* If not at startup,       */
    CurrFileInfo->linectr = linectr;  /* save prev file's linectr */
  fi->linectr = linectr = 0;
  CurrFileInfo = fi;
  
  ifd = fp;
}

pop_file()
{
  FILEINFO *oldfi;
  
  oldfi = CurrFileInfo;
  CurrFileInfo = CurrFileInfo->prevfile;
  fclose(oldfi->fp);
  free((char *) oldfi->filename);
  free((char *) oldfi);
  
  if (CurrFileInfo != NULL)
  {
    ifd = CurrFileInfo->fp;
    linectr = CurrFileInfo->linectr;
    return(YES);
  }
  else
    return(NO);
}
