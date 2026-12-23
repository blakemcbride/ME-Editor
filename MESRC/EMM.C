#include <dos.h>

#ifdef TC
/* macros to break MS C "far" pointers into their segment and offset
 * components
 */
#undef  FP_SEG
#undef  FP_OFF
#define FP_SEG(fp) (*((unsigned *)&(fp) + 1))
#define FP_OFF(fp) (*((unsigned *)&(fp)))
#endif

#define PAGESIZE (1 << 14)


EMM_Installed()
{
  union REGS r;
  struct SREGS segs;
  char far *EMM_devname = "EMMXXXX0";
  
  /*
     Get the interrupt address for int 67H. At offset 10, we should
     find the string "EMMXXXX0".                                   
  */
  r.x.ax = 0x3567;
  intdosx(&r, &r, &segs);
  
  if (segs.es)
  {
    char far *name;

    FP_SEG(name) = segs.es;
    FP_OFF(name) = 10;
    if (!strncmp(name, EMM_devname, 8))
      return (0);
  }

  return (0x90);        /* No EMM installed */
}


EMM_GetStatus()
{
  union REGS r;
  int   status;

  r.h.ah = 0x40;
  int86(0x67, &r, &r);
  status = r.h.ah;
  return status;
}

EMM_GetPageFrameAddr(seg)
  unsigned *seg;
{
  union REGS r;
  int   status;

  r.h.ah = 0x41;
  int86(0x67, &r, &r);
  /* Page frame segment is in BX */
  *seg = r.x.bx;
  status = r.h.ah;
  return status;
}

EMM_GetUnallocatedPageCount(free, total)
  unsigned *free, *total;
{
  union REGS r;
  int   status;

  r.h.ah = 0x42;
  int86(0x67, &r, &r);
  *free = r.x.bx;
  *total = r.x.dx;
  status = r.h.ah;
  return status;
}

EMM_AllocatePages(npages, handle)
  int npages;
  unsigned *handle;
{
  union REGS r;
  int   status;

  r.h.ah = 0x43;
  r.x.bx = npages;
  int86(0x67, &r, &r);
  *handle = r.x.dx;
  status = r.h.ah;
  return status;
}

EMM_MapPage(handle, logical_page, physical_page)
  unsigned handle;
  int      logical_page, physical_page;
{
  union REGS r;
  int   status;

  r.h.ah = 0x44;
  r.x.dx = handle;
  r.x.bx = logical_page;
  r.h.al = physical_page;
  int86(0x67, &r, &r);
  status = r.h.ah;
  return status;
}

EMM_FreePages(handle)
  unsigned handle;
{
  union REGS r;
  int   status;

  r.h.ah = 0x45;
  r.x.dx = handle;
  int86(0x67, &r, &r);
  status = r.h.ah;
  return status;
}

EMM_GetVersion(major, minor)
  unsigned *major, *minor;
{
  union REGS r;
  int   status;

  r.h.ah = 0x46;
  int86(0x67, &r, &r);
  *major = (r.h.al & 0xF0) >> 4;
  *minor = r.h.al & 0x0F;
  status = r.h.ah;
  return status;
}

/***************************************************************************/
/*                                                                         */
/*                      EMM TEST ROUTINE                                   */
/*                                                                         */
/***************************************************************************/

/*#define TEST*/

#ifdef TEST

main()
{
  int      status;
  unsigned major, minor;
  unsigned seg;
  unsigned free, total;
  unsigned handle[16];
  int      i;
  
  if (EMM_Installed())
  {
    printf("ERROR - EMM is not installed\n");
    exit(1);
  }

  if ((status = EMM_GetStatus()) != 0)
  {
    printf("ERROR - EMM_GetStatus returns %x\n", status);
    exit(status);
  }

  EMM_GetVersion(&major, &minor);
  printf("Version is %d.%d\n", major, minor);
  
  EMM_GetPageFrameAddr(&seg);
  printf("Page Frame segment is [%04x]\n", seg);
  
  EMM_GetUnallocatedPageCount(&free, &total);
  printf("The are %d free pages and %d total pages\n", free, total);
  
  for (i = 0;  i < 16;  i++)
  {
    status = EMM_AllocatePages(1, &handle[i]);
    if (status != 0)
    {
      printf("Allocating page %d - error %x\n", i, status);
      handle[i] = 0;
    }
    else
    {
      printf("Allocating page %d - handle %d\n", i, handle[i]);
    }
  }

  for (i = 0;  i < 16;  i++)
  {
    if (handle[i])
    {
      char far *page_data;
      char buf[24];
      int  j;

      status = EMM_MapPage(handle[i], 0, i % 4);
      /* Access the ith block of 16K */
      FP_SEG(page_data) = seg;
      FP_OFF(page_data) = (i % 4) * PAGESIZE;
      sprintf(buf, "This is page %d", i);
      for (j = 0;  *page_data++ = buf[j];  j++) ;
    }
  }

  for (i = 0;  i < 16;  i++)
  {
    if (handle[i])
    {
      char far *page_data, far *s;
      char buf[24];
      int  j;

      status = EMM_MapPage(handle[i], 0, i % 4);

      /* Access the ith block of 16K */
      if (status == 0)
      {
        FP_SEG(page_data) = seg;
        FP_OFF(page_data) = (i % 4) * PAGESIZE;
        for (s = page_data, j = 0;  buf[j] = *s++;  j++) ;
        printf("Accessed page %d at addr [%08lx] - data was [%s]\n",
                                          i, page_data, buf);
      }
    }
  }


  for (i = 0;  i < 16;  i++)
  {
    if (handle[i])
      status = EMM_FreePages(handle[i]);
  }
}

#endif /* TEST */
