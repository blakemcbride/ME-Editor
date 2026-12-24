/**********************************************************************/
/* KEYBOARD.C - keyboard map routines for the ME editor.              */
/*                                                                    */
/* (C) Copyright 1986   Marc Adler     All Rights Reserved            */
/* Source code is for PERSONAL use only.                              */
/**********************************************************************/

#include "int.h"
#include "defs.h"

#define MAXKEYS         256
#define ESC             27
#define SELF_INSERT_FUNC 0


EDFUNCTIONS EdFunctions[] =
{
 SELF_INSERT_FUNC,   "self_insert",          self_insert,
 2,   "brace_match",          brace_match,
 4,   "exit",                 ExitEditor,
 5,   "toggle_ega",           set43,
 8,   "backspace",            Backspace,
#ifdef UNIX     /* terminals do not send the original keys of these three */
 11,  "deleol",               DeleteToEndOfLine,    /* <CTRL> K */
 14,  "nextwindow",           GotoNextWindow,       /* <CTRL> N */
 16,  "prevwindow",           GotoPrevWindow,       /* <CTRL> P */
#endif
 23,  "wordwrap",             toggle_wordwrap,
 24,  "capture_dos",          dostrap,
 27,  "escape",               EscapeCommand,
 128, "change_window_size",   UserMoveEdge,
 130, "unexplode_window",     unxplode_win,
 131, "explode_window",       xplode_currwin,
 132, "prevpara",             prev_para,
 135, "gobof",                go_firstline,
 136, "new_undo",             DoUndo,
 138, "deleol",               DeleteToEndOfLine,
 144, "quote",                QuoteChar,
 145, "writepick",            WritePickbuf,
 147, "refresh",              DrawAllWindows,
 148, "set_tabs",             user_set_tabs,
 150, "undo",                 undo_lines,
 152, "options",              option_menu,
 153, "domacro",              LoadMacro,
 154, "goeof",                go_lastline,
 156, "delword",              del_word,
 157, "nextwindow",           GotoNextWindow,
 162, "goline",               go_linenum,
 163, "help",                 help,
 167, "reedit",               ReEdit,
 173, "os_command",           do_unix_cmd,
 174, "change_color",         WindowChangeColor,
 175, "version",              ShowVersion,
 176, "bookmark",             set_bkmk,
 178, "right_margin",         set_rmargin,
 187, "delline",              DeleteLine,
 188, "insline",              insert_line,
 189, "play_macro",           play_macro,
 190, "capture",              define_macro,
 191, "fsearch",              SearchForward,
 192, "fsubst",               SubstForward,
 193, "mark",                 MarkStream,
 194, "cut",                  Cut,
 195, "paste",                Paste,
 196, "writefile",            WriteFile,
 199, "gobol",                beg_of_line,
 200, "up",                   up,
 201, "prevscreen",           GotoPrevScreen,
 202, "mouse_left",           MarkStream,       //jlh
 203, "left",                 left,
 204, "mouse_right",          markline,         //jlh
 205, "right",                right,
 206, "mouse_middle",         mark_until_cl,    //jlh
 207, "goeol",                end_of_line,
 208, "down",                 down,
 209, "nextscreen",           GotoNextScreen,
 210, "inschar",              InsertMode,
 211, "delchar",              DeleteChar,
 212, "name_to_key",          UserCommandToKey,
 213, "append_line",          AppendLine,
 214, "gen_macro",            gen_macro_from_keystrokes,
 215, "assn_keymac",          AssignTextmacToKey,
 216, "rsearch",              SearchBackward,
 217, "rsubst",               SubstBackward,
 218, "colmark",              MarkRect,
 219, "cut_append",           CutAndAppend,
 220, "copy",                 Copy,
 221, "readfile",             read_file,
#if defined(DEBUG) && !defined(UNIX)
 222, "windebug",             WinDebug,
 223, "vmdebug",              DisplayPagelistInfo,
#endif
 222, "show_dos_screen",      ShowDOSScreen,
 228, "chg_picknum",          chg_picknum,
 229, "clear_mark",           init_marker,
 231, "change_filename",      change_currfile_name,
 232, "show_binding",         key_to_funcname,
 235, "assign_key",           set_keystroke,
 236, "ignore_case",          chg_case_flag,
 238, "markline",             markline,
 239, "markgroup",            mark_until_cl,
 240, "duplicate",            DuplLine,
 241, "test_keys",            test_keyboard,
 242, "prevwindow",           GotoPrevWindow,
 243, "prevword",             prev_word,
 244, "nextword",             nextword,
 245, "bottom",               go_bottom,
 246, "nextpara",             next_para,
 247, "home",                 home,
 248, "close_window",         exit_split,
 249, "open_window",          split_world,
 250, "show_memory",          print_mem,
 251, "open_vertical",        UserSplitVertically,
 254, "toggle_7_bit",         ToggleSevenBit,
 -1,  NULL,                   NULL
};
#define EDFUNCTIONSIZE	(sizeof(EdFunctions) / sizeof(EdFunctions[0]))


