#include <stdio.h>
#include <fcntl.h>
#ifdef DOS
#include <dos.h>
#endif
#include "defs.h"

#define MY_EOF  0xFF
unsigned MY_BUFSIZ = 1024;


MY_FILE *pascal my_open(filename, mode)
  unsigned char *filename;
  unsigned mode;
{
  register MY_FILE *f;
  int fd;
  char  *malloc();

#if DOS && MSC
  if ((_dos_open(filename, mode, &fd)) != 0)
    return (MY_FILE *) NULL;
#else
  if ((fd = open(filename, mode)) < 0)
    return (MY_FILE *) NULL;
#endif
  f = (MY_FILE *) emalloc(sizeof(MY_FILE));
  f->_file = fd;
  f->_ptr = f->_base = malloc(MY_BUFSIZ);
  return f;
}

void pascal my_close(f)
  MY_FILE *f;
{
#if DOS && MSC
  _dos_close(f->_file);
#else
  close(f->_file);
#endif
  free(f->_base);
  free(f);
}


int pascal my_filbuf(f)
  register MY_FILE *f;
{
  if ((f->_cnt = my_read(f->_file, f->_ptr = f->_base, MY_BUFSIZ)) < MY_BUFSIZ)
    *(f->_ptr + f->_cnt) = MY_EOF;
  f->_cnt--;
  return *(f->_ptr++) & 0xFF;
}

#ifdef MY_GETS
char *pascal my_gets(buf, maxlen, f)
  char *buf;
  int  maxlen;
  MY_FILE *f;
{
  register int c;
  register char *s = buf;

  /* fill the line up till a newline or EOF - don't put the newline in */
  while ((c = my_getc(f)) != MY_EOF && c != '\n' && c != '\r')
    *s++ = c;
  *s = '\0';
  if (c == '\r')
  {
    if (*f->_ptr == '\n')
      c = my_getc(f);
  }
  return (c == MY_EOF && s == buf) ? NULL : buf;
}
#endif /* MY_GETS */


pascal my_read(fd, rbuf, size)
  int  fd;
  unsigned char *rbuf;
  unsigned size;
{
#ifdef DOS
  union REGS r;
  struct SREGS seg;

  r.h.ah = 0x3F;
  r.x.bx = fd;
  r.x.cx = size;
  r.x.dx = FP_OFF(rbuf);
  seg.ds = FP_SEG(rbuf);
  intdosx(&r, &r, &seg);
  return r.x.ax;
#else
  return read(fd, rbuf, size);
#endif /* DOS */
}
