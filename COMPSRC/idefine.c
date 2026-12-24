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
  d->base = -1;                         /* not being expanded */
  d->next = DefSymtab;
  DefSymtab = d;
}


/* define_done - forgets the expansions which have been read to their end; */
/*               'pos' is where the first character of a token was         */
define_done(pos)
  int pos;
{
  register DEFSYM *d;

  for (d = DefSymtab;  d;  d = d->next)
    if (pos <= d->base)
      d->base = -1;
}


#define MAXINCLUDES  16                 /* a file may include itself */

typedef struct fileinfo         /* nested file info for the compiler */
{
  struct fileinfo *prevfile;
  char   *filename;
  FILE   *fp;
  int    linectr;
#ifdef UNIX
  int    prevchar;              /* the last one read from the previous file */
#endif
} FILEINFO;

#ifdef UNIX
extern int  LastFileChar;
extern char *yytext, yylinebuf[];
#endif

FILEINFO *CurrFileInfo = NULL;
char *MainFileName = NULL;              /* known when it has been read */

/* source_name - the name of the file which is being compiled */
char *source_name()
{
  return (CurrFileInfo ? CurrFileInfo->filename : "");
}

#ifdef UNIX
#include <dirent.h>

/* open_in_dir - opens "name" in directory "dir" ("" for the current one).   */
/*   The original macros were written for a file system which ignores case,  */
/*   so fall back to a match which ignores case.                            */
FILE *open_in_dir(dir, name)
  char *dir, *name;
{
  char path[2*MAXCHARS + 2];
  FILE *f = NULL;
  DIR  *d;
  struct dirent *e;
  int  len = strlen(dir);
  char *sep = (len && dir[len-1] != '/') ? "/" : "";

  if (len + strlen(name) >= 2*MAXCHARS)
    return(NULL);
  sprintf(path, "%s%s%s", dir, sep, name);
  if ((f = fopen(path, "r")) != NULL || strchr(name, '/'))
    return(f);

  if ((d = opendir(len ? dir : ".")) != NULL)
  {
    while (f == NULL && (e = readdir(d)) != NULL)
      if (!strcasecmp(e->d_name, name))
      {
        snprintf(path, sizeof(path), "%s%s%s", dir, sep, e->d_name);
        f = fopen(path, "r");
      }
    closedir(d);
  }
  return(f);
}

/* open_source - looks for a file in the current directory, in the directory */
/*   of the including file, and in the directories named by $ME.             */
FILE *open_source(name)
  char *name;
{
  FILE *f;
  char dir[MAXCHARS], *s, *end;

  if ((f = open_in_dir("", name)) != NULL || *name == '/')
    return(f);
  if (CurrFileInfo && strlen(CurrFileInfo->filename) < MAXCHARS)
  {
    strcpy(dir, CurrFileInfo->filename);
    if ((s = strrchr(dir, '/')) != NULL)
    {
      s[1] = '\0';
      if ((f = open_in_dir(dir, name)) != NULL)
        return(f);
    }
  }
  for (s = getenv("ME");  s && *s;  s = (*end) ? end + 1 : end)
  {
    end = s + strcspn(s, ":;");
    if (end > s && end - s < MAXCHARS)
    {
      sprintf(dir, "%.*s", (int) (end - s), s);
      if ((f = open_in_dir(dir, name)) != NULL)
        return(f);
    }
  }
  return(NULL);
}
#endif /* UNIX */

include_file(filename)
  char *filename;
{
  FILE *f;

#ifdef UNIX
  if ((f = open_source(filename)) == NULL)
#else
  if ((f = fopen(filename, "r")) == NULL)
#endif
  {
#ifdef UNIX
    char msg[MAXCHARS + 40];
#else
    char msg[80];
#endif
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
  int  depth = 0;

  for (fi = CurrFileInfo;  fi;  fi = fi->prevfile)
    if (++depth > MAXINCLUDES)
      execerror("#include files are nested too deep", NULL);

  fi = (FILEINFO *) emalloc(sizeof(FILEINFO));
  fi->filename = strsave(filename);
  fi->fp = fp;
  fi->prevfile = CurrFileInfo;
  if (CurrFileInfo)                   /* If not at startup,       */
    CurrFileInfo->linectr = linectr;  /* save prev file's linectr */
  fi->linectr = linectr = 0;
  CurrFileInfo = fi;
#ifdef UNIX
  /* The rest of the line with the #include is read after this file */
  fi->prevchar = LastFileChar;
  LastFileChar = '\n';
#endif
  
  ifd = fp;
}

pop_file()
{
  FILEINFO *oldfi;
  
  if (CurrFileInfo == NULL)             /* already at the end of the input */
    return(NO);
  oldfi = CurrFileInfo;
#ifdef UNIX
  LastFileChar = oldfi->prevchar;
  yytext = yylinebuf;
#endif
  CurrFileInfo = CurrFileInfo->prevfile;
  fclose(oldfi->fp);
  if (CurrFileInfo != NULL)
    free((char *) oldfi->filename);
  else                                  /* for errors at the end of it */
    MainFileName = oldfi->filename;
  free((char *) oldfi);
  
  if (CurrFileInfo != NULL)
  {
    ifd = CurrFileInfo->fp;
    linectr = CurrFileInfo->linectr;
    return(YES);
  }
  else
  {
    ifd = NULL;
    return(NO);
  }
}