int (pascal *LastCommand)();     /* the last command that we performed     */

/**********************************************************************/
/*                THE KEYMAP STRUCTURE (da-da-da-da!!!)               */
/**********************************************************************/

typedef struct _keystroke
{
  union
  {
    int            edfunction;  /* index into the EdFunctions[] array */
    PROGDEF        *usermacro;  /* ptr to a user-defined macro        */
    char           *textmacro;  /* ptr to a captured macro's buffer   */
    struct _keymap *keymap;     /* ptr to another keyboard map        */
  } uaction;
  int   keytype;                /* which of the above is defined      */
#define KEY_EDFUNC      1
#define KEY_USERMAC     2
#define KEY_TEXTMAC     3
#define KEY_KEYMAP      4
} KEYSTROKE;

typedef struct _keymap
{
  KEYSTROKE     keys[MAXKEYS];  /* array of keystrokes                */
  int           keymapID;       /* reference back to the keymap's ID  */
} KEYMAP;

KEYMAP **Keymaps;               /* Array of all the keymaps           */
KEYMAP *CurrKeymap;             /* Ptr to the current keymap          */
int    TotalKeymaps = 0;
int    MaxKeymaps = 32;


/**********************************************************************/
/* Possible Enhancement Department -                                  */
/*   Have buffer-specific keymaps. If you have two files into two     */
/* different windows, each in a different language, then we may want  */
/* the same key to invoke different macro functions depending on the  */
/* file you are currently in. (If ya want it, let me know!)           */
/**********************************************************************/


KEYMAP *pascal KeymapCopy(), *pascal KeymapNested();

/* KeymapsInit - must be called before any keymap processing is done */
pascal KeymapsInit()
{
  Keymaps = (KEYMAP **) emalloc(sizeof(KEYMAP *) * MaxKeymaps);
  KeymapCreate(NULL);
}

KEYMAP *pascal KeymapCreate(src_keymap)
  KEYMAP *src_keymap;   /* NULL if we should create a default keymap,
                           else a ptr to the keymap to copy             */
{
  KEYMAP *k;
  int    id = KeymapFindFreeSlot();

  k = (src_keymap) ? KeymapCopy(src_keymap) : KeymapNested();
  Keymaps[k->keymapID = id] = k;

  if (CurrKeymap == NULL)
    CurrKeymap = k;      
  return k;
}

/* KeymapNested - creates a keymap for the keys which come behind another. */
/*   It has no slot of its own, as it is reached through that key only.    */
KEYMAP *pascal KeymapNested()
{
  KEYMAP *k = (KEYMAP *) emalloc(sizeof(KEYMAP));

  k->keymapID = -1;
  KeymapSetDefaults(k);
  return k;
}

/* KeymapCopy - copies a keymap and all that belongs to it */
KEYMAP *pascal KeymapCopy(src)
  KEYMAP *src;
{
  register int i;
  KEYMAP *k = (KEYMAP *) emalloc(sizeof(KEYMAP));

  memcpy(k->keys, src->keys, sizeof(k->keys));
  k->keymapID = -1;
  /* AssignKey() changes these, so each keymap needs its own */
  for (i = 0;  i < MAXKEYS;  i++)
    if (k->keys[i].keytype == KEY_TEXTMAC)
      k->keys[i].uaction.textmacro = strsave(k->keys[i].uaction.textmacro);
    else if (k->keys[i].keytype == KEY_KEYMAP)
      k->keys[i].uaction.keymap = KeymapCopy(k->keys[i].uaction.keymap);
  return k;
}

