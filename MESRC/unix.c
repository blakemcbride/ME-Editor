/****************************************************************************/
/* UNIX.C - machine-dependent routines for Unix-like systems: Linux, macOS  */
/*                                                                          */
/* This file takes the place of the DOS modules VIDEO, STRDISP2, DISPDRV,   */
/* KEYINT, BREAK, MACHDEP, VM, EMM, SHELL, DOSTEST, TELLMEM, PFMT, MOUSE,   */
/* MOUAPI, DESQVIEW, MISC and the assembly files. The screen and keyboard   */
/* go through the wide-character version of curses.                         */
/*                                                                          */
/* A character is a single byte in ME. The bytes above 127 are shown as the */
/* characters of the PC's code page 437, as they were under DOS.            */
/****************************************************************************/

#define _XOPEN_SOURCE_EXTENDED 1
#include <locale.h>
#include <langinfo.h>
#include <wchar.h>
#include <signal.h>
#include <termios.h>
#include <sys/select.h>
#include <glob.h>
#include <errno.h>
#include <sys/wait.h>
#include <limits.h>
#ifdef __APPLE__
#include <mach/mach.h>
#include <mach-o/dyld.h>
#define st_mtim st_mtimespec
#endif
#define WINDOW  CURSES_WINDOW   /* these are also types of the editor */
#define SCREEN  CURSES_SCREEN
#include <curses.h>
#undef WINDOW
#undef SCREEN
#undef refresh          /* defs.h renames the editor's own refresh() */
#undef getch

/* CursesKeyName - curses' keyname(), as ME has a function with that name too */
static const char *CursesKeyName(int c)
{
  return keyname(c);
}

#include "defs.h"
#include "keys.h"

#define MAKE_HIGHLITE(i)   ((((i) & 0x0F) << 4) | (((i) >> 4) & 0x0F))

char  KbdRate  = 12,       /* these two exist for the options menu only */
      KbdDelay = 1,
      IsEnhancedKybd = 0;
unsigned MouseHandle = 0;  /* there is no mouse support */

extern char Color, ClrToEOL, BrkFound;
extern int  Highlite;
extern int  bp;            /* current position in the push-back buffer */

static void ScreenEnd(void);
static int  CursesOn = NO;
static int  IsUTF8 = NO;
static int  HasColors = NO;
static int  CurRow = 0, CurCol = 0;     /* where the cursor should be */
static int  CursorShape = 1;
static volatile sig_atomic_t GotHangup = 0;


/****************************************************************************/
/*                      STRING AND MEMORY ROUTINES                          */
/****************************************************************************/

/* me_strcpy - a strcpy() which allows the strings to overlap */
char *me_strcpy(char *dest, char *src)
{
  return memmove(dest, src, strlen(src) + 1);
}

/* me_strncpy0 - copies at most n-1 characters, and always terminates */
char *me_strncpy0(char *dest, char *src, int n)
{
  int len = strnlen(src, n - 1);
  memmove(dest, src, len);
  dest[len] = '\0';
  return dest;
}

/* byteins - opens up a gap of 'count' characters at pos */
byteins(pos, count)
  char *pos;
  int  count;
{
  memmove(pos + count, pos, strlen(pos) + 1);
}

/* strndx - returns the first position of pat in str */
char *strndx(str, slen, pat, plen)
  char *str, *pat;
  int  slen, plen;
{
  return (slen <= 0) ? NULL : memmem(str, slen, pat, plen);
}

/* strrndx - searches backwards for the pattern. Both str and pat point to  */
/*   the LAST character to compare; slen is the # of chars up to there.     */
char *strrndx(str, slen, pat, plen)
  char *str, *pat;
  int  slen, plen;
{
  for (  ;  plen > 0 && slen >= plen;  slen--, str--)
    if (!memcmp(str - plen + 1, pat - plen + 1, plen))
      return str - plen + 1;
  return NULL;
}

int stricmp(char *a, char *b)          { return strcasecmp(a, b); }
int strcmpi(char *a, char *b)          { return strcasecmp(a, b); }
int strnicmp(char *a, char *b, int n)  { return strncasecmp(a, b, n); }

char *strupr(char *str)
{
  char *s;
  for (s = str;  *s;  s++)  *s = toupper(*s);
  return str;
}

char *strlwr(char *str)
{
  char *s;
  for (s = str;  *s;  s++)  *s = tolower(*s);
  return str;
}

long filelength(int fd)
{
  struct stat st;
  return (fstat(fd, &st) == 0) ? (long) st.st_size : 0L;
}

/* MemAlloc - storage for the text of the buffers, see MEMEM.H */
HANDLE MemAlloc(unsigned size)
{
  return (HANDLE) calloc(size ? size : 1, 1);
}

