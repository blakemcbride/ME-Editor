/****************************************************************/
/* entab.c  - routine to change blanks to tabs upon output      */
/*                                                              */
/* (C) Copyright  1986  Marc Adler   All Rights reserved        */
/****************************************************************/

#define MAXTABS   257


/* entab - compresses multiple spaces to tabs */
pascal entab(str)
  char *str;
{
  register char *t;
  register int i, c, start;
  extern char TABS[];
  int inesc = 0, inquote = 0, qchar;

  i = 0;
  t = str;    /* t will be used as the destination for the copy  */

  while ((c = str[i]))
  {
    switch (c)
    {
    case '\'':
    case '\"':
      if (inesc)
      {
        inesc = 0;
        break;
      }
      inesc = 0;
      if (inquote && c == qchar)
        inquote = 0;
      else if (!inquote)
      {
        inquote = 1;
        qchar = c;
      }
      break;
    case '\\':
      inesc = !inesc;
      break;
    default:
      inesc = 0;
      break;
    }

    if (!inquote && c==' ' && str[i+1]==' ' && str[i+2]==' ' && i < MAXTABS)
    {
      for (start = i++; i < MAXTABS && str[i] == ' ' && !TABS[i + 1]; i++);
      if (TABS[i + 1])          /* we're at a tab stop    */
        *t++ = '\t';            /* replace blanks with tab */
      else                      /* not at a tab stop        */
      {                         /* just fill with blanks  */
        int nblanks = i - start;

        while (nblanks--)
          *t++ = ' ';
      }
    }
    else                        /* shift a character over */
    {
      *t++ = c;
      i++;
    }
  }                             /* end while */

#ifdef ENTAB_TRIM
  /* 12/30/88 - MAA
     Trimming the trailing whitespace screws up the UNDO operation
     when we try to restore stuff that was deleted after the trailing
     whitespace. When the restore is attempted, the deleted text
     will be re-inserted AFTER the NULL terminator ----- the editor
     won't recognize text which is after the terminator!
  */

  /* strip off trailing blanks or tabs   */
  --t;
  while (t >= str && (*t == ' ' || *t == '\t'))
    --t;
  *(t + 1) = '\0';
#else
  *t = '\0';
#endif
}