/* KeymapFree - frees a keymap and all that belongs to it */
pascal KeymapFree(k)
  KEYMAP *k;
{
  register int i;

  for (i = 0;  i < MAXKEYS;  i++)
    if (k->keys[i].keytype == KEY_TEXTMAC)
      free(k->keys[i].uaction.textmacro);
    else if (k->keys[i].keytype == KEY_KEYMAP)
      KeymapFree(k->keys[i].uaction.keymap);
  if (k->keymapID >= 0)
    Keymaps[k->keymapID] = NULL;
  free((char *) k);
}

pascal p_kybd_defaults(arglist)
  DATUM *arglist[];
{
  KeymapSetDefaults(CurrKeymap);
}

void pascal KeymapSetDefaults(k)
  register KEYMAP *k;
{
#ifdef NOTDEF
  register int  i, j;
  register KEYSTROKE *ky;

  /* Fill the table with default entries - slot[i] = i */
  ky = k->keys;
  for (i = 0;  i < MAXKEYS;  ky++, i++)
  {
    int knum;

    ky->keytype = KEY_EDFUNC;
    if (i >= ' ' && i < 128 || i == '\r' || i == '\t')
      ky->uaction.edfunction = SELF_INSERT_FUNC;         /* self-insert */
    else
    {
/*
      ky->uaction.edfunction = i++;
*/
      for (j = 1;  (knum = EdFunctions[j].keynum) != -1 && knum != i;  j++)  ;
      ky->uaction.edfunction = (knum == i) ? j : SELF_INSERT_FUNC;
    }
  }

#else
  register int  i;
  register KEYSTROKE *ky, *kyend;

  for (i = 0, ky = k->keys, kyend = ky+MAXKEYS;  ky < kyend;  ky++, i++)
  {
    ky->keytype = KEY_EDFUNC;
    ky->uaction.edfunction = (i >= ' ' && i < 128 || i == '\r' || i == '\t')
							 								? SELF_INSERT_FUNC : (-1); 
  } 

  for (i = 0, ky = k->keys;  i < EDFUNCTIONSIZE - 1;  i++)
    (ky + EdFunctions[i].keynum)->uaction.edfunction = i;

#endif /* NOTDEF */
}

/* KeymapFindID - searches for a keymap with identifier 'id' */
KEYMAP *pascal KeymapFindID(id)
  int id;
{
  register int i;
  register KEYMAP *k;
  
  for (i = 0;  i < MaxKeymaps;  i++)
    if ((k = Keymaps[i]) && k->keymapID == id)
      return(k);
  return(NULL);
}

int pascal KeymapGetID()
{
  return(CurrKeymap->keymapID);
}

int pascal KeymapSetCurr(id)
  int id;
{
  register KEYMAP *k;

  if ((k = KeymapFindID(id)))
  {
    CurrKeymap = k;
    return k->keymapID;
  }
  else
    return -1;
}

int pascal KeymapFindFreeSlot()
{
  register int i;

  for (;;)
  {
    /* Search the keymap array for a free slot (no pointer) */
    for (i = 0;  i < MaxKeymaps && Keymaps[i] != NULL;  i++)  ;
    if (i < MaxKeymaps)         /* found a free slot! */
      return i;
    /* If there are no free slots, double the size of the keymap array */
    Keymaps = (KEYMAP **) RE_ALLOC((char *) Keymaps, &MaxKeymaps, sizeof(KEYMAP *));
  }
}


/****************************************************************************/
/*                     KEYBOARD STACKING ROUTINES                           */
/****************************************************************************/

#define MAX_KEYMAP_STACK   8

KEYMAP  *KeymapStack[MAX_KEYMAP_STACK];
int     KeymapSP = (-1);

int pascal KeymapPush()
{
  int  oldID = CurrKeymap->keymapID;

  if (KeymapSP < MAX_KEYMAP_STACK - 1)
  {
    KeymapStack[++KeymapSP] = CurrKeymap;
    /* Give the new keymap the same ID as the pushed keymap.    */
/*
    Keymaps[oldID] = 
*/
        CurrKeymap = KeymapCreate(CurrKeymap);
    /* Since we now have 2 entries pointing to the same keymap, */
    /* wipe out the newer entry which KeymapCreate() just made. */
/*
    Keymaps[CurrKeymap->keymapID] = NULL;
*/
    return CurrKeymap->keymapID/* = oldID*/;
  }
  else
    return ERR;

}