/* MemBig - like emalloc(), but for sizes which may not fit in an int */
char *MemBig(long size)
{
  char *s = malloc(size);

  if (s == NULL)
  {
    ScreenEnd();
    fprintf(stderr, "me: out of memory\n");
    exit(1);
  }
  return s;
}

pascal print_mem()
{
  char buf[64];

  sprintf(buf, "Free memory is about %lu megabytes", how_much_mem());
  err(buf);
}

/* how_much_mem - free memory in megabytes */
unsigned long pascal how_much_mem()
{
#ifdef __APPLE__
  vm_statistics64_data_t vm;
  mach_msg_type_number_t n = HOST_VM_INFO64_COUNT;
  mach_port_t host = mach_host_self();
  kern_return_t rc = host_statistics64(host, HOST_VM_INFO64, (host_info64_t) &vm, &n);

  mach_port_deallocate(mach_task_self(), host);
  if (rc != KERN_SUCCESS)
    return 0;
  return ((unsigned long) vm.free_count + vm.inactive_count) *
         (unsigned long) sysconf(_SC_PAGESIZE) / (1024 * 1024);
#else
  return (unsigned long) sysconf(_SC_AVPHYS_PAGES) / 1024 *
         (unsigned long) sysconf(_SC_PAGESIZE) / 1024;
#endif
}

/* program_path - finds the file of the running program, links resolved. The */
/*   result is its length, or 0 if it is not known.                          */
static int program_path(char *path, int size)
{
#ifdef __APPLE__
  char     raw[PATH_MAX], real[PATH_MAX];
  uint32_t n = sizeof(raw);

  if (_NSGetExecutablePath(raw, &n) != 0 || !realpath(raw, real) ||
      strlen(real) >= size)
    return 0;
  strcpy(path, real);
  return strlen(path);
#else
  int len = readlink("/proc/self/exe", path, size - 1);

  if (len <= 0)
    return 0;
  path[len] = '\0';
  return len;
#endif
}


/****************************************************************************/
/*                                  FILES                                   */
/****************************************************************************/

/* me_path - takes the next directory from a list like $PATH. Returns the   */
/*   rest of the list, or NULL if there was nothing left.                   */
char *me_path(char *list, char *dir, int size)
{
  int len;

  while (list && *list)
  {
    len = strcspn(list, ":;");
    if (len > 0 && len < size)
    {
      memcpy(dir, list, len);
      dir[len] = '\0';
      return list + len + (list[len] != '\0');
    }
    list += len + (list[len] != '\0');
  }
  return NULL;
}

/* sysfile_try - tries a directory, and its HELP and MACROS subdirectories */
static MY_FILE *sysfile_try(char *dir, char *fname, int mode, int subdirs)
{
  static char *subs[] = { "", "HELP/", "MACROS/" };
  char buf[2*MAXCHARS + 16];
  MY_FILE *f = NULL;
  int  i;

  for (i = 0;  !f && i < (subdirs ? 3 : 1);  i++)
  {
    snprintf(buf, sizeof(buf), "%s/%s%s", dir, subs[i], fname);
    f = my_open(buf, mode);
  }
  return f;
}

/* sysfile_open - finds one of ME's own files (CONFIG.ME, MEHELP.n, macros). */
/*   Looks in the current directory, the directories of $ME (or, if that is  */
/*   not set, where ME is installed or was built), and those of $PATH.       */
MY_FILE *pascal sysfile_open(fname, mode)
  char *fname;
  int  mode;
{
  MY_FILE *f;
  char *list, *s, dir[MAXCHARS];
  int  len, i;
  static char *places[] = { "", "/../share/me", "/.." };

  if ((f = my_open(fname, mode)) != NULL || *fname == '/')
    return f;

  if ((list = getenv("ME")) != NULL && *list)
  {
    while (!f && (list = me_path(list, dir, sizeof(dir))) != NULL)
      f = sysfile_try(dir, fname, mode, YES);
  }
  else if (program_path(dir, sizeof(dir)) > 0)
  {
    if ((s = strrchr(dir, '/')) != NULL)
      *s = '\0';
    len = strlen(dir);
    for (i = 0;  !f && i < 3;  i++)
    {
      snprintf(dir + len, sizeof(dir) - len, "%s", places[i]);
      f = sysfile_try(dir, fname, mode, YES);
    }
  }

  for (list = getenv("PATH");
       !f && (list = me_path(list, dir, sizeof(dir))) != NULL;  )
    f = sysfile_try(dir, fname, mode, NO);

  return f;
}


/* note_disk - remembers what the file of a buffer is like on the disk */
void note_disk(BUFINFO *b, char *fname)
{
  struct stat st;

  b->disk_size = -1;
  if (stat(fname, &st) == 0)
  {
    b->disk_size = st.st_size;
    b->disk_sec  = st.st_mtim.tv_sec;
    b->disk_nsec = st.st_mtim.tv_nsec;
  }
}

