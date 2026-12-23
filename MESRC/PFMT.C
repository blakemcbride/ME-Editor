/***************************************************************************/
/* PFMT.C - basic simulation of printf() family. This is not a complete    */
/*   simulation, but just enough to satisfy the requirements of the ME     */
/*   editor. With Microsoft C v4.0, this file saves about 2350 bytes in    */
/*   the packed executable.                                                */
/*                                                                         */
/* (C) Copyright 1987     Marc Adler         Al Rights Reserved            */
/*                                                                         */
/* HISTORY                                                                 */
/* -------                                                                 */
/* 7/20/87 - created (MAA)                                                 */
/*                                                                         */
/***************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include "defs.h"

#ifdef MAXCHARS
#undef MAXCHARS
#endif
#define MAXCHARS 256

sprintf(dest, fmt, args)
char *dest, **args;
const char *fmt;
{
  _pfmt(dest, fmt, &args);
}

fprintf(f, fmt, args)
  FILE *f;
  const char *fmt;
  char **args;
{
  char dest[MAXCHARS];

  _pfmt(dest, fmt, &args);
  fwrite(dest, 1, strlen(dest), f);
}

printf(fmt, args)
const char *fmt;
char **args;
{
  char dest[MAXCHARS];

  _pfmt(dest, fmt, &args);
  fwrite(dest, 1, strlen(dest), stdout);
}


_pfmt(dest, fmt, arglist)
  char *dest;
  const char *fmt;
char       *arglist;
{
  register int  c;
  char nbuf[20];
  int  left_justify = 0;
  int  width = 0;
  int  len;
  
  while (c = *fmt++)
  {
    if (c != '%')
    {
      *dest++ = c;
      continue;
    }

percent:

    switch (c = *fmt++)
    {
      case '%' :
      case '\0': *dest++ = '%';
                 goto bye;

      case '-' :
                 left_justify++;
                 goto percent;

      case '0' :
      case '1' :
      case '2' :
      case '3' :
      case '4' :
      case '5' :
      case '6' :
      case '7' :
      case '8' :
      case '9' :
                 width = atoi(fmt-1);
                 while (isdigit(*fmt))  fmt++;
                 goto percent;

      case 'c' :
                 *dest++ = * (char *) arglist;
                 *dest = '\0';
                 arglist += sizeof(int);
                 continue;

      case 's' : 
                 strcpy(dest, * (char **) arglist);
                 arglist += sizeof(char *);
                 break;

      case 'd' : 
                 itoa(* (int *) arglist, nbuf, 10);
                 arglist += sizeof(int);
                 break;
                 
      case 'l' : 
                 if (*fmt == 'd')
                   fmt++;
                 ltoa(* (long *) arglist, nbuf, 10);
                 arglist += sizeof(long);
                 break;
                 
      default  :
                 *dest = c;
                 break;
    } /* switch */

    /* see if there is special formatting for the number */
    if (c == 'd' || c == 'l')
    {
      if (width)                /* a width was specified */
      {
        if (left_justify)       /* left justification    */
        {
          strcpy(dest, nbuf);
          if ((len = width - strlen(nbuf)) > 0)
          {
            memset(strend(dest), ' ', len);
            dest[width] = '\0';
          }
        }
        else                    /* right justification   */
        {
          if ((len = width - strlen(nbuf)) > 0)
          {
            memset(dest, ' ', len);
            dest += len;
          }
          strcpy(dest, nbuf);
        }
      }
      else              /* no width specified - just copy the number as is */
        strcpy(dest, nbuf);
    }

    dest = strend(dest);
    width = left_justify = 0;
  } /* while (fmt) */
  
bye:
  *dest = '\0';

}

