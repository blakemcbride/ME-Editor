/****************************************************************/
/* misc.c - This file contains a few of the assembly routines   */
/*          rewritten in C for portability sake. If you decide  */
/*          to use this file, you must take BYTEINS, STRNDX,    */
/*          and STRRNDX out of the link file (LNK).             */
/*                                                              */
/* (C) Copyright  1986  Marc Adler   All Rights reserved        */
/****************************************************************/

#define NULL (char *) 0

byteins(pos, count)
  char *pos;  int count;
{
  register char *begin, *end;

  begin = pos + strlen(pos);
  end = begin + count;
  while (begin >= pos)
    (*end--) = (*begin--);
}

char *strndx(str, slen, pat, plen)
  char *str, *pat;
  int  slen, plen;
{
  char *strstr();
  
  return strstr(str, pat);
}

char *strrndx(str, slen, pat, plen)
  char *str, *pat;
  int  slen, plen;
{
  pat -= plen - 1;

  if (slen >= plen)
    while (--slen >= 0)
      if (!strncmp(str, pat, plen))
        return(str);
      else
        str--;

  return NULL;
}

