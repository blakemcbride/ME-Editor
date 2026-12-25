/******************************************************************/
/* main.c - main driver for the editor                            */
/* reads & decodes a command and dispatches to the proper routine */
/* performs some inits and catches signals                        */
/* (C) Copyright 1986   Marc Adler    All Rights Reserved         */
/*                                                                */
/******************************************************************/

#ifdef OS2
#define INCL_DOS
#include <os2.h>
#endif

#include <stdio.h>
#include <ctype.h>
#include <setjmp.h>
#include "defs.h"
#include "keys.h"

#ifdef OS2
#include "backup.h"             // (DON)
#endif


char re_editing = NO; /* set if we press <ESC> <CTRL-D> */
char debug = NO;      /* debug switch */
int  OldBrkFlag;      /* the original status of the BREAK flag  */
LINENUMBER GlobalCount = 1; /* repeat factor for commands */
LINENUMBER iGotoLine   = 0; /* for the -g option */
int  kwote = NO;      /* are we taking the next char literally? */
BOOLEAN fMacroLoadError = FALSE;  /* Did we encounter an error when loading? */

#ifndef TC
extern int _amblksiz;
#endif

jmp_buf  savej;       /* for handling interrupts */

main(argc, argv)
   int argc;
   char *argv[];
{
   int  i, c;
   char fname[MAXCHARS];

   *fname = '\0';
   SET_STATE(STARTING_UP);
   init();              /* Initialize the editor */

   /* Set up a jump buffer in case we get an interpreter error */
   if (setjmp(savej) == 2)
   {
     /* 
       An error occured in the loaded macro file. Since we drop down to
       the arg processing code again, we do not want to repeat the loading
       of the bad macro. We set this flag to signal the code below to
       disregard the loading of any macros.
     */
     fMacroLoadError = TRUE;
   }
   else
     load_default_macros();

   ProcessMEFLAGS();

   /* Process command-line arguments */
   if (argc >= 2)
   {
     for (i = 1;  i < argc;  )
     {
       char *arg = argv[i++];
       if (*arg == '-')              /* parse the arguments   */
         ProcessArgument(arg);
       else
         new_currfile(arg);          /* a file name - read it in */
     } /* while */
     
     /* If we had a command line like "me -lc", then we */
     /* still must prompt the user for a file to read.  */
     /* A macro may have made a buffer current which has no window. */
     if (!CurrWindow)
       goto useit;
   } /* if */
   else
   {
useit:
     if (!fMacroLoadError)      /* it may be the hook which failed */
       HookRun(EVENT_START_NOFILE);
     while (!CurrWindow)        /* again if it can't be read */
     {
       usage(fname);
       new_currfile(fname);
     }
   }

editit:
   CLEAR_STATE(STARTING_UP);
   if (iGotoLine)         /* if we specified -g#, goto the line # */
   {
     GotoLine(iGotoLine);
     Cursor_msg();
     iGotoLine = 0;      /* it is not for the next file */
   }

   setjmp(savej);         /* in case of interrupt, return to command loop */
   do {                   /* Invoke the main command processor            */
     CLEAR_STATE(EXITING);
     DropArgs(-1);        /* what is left of the arguments of exit()        */
     main_loop();
   } while (currentline != NULL &&
            (write_file(1, firstline) == NO ||
             !re_editing && save_hidden_buffers() == NO));

   /* If we quit cause of <ESC> <CTRL-D>, edit another file */
   if (re_editing)
   {
     if (re_edit(fname))
     {
       new_currfile(fname);
       while (!CurrBuffer)      /* it could not be read */
       {
         usage(fname);
         new_currfile(fname);
       }
     }
     else                       /* no other file, so go on with this one */
     {
       re_editing = NO;
       CLEAR_STATE(EXITING);
       DrawAllWindows();
       CursorMsg_and_Restore();
     }
     goto editit;
   }
   else
     die(1);
}


