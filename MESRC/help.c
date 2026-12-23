/*****************************************************************************/
/* HELP.C - help routine for the ME editor                                   */
/*                                                                           */
/* (C) Copyright  1986   Marc Adler    All Rights Reserved                   */
/*                                                                           */
/*****************************************************************************/

#include <stdio.h>
#include <fcntl.h>
#include "defs.h"


pascal help()
{
  MY_FILE *f1, *f2;
  char num[10], fname[MAXCHARS];
  char *helpfile = "MEHELP.0";

  SetTempStatusRow(screen.length, SAVE);

  /* open the main help screen */
  if (
#ifndef UNIX    /* where sysfile_open() knows about the HELP directory */
      (f1 = my_open("\\ME\\HELP\\MEHELP.0", O_RDONLY)) == NULL  &&
#endif
      (f1 = sysfile_open(helpfile, O_RDONLY)) == NULL)
  {
    SetTempStatusRow(0, RESTORE);
    err("Can't find help file MEHELP.0");
    return;
  }

  SET_STATE(IN_HELP);

  while (1)
  {
    lseek(f1->_file, 0L, 0);
    f1->_cnt = 0;          /* forget what is in the buffer */
    show_help(f1);         /* show the main help screen */

a:  if (getarg(num, "Type # of help screen wanted (CTRL D to exit) : ", 5))
    {
#ifndef UNIX
      char auxpath[50];
#endif
      strcpy(fname, "MEHELP.");   strcat(fname, num);
#ifndef UNIX
      strcpy(auxpath, "\\ME\\HELP\\");  strcat(auxpath, fname);
#endif
      if (
#ifndef UNIX
          (f2 = my_open(auxpath, O_RDONLY)) == NULL  &&
#endif
          (f2 = sysfile_open(fname, O_RDONLY)) == NULL)
      {
        err("Can't find help file");
        goto a;            /* so we don't redraw main screen */
      }
      else
      {
        show_help(f2);     /* show the help screen */
        err("end of help");
        my_close(f2);
      }
    }
    else
      break;
  }

  my_close(f1);             /* close the main help file */
  CLEAR_STATE(IN_HELP);
  SetTempStatusRow(0, RESTORE);
  DrawAllWindows();            /* show the text file again */
}


/* show_help - displays lines from file f, one screenful at a time */
pascal show_help(f)
  MY_FILE *f;
{
  char c;
  char buf[MAXCHARS];
  int  linecnt = 1;
  BOOLEAN bHasTabs;

  WHOLE_NEW_SCREEN();
  while (fgetline(f, buf, MAXCHARS, &bHasTabs) >= 0)
  {
    strdisp(linecnt-1, 0, 79, Color, buf);
    if (++linecnt >= screen.length)
    {
      if (!getarg(&c, "More Help -- (press <ESC> to exit)", 1))
        return;
      linecnt = 1;
      WHOLE_NEW_SCREEN();
    }
  }
}

pascal ShowVersion()
{
  err(Copyright);
}