/* KeymapOnStack - a keymap can be current and saved at the same time, as */
/*   keyboard_set() may go back to one which was saved                    */
static int KeymapOnStack(k)
  KEYMAP *k;
{
  int i;

  for (i = 0;  i <= KeymapSP;  i++)
    if (KeymapStack[i] == k)
      return(YES);
  return(NO);
}

int pascal KeymapPop(destroy_currmap)
  int  destroy_currmap;  /* YES if we should get rid of the current kbd */
{
  KEYMAP *k;

  if (KeymapSP < 0)
    return(ERR);

  if (KeymapSP >= 0)                    /* there's something on the stack */
  {
    k = KeymapStack[KeymapSP--];        /* pop the last keymap off */
    if (destroy_currmap && CurrKeymap != k && !KeymapOnStack(CurrKeymap))
    {
      /* The popped keymap takes the same id/slot as the current one */
/*
      Keymaps[k->keymapID = CurrKeymap->keymapID] = k;
*/
      KeymapFree(CurrKeymap);           /* release the memory */
    }
    else
    {
      /* The popped keymap takes a different id/slot as the current one */
/*
      Keymaps[k->keymapID = KeymapFindFreeSlot()] = k;
*/
    }
    CurrKeymap = k;     /* The popped kbd is always the current one */
  }
  return(k->keymapID);
}

/****************************************************************************/
/*                  KEYSTROKE ASSIGNMENT ROUTINES                           */
/****************************************************************************/

/* modes for KeymapTraverse */
#define EXAMINE 0
#define CREATE  1


pascal p_assign_key(arglist)
  DATUM *arglist[];
{
  char *funcname;
  char keys[16];
  int  i, k;

  if (arglist[0] == NULL || arglist[0]->type != STRING)
  {
    push(NUMBER, 0, NULL);
    return;
  }
  funcname = arglist[0]->sval;

  /* Go through the vararg list of keystrokes and place them in the array */
  for (i = 1;  arglist[i];  i++)
  {
    if (arglist[i]->type == STRING)
      k = KeynameToInt(arglist[i]->sval);
    else
      k = arglist[i]->u_num.nval;
    if (k <= 0 || k > 0xFF || i >= sizeof(keys))    /* there is no such key */
    {
      push(NUMBER, 0, NULL);
      return;
    }
    keys[i-1] = k;
  }
  keys[i-1] = '\0';

  push(NUMBER, AssignKey(funcname, keys), NULL);
}

/* FreshKey - finds the entry of a key sequence, and frees the keystroke */
/*   macro which was on it. Returns NULL if there are no keys.            */
static KEYSTROKE *FreshKey(keys)
  UCHAR *keys;
{
  KEYSTROKE *ky;

  if (!*keys)
    return(NULL);
  ky = KeymapTraverse(keys, CREATE);

  if (ky->keytype == KEY_TEXTMAC)
  {
    free(ky->uaction.textmacro);
    ky->uaction.textmacro = NULL;
    ky->keytype = KEY_EDFUNC;
    ky->uaction.edfunction = (-1);
  }
  return(ky);
}

int pascal AssignKey(funcname, keys)
  char *funcname;
  UCHAR *keys;
{
  KEYSTROKE *ky;
  int i;
  PROGDEF *p = NULL;

  /* Find the function first, so that the keys stay as they are if there is */
  /* none. A null funcname should unbind the key (ie - assign_key("", 'c')) */
  if (!*funcname)
    i = SELF_INSERT_FUNC;
  else if (!strcmp(funcname, "init") ||   /* it is freed when it has been run */
           (p = find_program(funcname)) == NULL)
    if ((i = find_cmd_name(funcname)) < 0)
      return(0);

  if ((ky = FreshKey(keys)) == NULL)
    return(0);

  if (p)
  {
    ky->keytype = KEY_USERMAC;
    ky->uaction.usermacro = p;
  }
  else
  {
    ky->keytype = KEY_EDFUNC;
    ky->uaction.edfunction = i;
  }

  return(1);
}

pascal AssignTextmacToKey()
{
  char keys[10];
  extern   char *capture_buf;
  KEYSTROKE *ky;
  
  if (KeybdMacroExists())
  {
    PromptForKeystrokes(keys);
    if ((ky = FreshKey(keys)) != NULL)
    {
      ky->keytype = KEY_TEXTMAC;
      ky->uaction.textmacro = strsave(capture_buf);
    }
  }
}