/* disk_changed - has another program written the file of a buffer? */
int disk_changed(BUFINFO *b, char *fname)
{
  struct stat st;

  return stat(fname, &st) == 0 &&
         (st.st_size != b->disk_size || st.st_mtim.tv_sec != b->disk_sec ||
          st.st_mtim.tv_nsec != b->disk_nsec);
}

/* same_dir - are the directories of two file names the same? */
static int same_dir(char *a, char *b)
{
  char da[MAXCHARS], db[MAXCHARS], *s;
  struct stat sa, sb;

  me_strncpy0(da, a, sizeof(da));
  me_strncpy0(db, b, sizeof(db));
  if ((s = strrchr(da, '/')) != NULL)  s[1] = '\0';  else strcpy(da, ".");
  if ((s = strrchr(db, '/')) != NULL)  s[1] = '\0';  else strcpy(db, ".");
  return stat(da, &sa) == 0 && stat(db, &sb) == 0 &&
         sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

/* same_file - do two names, perhaps written differently, mean one file? */
int same_file(char *a, char *b)
{
  struct stat sa, sb;
  char *na, *nb;
  int  ra, rb;

  if (!strcmp(a, b))
    return YES;
  ra = stat(a, &sa);
  rb = stat(b, &sb);
  if (ra == 0 && rb == 0)
    return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
  if (ra == 0 || rb == 0)
    return NO;

  /* Neither of them exists yet */
  na = (na = strrchr(a, '/')) ? na + 1 : a;
  nb = (nb = strrchr(b, '/')) ? nb + 1 : b;
  return !strcmp(na, nb) && same_dir(a, b);
}

/* copy_file - copies a file, giving the copy the same permissions */
int copy_file(char *src, char *dest)
{
  char buf[16384];
  struct stat st;
  int  in, out, n, ok = NO;

  if ((in = open(src, O_RDONLY)) < 0)
    return NO;
  if (fstat(in, &st) == 0 && S_ISREG(st.st_mode))
  {
    unlink(dest);
    if ((out = open(dest, O_WRONLY | O_CREAT | O_EXCL, 0600)) >= 0)
    {
      while ((n = read(in, buf, sizeof(buf))) > 0 && write(out, buf, n) == n)  ;
      ok = (n == 0);
      fchmod(out, st.st_mode & 0777);
      if (close(out) != 0)
        ok = NO;
    }
  }
  close(in);
  return ok;
}


/* The file searching functions of the macro language */
static glob_t GlobList;
static int    GlobIndex = -1;           /* -1 when there is no list */

/* FileFindFirst - starts a search for the ordinary files matching a spec */
int FileFindFirst(char *spec)
{
  char pat[MAXCHARS];
  int  len;

  if (GlobIndex >= 0)
    globfree(&GlobList);
  GlobIndex = -1;

  /* DOS takes "*.*" for all the files, even those without a dot */
  me_strncpy0(pat, spec, sizeof(pat));
  len = strlen(pat);
  if (len >= 3 && !strcmp(pat + len - 3, "*.*") && (len == 3 || pat[len-4] == '/'))
    pat[len-2] = '\0';

  if (glob(pat, 0, NULL, &GlobList) != 0)
    return NO;
  GlobIndex = 0;
  if (*FileFindNext() == '\0')
    return NO;
  GlobIndex--;                          /* so that it is returned again */
  return YES;
}

/* FileFindNext - returns the next name without its directory, or "" */
char *FileFindNext()
{
  struct stat st;
  char *path, *s;

  while (GlobIndex >= 0 && GlobIndex < GlobList.gl_pathc)
  {
    path = GlobList.gl_pathv[GlobIndex++];
    if (stat(path, &st) == 0 && S_ISREG(st.st_mode))
      return (s = strrchr(path, '/')) ? s + 1 : path;
  }
  return "";
}

/* Versions of library functions which the macros call with DOS arguments */
int me_mkdir(char *dir)
{
  return mkdir(dir, 0777);
}

char *me_getcwd()
{
  static char dir[MAXCHARS];
  return getcwd(dir, sizeof(dir)) ? dir : "";
}


/****************************************************************************/
/*                                 SCREEN                                   */
/****************************************************************************/

/* The Unicode equivalents of the characters of code page 437 */
static const wchar_t LowChars[32] =
{
  0x0020,0x263A,0x263B,0x2665,0x2666,0x2663,0x2660,0x2022,
  0x25D8,0x25CB,0x25D9,0x2642,0x2640,0x266A,0x266B,0x263C,
  0x25BA,0x25C4,0x2195,0x203C,0x00B6,0x00A7,0x25AC,0x21A8,
  0x2191,0x2193,0x2192,0x2190,0x221F,0x2194,0x25B2,0x25BC
};
static const wchar_t HighChars[129] =
{
  0x2302,
  0x00C7,0x00FC,0x00E9,0x00E2,0x00E4,0x00E0,0x00E5,0x00E7,
  0x00EA,0x00EB,0x00E8,0x00EF,0x00EE,0x00EC,0x00C4,0x00C5,
  0x00C9,0x00E6,0x00C6,0x00F4,0x00F6,0x00F2,0x00FB,0x00F9,
  0x00FF,0x00D6,0x00DC,0x00A2,0x00A3,0x00A5,0x20A7,0x0192,
  0x00E1,0x00ED,0x00F3,0x00FA,0x00F1,0x00D1,0x00AA,0x00BA,
  0x00BF,0x2310,0x00AC,0x00BD,0x00BC,0x00A1,0x00AB,0x00BB,
  0x2591,0x2592,0x2593,0x2502,0x2524,0x2561,0x2562,0x2556,
  0x2555,0x2563,0x2551,0x2557,0x255D,0x255C,0x255B,0x2510,
  0x2514,0x2534,0x252C,0x251C,0x2500,0x253C,0x255E,0x255F,
  0x255A,0x2554,0x2569,0x2566,0x2560,0x2550,0x256C,0x2567,
  0x2568,0x2564,0x2565,0x2559,0x2558,0x2552,0x2553,0x256B,
  0x256A,0x2518,0x250C,0x2588,0x2584,0x258C,0x2590,0x2580,
  0x03B1,0x00DF,0x0393,0x03C0,0x03A3,0x03C3,0x00B5,0x03C4,
  0x03A6,0x0398,0x03A9,0x03B4,0x221E,0x03C6,0x03B5,0x2229,
  0x2261,0x00B1,0x2265,0x2264,0x2320,0x2321,0x00F7,0x2248,
  0x00B0,0x2219,0x00B7,0x221A,0x207F,0x00B2,0x25A0,0x00A0
};

/* ScreenEnd - leaves curses. Safe to call more than once. */
static void ScreenEnd()
{
  if (CursesOn)
  {
    CursesOn = NO;
    endwin();
  }
}

/* PutCell - writes one character at a 0-based position */
static void PutCell(int row, int col, int c, int attr)
{
  static const short dos2curses[8] =
  {
    COLOR_BLACK, COLOR_BLUE,    COLOR_GREEN,  COLOR_CYAN,
    COLOR_RED,   COLOR_MAGENTA, COLOR_YELLOW, COLOR_WHITE
  };
  static char  made[256];
  int     fg = attr & 0x0F, bg = (attr >> 4) & 0x07, pair = 0;
  attr_t  a = A_NORMAL;
  wchar_t wc[2];
  cchar_t cell;

  if (HasColors)
  {
    int f = dos2curses[fg & 7];
    if (fg & 8)
      if (COLORS >= 16 && COLOR_PAIRS > 128)
        f += 8;
      else
      {
        a |= A_BOLD;
        fg &= 7;
      }
    pair = bg * 16 + fg + 1;
    if (COLOR_PAIRS <= 128)
      pair = (bg * 8 + (fg & 7)) % (COLOR_PAIRS - 1) + 1;
    if (!made[pair])
    {
      init_pair(pair, f, dos2curses[bg]);
      made[pair] = 1;
    }
  }
  else
  {
    if ((fg & 7) == 0 && bg != 0)
      a |= A_REVERSE;
    if (fg & 8)
      a |= A_BOLD;
  }

  c &= 0xFF;
  wc[0] = (c < ' ') ? LowChars[c] : (c >= 127) ? HighChars[c - 127] : c;
  wc[1] = 0;
  if (!IsUTF8 && (c < ' ' || c >= 127))
    wc[0] = (c == 0xB3) ? '|' : (c == 0xB0) ? '#' : '?';
  setcchar(&cell, wc, a, pair, NULL);
  mvadd_wch(row, col, &cell);
}

static int DispAttr(int attr)
{
  return ((Highlite) ? MAKE_HIGHLITE(attr) : attr) & 0x7F;
}

int StrdispLeft = 0;    /* the first column of the window being drawn, or 0 */

/* strdisp - displays a string from (row,col) to maxcol, which are 0-based. */
/*   Expands tabs. Blanks out the rest of the area if ClrToEOL is set.      */
int strdisp(row, col, maxcol, attr, str)
  int  row, col, maxcol, attr;
  char *str;
{
  int  c, n, wcol;

  if (!CursesOn || row < 0 || row >= LINES || col < 0)
    return 0;
  if (maxcol > COLS - 1)
    maxcol = COLS - 1;
  attr = DispAttr(attr);

  /* wcol is the column within the text, which is needed for the tabs */
  wcol = (StrdispLeft) ? StrdispLeft :
         (CurrBuffer && CurrBuffer->window) ? CurrBuffer->window->left : 1;

  /* Test the column first, as a single character may come without a '\0' */
  while (str && col <= maxcol && (c = *str++) != '\0')
  {
    n = 1;
    if (c == '\t')
    {
      n = jap_ntabstop(wcol) - wcol;
      c = ' ';
    }
    for (wcol += n;  n > 0 && col <= maxcol;  n--)
      PutCell(row, col++, c, attr);
  }

  if (ClrToEOL)
    while (col <= maxcol)
      PutCell(row, col++, ' ', attr);
  return 0;
}

/* ScreenFlush - brings the terminal up to date */
void ScreenFlush()
{
  if (CursesOn)
  {
    move((CurRow < 0) ? 0 : (CurRow >= LINES) ? LINES-1 : CurRow,
         (CurCol < 0) ? 0 : (CurCol >= COLS)  ? COLS-1  : CurCol);
    wrefresh(stdscr);
  }
}

/* What xterm and most others send for these keys, which the terminal's entry */
/*   in the terminfo of macOS and of older systems may lack                    */
static struct { char *seq; int code; } XtermKeys[] =
{
  { "\033[1;5D", CTRL_LEFT },  { "\033[1;5C", CTRL_RIGHT },
  { "\033[1;5H", CTRL_HOME },  { "\033[1;5F", CTRL_END },
  { "\033[5;5~", CTRL_PGUP },  { "\033[6;5~", CTRL_PGDN },
  { "\033[1;2A", SH_UP },      { "\033[1;2B", SH_DOWN },
  { "\033[1;2D", SH_LEFT },    { "\033[1;2C", SH_RIGHT },
  { "\033[1;2H", SH_HOME },    { "\033[1;2F", SH_END },
};

/* getDisp - starts up curses and finds out the size of the screen */
pascal getDisp()
{
  int i;

  setlocale(LC_CTYPE, "");
  IsUTF8 = !strcmp(nl_langinfo(CODESET), "UTF-8");

  if (!isatty(0) || !isatty(1))
  {
    fprintf(stderr, "me: the input and output must be a terminal\n");
    exit(1);
  }

  set_escdelay(25);             /* ESC and a key at once is <ALT> key */
  initscr();
  CursesOn = YES;
  atexit(ScreenEnd);
  noecho();
  nonl();
  raw();
  keypad(stdscr, TRUE);
  scrollok(stdscr, FALSE);
  define_key("\033Om", KEY_MAX + 1);      /* the grey minus and plus keys */
  define_key("\033Ok", KEY_MAX + 2);
  for (i = 0;  i < sizeof(XtermKeys)/sizeof(XtermKeys[0]);  i++)
    if (key_defined(XtermKeys[i].seq) == 0)
      define_key(XtermKeys[i].seq, KEY_MAX + 3 + i);
  if (has_colors())
    HasColors = (start_color() == OK && COLOR_PAIRS >= 64);

  screen.width  = min(COLS, 255);
  screen.length = min(LINES, MAX_SCREENLINES) - 1;
  if (screen.width < 20 || screen.length < 4)
  {
    ScreenEnd();
    fprintf(stderr, "me: the terminal window is too small\n");
    exit(1);
  }
}

/* SetScreenSize - for the -c and -r options, 0 leaves a value alone */
SetScreenSize(rows, cols)
{
  if (rows > 4)
    screen.length = min(rows, min(LINES, MAX_SCREENLINES)) - 1;
  if (cols >= 20)
    screen.width = min(cols, min(COLS, 255));
}

/* scrnclr - clears the screen to the current color */
int cdecl scrnclr()
{
  int row, col;

  if (CursesOn)
    for (row = 0;  row < LINES;  row++)
      for (col = 0;  col < COLS;  col++)
        PutCell(row, col, ' ', Color & 0x7F);
  return 0;
}

int cdecl scrnpos(row, col)
  int row, col;
{
  CurRow = row;
  CurCol = col;
  return 0;
}

pascal scrnwhr(row, col)
  int *row, *col;
{
  *row = CurRow;
  *col = CurCol;
}

/* clrline - erases from the cursor to column maxcol */
pascal clrline(attr, maxcol)
  int attr, maxcol;
{
  ClrToEOL++;
  strdisp(CurRow, CurCol, maxcol, attr, "");
  ClrToEOL--;
}

/* tty_outc - writes a character and advances the cursor */
pascal tty_outc(c, attr)
  int c, attr;
{
  if (CursesOn && CurRow >= 0 && CurRow < LINES && CurCol >= 0 && CurCol < COLS)
    PutCell(CurRow, CurCol, c, DispAttr(attr));
  CurCol++;
}

/* BACK - erases the character to the left */
pascal BACK()
{
  if (CurCol > 0)
  {
    CurCol--;
    tty_outc(' ', (CurrWindow) ? CurrWindow->color : Color);
    CurCol--;
  }
}

/* cursize - a block cursor in insert mode, an underline otherwise */
pascal cursize()
{
  CursorShape = (insmode == YES) ? 2 : 1;
  if (CursesOn)
    curs_set(CursorShape);
}

int vidsetcursor(startscan, endscan)
  int startscan, endscan;
{
  if (CursesOn)
    curs_set((startscan > endscan || (startscan & 0x20)) ? 0 :
             (endscan - startscan > 2) ? 2 : 1);
  return 0;
}

/* vscroll - scrolls a region up (n > 0) or down (n < 0), coords 0-based */
vscroll(x1, y1, x2, y2, n)
{
  cchar_t cells[256];
  int row, col, src, width = min(x2, COLS-1) - x1 + 1;
  int step = (n > 0) ? 1 : -1;

  if (!CursesOn || width <= 0 || width >= 256)
    return;

  y2 = min(y2, LINES-1);
  for (row = (n > 0) ? y1 : y2;  row >= y1 && row <= y2;  row += step)
  {
    src = row + n;
    if (src >= y1 && src <= y2)
    {
      mvin_wchnstr(src, x1, cells, width);
      mvadd_wchnstr(row, x1, cells, width);
    }
    else
      for (col = x1;  col < x1 + width;  col++)
        PutCell(row, col, ' ', CurrWindow->color & 0x7F);
  }
}

IsEGA()  { return NO; }         /* the size of the terminal is fixed */
IsVGA()  { return NO; }
Toggle43LineMode(lines)  { }
DispDrvLoad(name) char *name; { }
DispDrvUnload()   { return YES; }
DispDrvEnable()   { return YES; }
DispDrvDisable()  { return YES; }

/* ShellBegin, ShellEnd - give the terminal to a command, and take it back */
static void ShellBegin()
{
  if (CursesOn)
  {
    move(LINES-1, 0);
    wrefresh(stdscr);
    def_prog_mode();
    endwin();
  }
}

static void ShellEnd()
{
  if (CursesOn)
  {
    reset_prog_mode();
    clearok(stdscr, TRUE);
    wrefresh(stdscr);
    curs_set(CursorShape);
  }
}

/* ShellPause - waits until <ENTER> is pressed, outside of curses */
static void ShellPause()
{
  int c;
  while ((c = getchar()) != '\n' && c != EOF)  ;
  clearerr(stdin);
}

/* ShowDOSScreen - shows what was on the screen before ME was started */
pascal ShowDOSScreen()
{
  ShellBegin();
  ShellPause();
  ShellEnd();
  DrawAllWindows();
}

SoundBeep()
{
  if (CursesOn)
    beep();
}


/****************************************************************************/
/*                                KEYBOARD                                  */
/****************************************************************************/

#define NPENDING  32
static int Pending[NPENDING];   /* keys which were read but not returned yet */
static int nPending = 0, iPending = 0;

static void AddPending(int c)
{
  if (iPending >= nPending)
    iPending = nPending = 0;
  if (nPending < NPENDING)
    Pending[nPending++] = c;
}

/* Keys whose codes curses knows */
static struct { int key, code; } CursesKeys[] =
{
  { KEY_UP, _UP },         { KEY_DOWN, _DOWN },
  { KEY_LEFT, _LEFT },     { KEY_RIGHT, _RIGHT },
  { KEY_HOME, HOMEKEY },   { KEY_END, END },
  { KEY_PPAGE, PGUP },     { KEY_NPAGE, PGDN },
  { KEY_IC, _INSCHAR },    { KEY_DC, _DELCHAR },
  { KEY_BACKSPACE, 8 },    { KEY_ENTER, '\r' },
  { KEY_BTAB, BACKTAB },   { KEY_B2, SH_FIVE },
  { KEY_A1, HOMEKEY },     { KEY_A3, PGUP },
  { KEY_C1, END },         { KEY_C3, PGDN },
  { KEY_FIND, HOMEKEY },   { KEY_SELECT, END },
  { KEY_SR, SH_UP },       { KEY_SF, SH_DOWN },
  { KEY_SLEFT, SH_LEFT },  { KEY_SRIGHT, SH_RIGHT },
  { KEY_SHOME, SH_HOME },  { KEY_SEND, SH_END },
  { KEY_SPREVIOUS, SH_PGUP }, { KEY_SNEXT, SH_PGDN },
  { KEY_SIC, SH_INS },     { KEY_SDC, SH_DEL },
  { KEY_PRINT, PRTSCREEN },
  { KEY_MAX + 1, 136 },    { KEY_MAX + 2, 140 },
};

/* Keys which curses knows only by the name of their terminfo entry */
static struct { char *name; int code; } NamedKeys[] =
{
  { "kLFT5", CTRL_LEFT },  { "kRIT5", CTRL_RIGHT },
  { "kHOM5", CTRL_HOME },  { "kEND5", CTRL_END },
  { "kPRV5", CTRL_PGUP },  { "kNXT5", CTRL_PGDN },
  { "kUP",   SH_UP },      { "kDN",   SH_DOWN },
};

/* AltKey - the code of <ALT> c */
static int AltKey(int c)
{
  static char *rows[] = { "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM", "12345678", "90-+" };
  static int  base[] =  { 144, 158, 172, 248, 128 };
  char *s;
  int  i;

  if (c == '=')
    c = '+';
  c = toupper(c);
  for (i = 0;  i < 5;  i++)
    if ((s = strchr(rows[i], c)) != NULL)
      return base[i] + (s - rows[i]);
  return 0;
}

/* FunctionKey - translates a curses key into one of ME's key codes */
static int FunctionKey(int c)
{
  int  i, n;
  const char *name;

  if (c >= KEY_F(1) && c <= KEY_F(63))
  {
    n = c - KEY_F(1);           /* 12 plain, 12 shifted, 12 ctrl, then alt */
    i = n % 12;
    if (n < 12)
      return F1 + i;            /* F11 and F12 have the codes 197 and 198 */
    if (i >= 10)
      return 0;
    return (n < 24) ? SH_F1 + i : (n < 36) ? CTRL_F1 + i :
           (n >= 48 && n < 60) ? ALT_F1 + i : 0;
  }
  if (c >= KEY_MAX + 3 && c < KEY_MAX + 3 + sizeof(XtermKeys)/sizeof(XtermKeys[0]))
    return XtermKeys[c - KEY_MAX - 3].code;
  for (i = 0;  i < sizeof(CursesKeys)/sizeof(CursesKeys[0]);  i++)
    if (CursesKeys[i].key == c)
      return CursesKeys[i].code;
  if ((name = CursesKeyName(c)) != NULL)
    for (i = 0;  i < sizeof(NamedKeys)/sizeof(NamedKeys[0]);  i++)
      if (!strcmp(name, NamedKeys[i].name))
        return NamedKeys[i].code;
  return 0;
}

/* ReadKey - reads a key from the terminal, 0 if there was none in time */
static int ReadKey()
{
  static int nErrors = 0;
  wint_t wc, wc2;
  int    rc, i, n;
  char   mb[MB_LEN_MAX + 1];
  mbstate_t state;

  wtimeout(stdscr, 50);
  rc = get_wch(&wc);
  if (rc == ERR)
  {
    /* If there is something to read and yet we got nothing, time and again, */
    /* then the terminal has gone away.                                      */
    /* It is select(), as the poll() of macOS may not work on terminals.     */
    fd_set fds;
    struct timeval now;
    FD_ZERO(&fds);  FD_SET(0, &fds);
    now.tv_sec = now.tv_usec = 0;
    if (select(1, &fds, NULL, NULL, &now) > 0 && ++nErrors > 20)
      GotHangup = 1;
    return 0;
  }
  nErrors = 0;

  if (rc == KEY_CODE_YES)
    return FunctionKey(wc);

  if (wc == ESC)
  {
    wtimeout(stdscr, 0);
    rc = get_wch(&wc2);
    if (rc == OK && wc2 < 128 && (n = AltKey(wc2)) != 0)
      return n;
    if (rc != ERR)              /* not an <ALT> key, so keep both keys */
      (rc == KEY_CODE_YES) ? ungetch(wc2) : unget_wch(wc2);
    return ESC;
  }

  if (wc == 127)
    return 8;
  if (wc == ('_' & 0x1F))       /* CTRL-_ is also CTRL-/ on most terminals */
    return 136;                 /* the grey minus key, which means undo    */
  if (wc < 128)
    return wc;

  /* The codes above 127 stand for function keys. Use <QUOTE> to insert the */
  /* bytes of another character literally.                                  */
  memset(&state, 0, sizeof(state));
  n = wcrtomb(mb, wc, &state);
  for (i = 0;  i < n;  i++)
  {
    AddPending(_QUOTE);
    AddPending((unsigned char) mb[i]);
  }
  return (iPending < nPending) ? Pending[iPending++] : 0;
}

/* SaveAndQuit - the terminal is gone, or we were asked to terminate */
static void SaveAndQuit()
{
  BUFINFO *b;

  save_world(SAVE);
  for (b = BufferList;  b;  b = b->next_buf)
    if (b->buf_modified && b->filename)
      MakeBK2file(b);
  ScreenEnd();
  exit(1);
}

/* CheckBreak - handles a pending CTRL-\, which interrupts the editor */
void CheckBreak()
{
  if (GotHangup)
    SaveAndQuit();
  if (BrkFound)
  {
    BrkFound = NO;
    if (IS_STATE(STARTING_UP) || !CurrWindow || !CurrBuffer)
    {
      ScreenEnd();
      exit(1);
    }
    SubstReset();               /* the hook may look at the text */
    HookRun(EVENT_CTRL_BREAK);
    InterpReset();              /* as we are not going back there */
    bp = -1;
    MEinterrupt(YES);
  }
}

/* kb - returns the code of a key, or 0 if none was pressed */
pascal kb()
{
  int c;

  CheckBreak();
  if (iPending < nPending)
    return Pending[iPending++];
  if (!CursesOn)
    return '\r';

  ScreenFlush();
  if ((c = ReadKey()) == 0)
    if (CurrBuffer)             /* not before there is a file */
      HookRun(EVENT_IDLE);
  return c;
}

KbdFlush()
{
  iPending = nPending = 0;
  if (CursesOn)
    flushinp();
}

/* CatchSignal - handler for the signals we are interested in */
static void CatchSignal(int sig)
{
  if (sig == SIGQUIT)
    BrkFound = YES;
  else
    GotHangup = 1;
}

/* InitKeyboard - lets all control keys through to the editor, apart from   */
/*   CTRL-\ which stands for the PC's CTRL-BREAK.                            */
InitKeyboard()
{
  struct termios t;
  struct sigaction sa;

  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = CatchSignal;
  sigaction(SIGQUIT, &sa, NULL);
  sigaction(SIGHUP,  &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);

  if (tcgetattr(0, &t) == 0)
  {
    t.c_lflag |= ISIG;
    t.c_cc[VINTR] = t.c_cc[VSUSP] = _POSIX_VDISABLE;
#ifdef VDSUSP
    t.c_cc[VDSUSP] = _POSIX_VDISABLE;   /* CTRL-Y would suspend us on macOS */
#endif
    t.c_cc[VQUIT] = '\\' & 0x1F;
    tcsetattr(0, TCSANOW, &t);
    def_prog_mode();
  }
}

pascal SetKbdSpeed()       { }
int cdecl p_getshift()     { return 0; }
pascal getshift()          { return 0; }
pascal CheckEnhancedKybd() { return NO; }
InitMouse()                { return 0; }
MouseTerminate()           { }
getbrk()                   { return NO; }
rstbrk()                   { }
setbrk()                   { }
int23ini(flag) char *flag; { }
int23res()                 { }


/****************************************************************************/
/*                      TIME AND OPERATING SYSTEM COMMANDS                  */
/****************************************************************************/

/* BIOSGetTime - the clock of the PC, which ticks 18.2 times a second */
unsigned long pascal BIOSGetTime()
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (unsigned long) (t.tv_sec * 18.2065 + t.tv_nsec * 18.2065e-9);
}