/* save_hidden_buffers - at exit, asks about the changed buffers which are not */
/*   in a window. Only macros make these. Returns NO if we should not exit.    */
int save_hidden_buffers()
{
  BUFINFO *b;
  WINDOW  *w;
  int     id, rc = YES;

  if (!CurrBuffer)
    return(YES);

  id = CurrBuffer->buf_id;
  for (b = BufferList;  b && rc == YES;  b = b->next_buf)
    if (b->buf_id != id && b->buf_modified)
    {
      for (w = WindowList;  w && w->buffer != b;  w = w->next_window)  ;
      b->window = w;            /* its window may have been removed */
      set_currbuf(b->buf_id);
      rc = write_file(YES, firstline);
    }
  set_currbuf(id);
  return(rc);
}


ProcessMEFLAGS()
{
  char *szFlags = getenv("MEFLAGS");
  char *arg = emalloc((szFlags ? strlen(szFlags) : 0) + 1);

  while ((szFlags = env_parse(szFlags, arg)) != NULL)
    ProcessArgument(arg);
  free(arg);
}


ProcessArgument(arg)
  char *arg;
{
  int  c;

  if (*arg != '-')              /* parse the arguments   */
    return FALSE;

  switch (*++arg)
  {
    case 'd' :  debug = YES;
                break;
#ifndef UNIX
    case 'D' :  VMDebug = TRUE;
                break;
#endif
    case 'L' :
    case 'l' :  if (!fMacroLoadError)
                  interpret(YES, ++arg);     
							  break;
    case '4' :  set43();
                break;
    case 'g' :  iGotoLine = (LINENUMBER) atol(++arg);
                break;
#ifdef UNIX
    case 'c' :  SetScreenSize(0, atoi(++arg));
                break;
    case 'r' :  SetScreenSize(atoi(++arg), 0);
                break;
#else
    case 'c' :  screen.width  = atoi(++arg);
                break;
    case 'r' :  screen.length = atoi(++arg) - 1;
                break;
#endif
    case 'v' :  DispDrvLoad(++arg);
                break;
#if defined(VM) && !defined(UNIX)
    case 'p' :  SetVMPageSize(atoi(++arg));
                break;
    case 's' :  MaxPageSlots = atoi(++arg) * 1024;
                break;
#endif /* VM */

#ifdef MSC
    case 'm' :  _amblksiz = (*++arg)*1024;
                break;
#endif
    case 'u' :  c = *++arg;
                if (c == 'c')       UndoMaxCmds = atoi(++arg);    /* uc */
                else if (c == 'l')  UndoBufLength = atoi(++arg);  /* ul */
                break;

  } /* end switch */
  return TRUE;
}




/* init - intializes important variables for the editor */
pascal init()
{
  register int i;
  extern int keycnt;
  extern char BrkFound;
  unsigned ThdID_AsyBkup;             // (DON)
  char name[8];

  if (!re_editing)
  {
#ifdef OS2
    DosGetMachineMode(&CPU_ProtectMode);       // (DON)
#endif

#ifdef VM
    MEM_INIT();
#endif /* VM */
    OldBrkFlag = getbrk();   /* ---                                       */
    rstbrk();                /*   |--  Set traps for CTRL-BREAK & CTRL-C  */
    int23ini(&BrkFound);     /* ---                                       */
    init_getbuf();           /* Allocate the push-backed-character array  */
    init_tabs();             /* Initialize the TAB array */
    get_default_options();   /* Read in default values from CONFIG.ME.    */
    KeymapsInit();
    init_screen();           /* Initialize the screen and windowing system*/
    InitKeyboard();
    InitCmdQueue();
    InitMouse();
    InitSyntaxTables();
#ifdef OS2
    InitAsynBkupThd ( &ThdID_AsyBkup ) ;     // (DON) initialize backup thread
#endif

    for (i = 0; i < MAXPICKBUF; i++)        /* Clear out the pick buffers */
    {
      PickBuffer[i] = (BUFINFO *) emalloc(sizeof(BUFINFO));
      PickBuffer[i]->buf_id = -(i+1);   /* The buf id of pick buf n is -n-1 */
      sprintf(name, "$%d", i);          /* a macro may make it current      */
      PickBuffer[i]->filename = strsave(name);
    }
  }
  re_editing = NO;           /* Insure that re-editing flag is reset.     */
  keycnt = 0;                /* Reset save count if we re-edit.*/
  WHOLE_NEW_SCREEN();        /* Clear the scrren & show copyright message */
  strdisp(0, 0, 79, Color, Copyright);
}