/*
  GetKeyAssignment() -
    Given a series of keys, returns the name of the command or macro
    which is bound to the key sequence.
*/
UCHAR *pascal GetKeyAssignment(keys)
  UCHAR *keys;
{
  KEYSTROKE *ky = KeymapTraverse(keys, EXAMINE);
  int i;
  
  switch (ky->keytype)
  {
    case KEY_EDFUNC     :
      return ((i=ky->uaction.edfunction) >= 0) ? EdFunctions[i].funcname : "";
    case KEY_TEXTMAC    :
      return("(recording)");
    case KEY_USERMAC    :
      return(ky->uaction.usermacro->progname);
    default             :
      return("");
  }
}

KEYSTROKE *pascal KeymapTraverse(keys, create_new)
  UCHAR *keys;
  int      create_new;
{
  KEYMAP *km;
  KEYSTROKE *ks;
  unsigned key;
  static KEYSTROKE nokey;       /* its keytype is none of the known ones */

  ks = &nokey;
  for (km = CurrKeymap;  (key = *keys++) != '\0';  )
  {
    /* Get a ptr to the keystroke structure for the current key */

    ks = &km->keys[key];
    /* If there are more keystrokes remaining in the string, then the key */
    /* that we're looking at is part of a multi-keystroke sequence. This  */
    /* means that the entry for this key should point to another keymap.  */
    /* If it doesn't, then we create a new keymap and force the key to    */
    /* to it.                                                             */
    if (*keys && ks->keytype != KEY_KEYMAP)
    {
      if (create_new)
      {
        if (ks->keytype == KEY_TEXTMAC)
          free(ks->uaction.textmacro);
        ks->keytype = KEY_KEYMAP;
        ks->uaction.keymap = KeymapNested();
      }
      else
        return &nokey;
    }
    /* Get a pointer to the new current keymap */
    km = ks->uaction.keymap;
  }

  /* return a pointer to the keystroke structure at the bottom of the path */
  return ks;
}

#ifdef UNIX
/* NeedBuffer - a macro may run before there is a file, as when its init()  */
/*   is executed by "me -lMACRO file". It must not use the text then.       */
void NeedBuffer()
{
  if (!CurrBuffer)
    execerror("The macro needs a file, but none is open yet");
}

/* NeedWindow - the init() may have made a buffer current with setcurrbuf(). */
/*   Then it can read that, but what changes text or the screen needs a      */
/*   window too.                                                             */
void NeedWindow()
{
  if (!CurrWindow)
    execerror("The macro needs a file, but none is open yet");
  NeedBuffer();
}

/* CheckCommand - the same for an editor command; these work without a file */
void CheckCommand(int keynum)
{
  static UCHAR no_file_needed[] =
  {
    4, 5, 23, 24, 27, 128, 132, 147, 148, 153, 162, 167, 173,
    175, 178, 189, 190, 214, 215, 228, 229, 236, 241, 250, 254
  };
  static UCHAR only_move[] =            /* or search */
  {
    135, 154, 191, 199, 200, 203, 205, 207, 208, 216, 243, 244, 246
  };

  if (memchr(only_move, keynum, sizeof(only_move)))
    NeedBuffer();
  else if (!memchr(no_file_needed, keynum, sizeof(no_file_needed)))
    NeedWindow();
}
#endif

/* RunCommand - does the command with index i, or none if i is -1, for key c */
static RunCommand(i, c, force_insert)
  int i, c;
  int force_insert;             /* YES if the key is always a character */
{
  int (pascal *cmd)() = (i >= 0) ? EdFunctions[i].funcaddr : BadCommand;

  if (force_insert)
    cmd = self_insert;

#ifdef UNIX
  if (i >= 0)
    CheckCommand(cmd == self_insert ? SELF_INSERT_FUNC : EdFunctions[i].keynum);
#endif

  /* Only characters which are typed or deleted in a row share an undo */
  if (cmd != LastCommand ||
      (cmd != self_insert && cmd != DeleteChar && cmd != Backspace))
    UndoSeal(CurrBuffer);
  if (cmd != DoUndo)
    UndoStartCommand(CurrBuffer);

  if (cmd == self_insert)
  {
    /* A hook may set GlobalCount, which must not change how often we do it */
    int count = GlobalCount;

    while (count-- > 0)
    {
      GlobalCount = count;
      get_text(insmode, c);
    }
    GlobalCount = 0;            /* as the manual says about event 9 */
  }
  else
    (*cmd)();
  LastCommand = cmd;  /* set LastCmd AFTER cmd is done */

  if (LastCommand != DoUndo)
    UndoEndCommand(CurrBuffer);
}

