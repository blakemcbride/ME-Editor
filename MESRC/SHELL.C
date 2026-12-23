/************************************************************************/
/* SHELL.C -  routines for spawing off a DOS command                    */
/*                                                                      */
/* (C) Copyright 1986  Marc Adler    All Rights Reserved                */
/*                                                                      */
/************************************************************************/

#include <stdio.h>
#include <ctype.h>
#include <fcntl.h>
#include <process.h>
#include "defs.h"
#include "keys.h"


/* do_unix_cmd -- escape to the UNIX shell */
pascal do_unix_cmd()
{
  char cmd[MAXCHARS];
  int  errcode, swapped = NO;
  extern unsigned char Color;
  unsigned char save_color = Color;

  strcpy(cmd, "COMMAND");       /* default is to invoke another shell */

  if (!GetShellCmd(cmd))
    return;

  /*
    If you want to prompt the user to write out the current buffer
    before the shell takes over, then take out the ifdef....
  */
#ifdef NOTDEF
  if (!Is_Interpreting)
    write_file(YES, firstline);
  else
#endif
  {
    int saveshow = ShowPrompts;
    ShowPrompts = YES;
    message(cmd, NO);
    ShowPrompts = saveshow;
  }

  if (Is_Interpreting || choice("Swap pages out to disk? (y/N)"))
  {
    swapped = YES;
    SwapOutAllPages();
  }

  if (!Is_Interpreting)
    WHOLE_NEW_SCREEN();

  errcode = MYsystem(cmd);

  if (swapped)
    SwapInAllPages();

  gen_int_return(errcode);
  SetTempStatusRow(screen.length, SAVE);
  err("the command is over");
  SetTempStatusRow(0, RESTORE);

  Color = save_color;
  WHOLE_NEW_SCREEN();
  DrawAllWindows();
}


/*
  MYsystem - my front-end for the system() call
*/
int MYsystem(cmd)
  char *cmd;
{
  char *args[33];
  char save_cmd[MAXCHARS];
  int  rc, nargs;
  int  UseShell = 1;
  extern int errno;

  /*
    If we have redirection, use system()
  */
  if (strchr(cmd, '>'))
    goto do_sys;

  strcpy(save_cmd, cmd);

  /*
    Create a vector of arguments
  */
  if ((args[0] = strtok(cmd, " \t")) == NULL)
    return -1;
  for (nargs = 1;  (args[nargs] = strtok(NULL, " \t"));  nargs++) ;

  /*
    Try doing a spawn first
  */
  if ((rc = spawnvp(0, args[0], &args[0])) == -1)
  {
    /*
      The spawn didn't find the file ...
      If the UseShell flag is set, then try system()
    */
    if (UseShell)
    { 
      strcpy(cmd, save_cmd);
do_sys:
      rc = system(cmd);
    }
    else
      rc = errno;
  }
  
  return rc;
}