GetShellCmd(cmd)
  char *cmd;
{
  char *shell = getenv("SHELL");

  me_strncpy0(cmd, (shell && *shell) ? shell : "/bin/sh", MAXCHARS);
  return getarg(cmd, "Command (just ENTER for a shell) : ", -MAXCHARS) ? YES : NO;
}

/* MYsystem - runs a command and returns its exit status, -1 if it failed */
int MYsystem(cmd)
  char *cmd;
{
  int rc = system(cmd);
  return (rc != -1 && WIFEXITED(rc)) ? WEXITSTATUS(rc) : -1;
}

/* do_unix_cmd - the <OS COMMAND> command */
pascal do_unix_cmd()
{
  char cmd[MAXCHARS];
  int  rc;

  if (!GetShellCmd(cmd))
  {
    gen_int_return(-1);
    return;
  }

  ShellBegin();
  rc = MYsystem(cmd);
  if (!Is_Interpreting)
  {
    printf("\n[press ENTER to return to ME]");
    fflush(stdout);
    ShellPause();
  }
  ShellEnd();
  gen_int_return(rc);
  WHOLE_NEW_SCREEN();
  DrawAllWindows();
}

/* dostrap - the <DOS CAPTURE> command: puts a command's output in a buffer */
pascal dostrap()
{
  char cmd[MAXCHARS], tmpname[] = "/tmp/meXXXXXX", *line;
  int  fd, id, savefd[3], rc;

  *cmd = '\0';
  if (!getarg(cmd, "Command to capture : ", MAXCHARS) || !*cmd)
  {
    gen_int_return(-1);
    return NO;
  }

  if ((fd = mkstemp(tmpname)) < 0)
  {
    err("Can't open a temporary file");
    gen_int_return(-1);
    return NO;
  }

  line = emalloc(strlen(cmd) + 64);
  sprintf(line, "{ %s\n} </dev/null >%s 2>&1", cmd, tmpname);
  message("running...", NO);
  ScreenFlush();
  rc = MYsystem(line);
  free(line);
  close(fd);

  if ((id = create_buffer(tmpname)) != 0)
  {
    change_bufname(find_buffer(id), "capture.out");
    show_buffer(id);
  }
  unlink(tmpname);
  gen_int_return(rc);
  return YES;
}