/* BuiltinCommand - does what the key does if nothing else is assigned to it */
pascal BuiltinCommand(key)
  int key;
{
  int i, found = -1;

  key &= 0xFF;
  if (key >= ' ' && key < 128 || key == '\r' || key == '\t')
    found = SELF_INSERT_FUNC;
  for (i = 0;  i < EDFUNCTIONSIZE - 1;  i++)    /* as in KeymapSetDefaults() */
    if (EdFunctions[i].keynum == key)
      found = i;
  RunCommand(found, key, NO);
  GlobalCount = 1;
}

pascal CommandDispatch()
{
  register int c, i;
  int    nkeys;
  KEYMAP *km, *top;
  KEYSTROKE *ks, key;
  extern char EightBitAccept;
  
  /* A hook may change or free the current keymap while we wait for a key; */
  /* then the key is the first one of a sequence in the new keymap.        */
  for (top = km = CurrKeymap, nkeys = 1;  ;  km = ks->uaction.keymap, nkeys++)
  {
    c = ngetc();
    if (CurrKeymap != top)
    {
      top = km = CurrKeymap;
      nkeys = 1;
    }
    if ((ks = &km->keys[c])->keytype != KEY_KEYMAP)
      break;
  }
  key = *ks;
  ks = &key;                    /* and so may the hook before the command */

  switch (ks->keytype)
  {
    case KEY_TEXTMAC :
      RecordCommand(REC_KEYS, "", c, nkeys);
    {
      /* The count is for all of the recording, and not for its first command */
      int count = GlobalCount;

      while (count-- > 0)
      {
        GlobalCount = 1;
        ReplayMacro(ks->uaction.textmacro);
      }
      break;
    }

    case KEY_USERMAC :
      RecordCommand(REC_MACRO, ks->uaction.usermacro->progname, c, nkeys);
      ExecUserMacro(ks->uaction.usermacro);
      break;
    case KEY_EDFUNC  :
    {
      int force_insert;
      i = ks->uaction.edfunction;
      force_insert = EightBitAccept && (c & 0x80) &&
                       !(i >= 0 && EdFunctions[i].funcaddr == ToggleSevenBit);
      if (force_insert || i == SELF_INSERT_FUNC)
        RecordCommand(REC_TEXT, "", c, nkeys);
      else if (i >= 0)
        RecordCommand(REC_CMD, EdFunctions[i].funcname, EdFunctions[i].keynum, nkeys);
      else
        RecordCommand(REC_NONE, "", c, nkeys);
      HookRun(EVENT_PRECOMMAND);
      RunCommand(i, c, force_insert);
      HookRun(EVENT_POSTCOMMAND);
      break;
    }

    default          :
      RecordCommand(REC_NONE, "", c, nkeys);
      BadCommand();
      break;
  }
  
  GlobalCount = 1;
}

pascal FunccodeDispatch(funccode)
  int funccode;
{
  register int j, knum;
  int (pascal *p)();

#ifdef NOTDEF

  for (j = 1;  (knum = EdFunctions[j].keynum) != -1 && knum != funccode;  j++)  ;
  if (knum == funccode && (p = EdFunctions[j].funcaddr) != NULL)
    (*p)();

#else
  int low, mid, high;

  low = 0;                     /* set the limits */
  high = EDFUNCTIONSIZE - 2;   /* without the terminator */

  while (low <= high)
  {
    knum = EdFunctions[mid = (low+high) / 2].keynum;
    if (knum > funccode)
      high = mid - 1;
    else  if (knum < funccode)
      low = mid + 1;
    else
      break;
  }

  if (knum == funccode && (p = EdFunctions[mid].funcaddr) != NULL)
    (*p)();

#endif
}


#define MAXCOUNT  1000000       /* a larger count must be a mistake */

pascal EscapeCommand()
{
  int c;

  if (isdigit(c = raw_ngetc()))
  {
    GlobalCount = getintarg(c);
    if (GlobalCount < 0 || GlobalCount > MAXCOUNT)
    {
      ngetc();                  /* drop the key which was to be repeated */
      err("The repeat count is too large");
      GlobalCount = 1;
      return;
    }
    CommandDispatch();
  }
  else if (c == CTRL_D)
    nungetc(_REEDIT);
  else
  {
    nungetc(c);
    CommandDispatch();
  }
}