/* Dispatch - main loop to read in a command and call the dispatcher */
pascal main_loop()
{
  register int c;

  /* Get a keystroke sequence from input and dispatch on the command */
  for (;;)
  {
    CommandDispatch();
    if (IS_STATE(EXITING))
      return;
    show_changes();             /* The text may be in another window too. */
    fix_cursor();               /* Make sure the cursor's in a good place. */
    Cursor_msg();               /* Update the status line */
  }
}


/* interrupt - we reach here if the user presses CTRL BREAK */
int pascal MEinterrupt(sig)
  int sig;
{
   KbdFlush();           /* Flush keystrokes */
   if (choice("INTERRUPT!!! - type y to continue processing"))
   {
     if (WIN_SHOWS_BUFFER())
       CurrWindow->top=getnext(currentline,
                          (LINENUMBER) -(scr_row - CurrWindow->top_corner.row));
     DrawAllWindows();
     Cursor_msg();
     KbdFlush();           /* Flush keystrokes */
     longjmp(savej, 1);
   }
   else
     die(-sig);
}


/* Die - handles the exiting of the word processor */
pascal die(aflag)
   int aflag;   /* YES if we should definitely exit */
{
   /* Disable interrupts during the critical section */
   /* Flush any saved keystrokes */
   if (aflag >= 0)       /* a non-error exit */
     flush_savebuf();
   else                  /* fatal error exit */
   {
     if (choice("Do you want to write the buffers out to BK2 files? (y/N)"))
     {
       BUFINFO *b;
       for (b = BufferList;  b;  b = b->next_buf)
         if (b->buf_modified)
           MakeBK2file(b);
     }
   }
   if (aflag != _REEDIT)
   {
     HookRun(EVENT_EXITING);
     if (!DispDrvUnload())
       if (screen.length > 25)  /* make sure we restore the correct mode */
         set43();
     Color = 07;
     ERASE;
     insmode = NO;     /* restore the original skinny cursor */
     cursize();
     MouseTerminate();
     if (OldBrkFlag)   /* set the break flag if it was ON initially */
       setbrk();
     int23res(); 
#ifdef VM
     MEM_TERMINATE();
#endif /* VM */
#if defined(OS2) && defined(RHS)
     scrdeinit();
#endif
#ifdef UNIX
     exit(aflag < 0);
#else
     exit(aflag);      /* Bye-bye!!! */
#endif
   }
}


/* re_edit - driver for the <RE_EDIT> command. Returns NO if there is no */
/*           other file to edit; the old one is still there then.        */
int pascal re_edit(fname)
  char *fname;
{
#ifdef UNIX
  struct stat st;
#endif

  /* Call die() to flush the keystroke buffer & clear the screen */
  die(_REEDIT);
  if (!getarg(fname, "edit what file :", MAXCHARS) || !*fname)
    return(NO);
#ifdef UNIX
  if (stat(fname, &st) == 0 && (S_ISDIR(st.st_mode) || access(fname, R_OK)))
  {
    err("That file can't be read");
    return(NO);
  }
#endif
  delete_buffer(CurrBuffer->buf_id);  /* free up the space of the old file */
  CLEAR_STATE(EXITING);
  init();
  return(YES);
}


/* Usage - print usage message and quit the program */
pascal usage(fname)
  char *fname;
{
  SoundBeep();
  if (!getarg(fname, "What file do you want to edit? ", MAXCHARS) || !*fname)
    die(0);
}

pascal ExitEditor()
{
  KillEmptyWindows();
  if (NumWindows > 1)         /* After CTRL-D has been pressed, either     */
    exit_split();             /* kill the current window or return to main */
  else
    SET_STATE(EXITING);
}

pascal ReEdit()
{
  KillEmptyWindows();
  if (NumWindows <= 1)
    re_editing = YES;
  ExitEditor();
  /* If there was only one window, then EXITING will be TRUE. This will */
  /* cause main_loop() to return to main() and call write_file().       */
}