int pascal find_cmd_name(funcname)
  char *funcname;
{
  register int j;
  char     *cmdname;
  
  for (j=0; (cmdname=EdFunctions[j].funcname) && strcmp(funcname,cmdname); j++)  ;
    ;
  return (cmdname) ? j : -1;
}

pascal IsKeyTypeable(key)
  int  key;
{
  char keys[2];
  KEYSTROKE *ks;

  keys[0] = key;
  keys[1] = '\0';
  /* Return TRUE if the key points to the self_insert() function */
  ks = KeymapTraverse(keys, EXAMINE);
  return ks->keytype == KEY_EDFUNC && ks->uaction.edfunction == SELF_INSERT_FUNC;
}


pascal PromptForKeystrokes(keys)
  char *keys;
{
  int  key;
  int  row, col;
  int  n = 0;           /* the callers have room for 8 keys */

  message("Press the key(s) to assign the macro to - press <ESC> to end", NO);
  scrnwhr(&row, &col);
  REV_VIDEO;

  for (;;)
  {
    while ((key = kb()) == 0) ;
    if (key == ESC || ++n > 8) break;
    tty_outc(*keys++ = key, CurrWindow->color);
  }
  *keys = '\0';
  Rev_VIDEO_OFF;
  fix_cursor();
}

pascal BadCommand()
{
  extern char HookBusy[];

  /* HookRun() can't tell if there was a hook: a macro may return nothing */
  if (Hooks[EVENT_BAD_KEY] && !HookBusy[EVENT_BAD_KEY])
    HookRun(EVENT_BAD_KEY);
  else
    err("Illegal Command");
}


/***************************************************************************/
/*                                                                         */
/*                    COMMAND-NAME To KEY ROTUINES                         */
/*                                                                         */
/***************************************************************************/

pascal p_UserCommandToKey(arglist)
  DATUM *arglist[];
{
  CommandNameToKey(arglist[0]->sval, TRUE);
}

pascal UserCommandToKey()
{
  char cmdname[MAXCHARS];
  if (getarg(cmdname, "Command or macro name: ", MAXCHARS) && *cmdname)
    CommandNameToKey(cmdname, FALSE);
}

/*
  CommandNameToKey() -
    Given the name of an editor command or macro, returns the keystrokes
    which are bound to it.
*/
pascal CommandNameToKey(cmdname, bCalledInMacro)
  char    *cmdname;
  BOOLEAN bCalledInMacro;
{
  BYTE keys[16], *k;

  memset(keys, '\0', sizeof(keys));

  if (_CommandNameToKey(cmdname, CurrKeymap, keys) < 0)
  {
    if (bCalledInMacro) 
      push(STRING, 0, "");
    else
      err("No key is bound to that command");
  }
  else
  {
    char msg[MAXCHARS + 16*20], keyname[32];

    *msg = '\0';
    if (!bCalledInMacro)
      sprintf(msg, "%s is bound to ", cmdname);

    for (k = keys;  *k;  k++)
    {
      if (k != keys)
        strcat(msg, " ");
      IntToKeyname(*k, keyname);
      strcat(msg, keyname);
    }

    if (bCalledInMacro) 
      push(STRING, 0, msg);
    else
      err(msg);
  }
}


pascal _CommandNameToKey(cmdname, keymap, keys)
  char   *cmdname;
  KEYMAP *keymap;
  BYTE   *keys;
{
  int  i;
  KEYSTROKE *ks;

  for (ks = &keymap->keys[i = 0];  i < MAXKEYS;  i++, ks++)
  {
    switch (ks->keytype)
    {
      case KEY_EDFUNC  :
        if (ks->uaction.edfunction >= 0 &&
            !stricmp(EdFunctions[ks->uaction.edfunction].funcname, cmdname))
          return (*keys = i);
        break;

      case KEY_USERMAC :
        if (!stricmp(ks->uaction.usermacro->progname, cmdname))
          return (*keys = i);
        break;

      case KEY_KEYMAP  :
        if (_CommandNameToKey(cmdname, ks->uaction.keymap, keys+1) >= 0)
          return (*keys = i);
        break;

      case KEY_TEXTMAC :
        break;
    }
  }

  return -1;
}

