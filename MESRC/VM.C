/*************************************************************************/
/* VM.C - virtual memory manager for the ME Text Editor                  */
/*                                                                       */
/* (C) Copyright  1988   Marc Adler    All Rights Reserved               */
/*************************************************************************/

/* Comment this out if you don't want the VM mgr to use expanded memory  */
#ifdef DOS
#define EMM
#endif

#include <stdio.h>
#include <fcntl.h>
#include <io.h>
#ifndef TC
#include <sys\types.h>
#endif
#include <sys\stat.h>
#include "vm.h"

/*
  We need a "true" unsigned version of max and min, not the ones returning
  an integer.
*/
#define umax(a, b) (((a) >= (b)) ? (a) : (b) ) 
#define umin(a, b) (((a) <= (b)) ? (a) : (b) )


#if TC && COVICI
#define MAX_PAGES     1024        /* number of page structures in array */
PAGE page_array[MAX_PAGES];
#endif


/* 
  Macro to return a ptr to a freeinfo structure
*/
#define FREEPTR(pg, offset)   (FREEINFO *) (pg->memaddr + offset)

unsigned TotalPages = 0;	         /* Total # of pages allocated */
char VMInitialized = NO;	         /* YES if the VMM has be initialized */
PAGE *PageList = NULL;		         /* Linked list of pages */
VMFILE VMFile;			               /* VM File info */
unsigned VMPageSize = PAGESIZE;    /* Pagesize of a VM block */
unsigned MaxPageSlots = MAXSLOTS;  /* number of page slots in the VM file */
unsigned long LRUclock = 0;        /* Clock used for LRU swapping */
unsigned Err_OutOfDOSMemory = NO;  /* YES if DOS has no more memory */

/* Variables for debugging */
int TotalBuffersInMemory = 0;
int MaxBuffersAllowed = 2;      /* for testing the swapping algorithm */
char VMDebug = YES;
FILE *DebugFp;

PAGE *FindLRUPage();
char *mymalloc();

#ifdef UNIX
extern  int pascal err();
extern  unsigned char *pascal emalloc();
extern  unsigned long pascal how_much_mem();
extern  int pascal print_mem();
extern  int pascal die();
pascal  DisplayPagelistInfo();
#else
extern  int pascal err(unsigned char *msg);
extern  unsigned char *pascal emalloc(unsigned size);
extern  unsigned long pascal how_much_mem(void);
extern  int pascal print_mem(void);
extern  int pascal die(int);
pascal  DisplayPagelistInfo(void);
#endif





/* VMInit
     Initialize the Virtual Memory Manager (VMM).
*/
VMInit()
{
  char *mktemp(), *strcpy(), *getenv();
  char *pascal strend();
  int  i;
  char *tempdir;
  char *template = "VMXXXXXX";
  char tempbuf[66];
  
#ifdef EMM
  EMM_init();		/* Initializes the expanded memory mgr */
#endif

  /* Create the VM swap file. Try to use the path specified in the
     METEMP environment variable. If METEMP was not specified, use
     the current directory.
  */
  VMFile.filename[0] = '\0';
  if ((tempdir = getenv("METEMP")) != NULL)
  {
    char *end = strend(strcpy(VMFile.filename, tempdir)) - 1;
    if (*end != '\\')                      /* add the backslash */
    {
      *++end = '\\';
      *++end = '\0';
    }
  }

  strcpy(tempbuf, template);  /* we do this cause mktemp() modifies a const */
  strcat(VMFile.filename, mktemp(tempbuf));
  if ((VMFile.fd = open(VMFile.filename, O_RDWR|O_TRUNC|O_CREAT|O_BINARY
#ifdef DOS
                                 ,S_IWRITE|S_IREAD)) < 0)
#else
#ifdef OS2
                                 ,S_IWRITE|S_IREAD)) < 0)
#else
                                 )) < 0)
#endif
#endif
  {
    err("VMM - Cannot initialize VM system");
    die(-1);
  }
  
  for (i = 0;  i < MaxPageSlots;  i++)
    VMFile.slottable[i].page = NULL;

  VMInitialized = YES;

  DebugFp = stdout;
  if (VMDebug)
  {
#ifdef DEBUG
    DebugFp = fopen("VMDEBUG", "w");
#endif
  }

#if TC && COVICI
  for (i = 0;  i < MAX_PAGES;  i++)
    page_array[i].memaddr = (char *) -1;
#endif

  return 0;
}


/* VMTerminate
     Close and delete the VM swap file.
*/
VMTerminate()
{
  if (VMInitialized)
  {
#ifdef EMM
    CloseAllEMMHandles();
#endif

    close(VMFile.fd);
    unlink(VMFile.filename);
    VMInitialized = NO;
  } 
}


/* MemDeref
     main routine for dereferencing a VM handle.
*/
char *pascal MemDeref(h)
  HANDLE h;
{
  int  pid, offset;
  PAGE *p, *prevp;

  /* Separate the handle into the page id and the offset within that page */ 
  pid = (int) ((h >> 16) & 0x0000FFFF);
  offset = (int) (h & 0x0000FFFF);
  
  /* Search the linked list of pages for the page with id 'pid'. */ 
  for (prevp = p = PageList;  p && p->id != pid;  prevp = p, p = p->next)
    ;

  if (!p)
    return (HANDLE) NULL;
    
  /* If the page is not in conventional memory, swap it in. */
  if (!(p->flags & PAGE_IN_MEM))
    SwapinPage(p);

#ifdef EMM
  /* Even if we think that an EMM page is in conventional memory, it may    */
  /* not be cause another app may have swapped it out (ie - under Desqview).*/
  /* We will make sure that it's mapped in anyway (& redundantly, sometimes)*/
  if (p->flags & PAGE_IN_EMM)
    EMM_TouchMemPage(p);
#endif                        

  /* Update the LRU count and bring the page to the front of the pagelist */
  p->LRUcount = LRUclock++;
  if (p != PageList)
  {
    prevp->next = p->next;
    p->next = PageList;
    PageList = p;
  }

  /* Return the absolute address which the handle references. */
  return p->memaddr + offset;
}


void pascal MakePageDirty(h)
  HANDLE h;
{
  PAGE *p;
  if ((p = PageDeref(h)) != NULL)
    SET_PAGE_DIRTY(p);
}

PAGE *pascal PageDeref(h)
  HANDLE h;
{
  int  pid;
  PAGE *p;

  /* Separate the handle into the page id and the offset within that page */ 
  pid = (int) ((h >> 16) & 0x0000FFFF);
  
  /* Search the linked list of pages for the page with id 'pid'. */ 
  for (p = PageList;  p && p->id != pid;  p = p->next)
    ;
  return p;
}

void pascal VMPageLock(h)
  HANDLE h;
{
  PAGE *p;
  if ((p = PageDeref(h)) != NULL)
    p->flags |= NON_SWAPPABLE;
}

void pascal VMPageUnlock(h)
  HANDLE h;
{
  PAGE *p;
  if ((p = PageDeref(h)) != NULL)
    p->flags &= ~NON_SWAPPABLE;
}


/*
A page header is always in memory. Its text buffer could be in memory
or out on disk.

An alternative representation would be to have the page's text buffer
as part of the page header and to have the page header either in memory
or swapped to disk. A PageToDisk table would map pages to either a
memory address or a disk address.

ie  struct page
    {
      struct page *next;
      unsigned id;
      .......
      char buffer[1];
    }

    struct pageentry
    {
      char is_in_memory;
      union
      {
        long diskaddr;
        char far *memaddr;
      } uaddr;
    } PAGEENTRY;

    PAGEENTRY PageTable[MAXPAGES];
    PAGEENTRY *DiskSectorToPage[MAXPAGES];
*/


/*
  AllocPage()
  
  Try to malloc a page's text buffer
  If the malloc was not successful
    while there are pages in memory
      find the LRU page and write it to disk
      free the LRU page
      try the malloc again
      if this malloc succeeds, break
    if no pages in memory and malloc was unsuccessful return NULL
  Fill in the page structure
  Return Page.
*/

/* AllocPage
     Allocates a new page and links it to the page list.
*/
PAGE *AllocPage()
{
  PAGE *p;
  char *s;
  FREEINFO *f;
#if TC && COVICI
  int  i;
#endif
  
  /* Make sure that the VMM is ready. */
  if (!VMInitialized)
    VMInit();

#if TC && COVICI
  /* Search the pre-allocated page headers for one without an alloced buffer */
   for (i = 0;  i <= MAX_PAGES;  i++)
     if (page_array[i].memaddr == (char *) -1)   /* not allocated yet... */
     {
       p = &page_array[i];
       goto already_alloc;
     }
#endif

  /* Allocate the page structure from the heap */
  if ((p = (PAGE *) emalloc(sizeof(PAGE))) == NULL)
    return NULL;
    
  /* Allocate the page's text buffer from DOS or EMM */
already_alloc:
  if ((s = AllocPageText(p, VMPageSize)) == NULL)
    return NULL;

#ifdef NOTDEF
  if (VMDebug)
  {
    fprintf(DebugFp, "AllocPage() - page p [%08lx]  p->memaddr [%08lx]\n", p, s);
  }
#endif

  /* Fill the page structure. */ 
  p->memaddr       = s;
  p->flags        |= PAGE_IN_MEM;
  p->id            = ++TotalPages;
  p->LRUcount      = LRUclock++;
  p->pagesize      = VMPageSize;
  p->freebyte      = 0;
  p->bytesfree     = VMPageSize;
  p->maxcontigfree = VMPageSize;

  /*
     Set up the page's initial free node. 

        p                  memaddr
    ----------------     ---------------
    | freebyte | 0 |---> |nextfree |-1 |
    ----------------     ---------------
    | bytesfree|4K |     |bytesfree|4K |
    ----------------     ---------------
  */
  f = (FREEINFO *) s;
  f->bytesfree = VMPageSize;
  f->nextfree  = FREELIST_END;

  /* Link the page to the head of the pagelist. */ 
  p->next = PageList;
  PageList = p;

  return p;
}


/* AllocPageText
     Allocs a block of 'size' bytes to be used as the page's buffer.
*/
char *AllocPageText(page, size)
  PAGE     *page;
  unsigned size;
{
  PAGE *p;
  char *s;

#ifdef NOTDEF
  /* If we want to exercise the swapping algorithm, we can limit
     the maximum number of buffers which we can allocate from DOS.
  */ 
  int test_swap = (TotalBuffersInMemory >= MaxBuffersAllowed);
#endif

  /* Use DOSALLOC() to allocate the 4K page buffer */
  while ((s = mymalloc(size)) == NULL /* || test_swap */)
  {
#ifdef EMM
    /* Try to allocate a page from expanded memory. */ 
    if (EMM_allocmem(page) == 0)
    {
      s = page->memaddr;
      break;
    }
#endif

    /* Swap out the Least Recently Used page. Return the LRU page ptr. */
    if ((p = FindLRUPage()) == NULL)
    {
      err("VMM - FindLRUPage() can't find a page to swap"); 
      return NULL;
    }

    /* Use the swapped-out page's text buffer as the new buffer. */
    s = p->memaddr;
    SwapoutPage(p, NO);
    memset(s, 0, size);
#ifdef EMM
/*
    This routine doesn't work if FindLRUPage returns an EMM page. To make it
    work,
    1) take out the "!(p->flags & PAGE_IN_EMM)" clause in FindLRUPage().
    2) Change the 1st param of AllocPageText() to "PAGE **page" and call 
       AllocPageText() with "(&page, size)" instead of "(page, size)".
    3) add the following lines of code here :
    if (p->flags & PAGE_IN_EMM)
    {
      (*page)->EMMhandle = p->EMMhandle;  (inherit p's handle)
      (*page)->flags |= PAGE_IN_EMM;      (mark it as being in EMM)
      PagesInConvMemory[ (FP_SEG(s) >> 10) & 0x0003 ] = (*page);
                                          (put it in the conv mem array)
    }
*/
#endif
    break;

#ifdef NOTDEF
    if (test_swap)  break;
#endif
  }

  TotalBuffersInMemory++;
  return s;
}


/*
  ReadPage()
  This is called from MemDeref() when the referenced page is not in
  conventional memory.
  
  if the page is already in memory, then just return;
  
  seek to the disk address and read the proper number of bytes
  mark the page as being in memory

*/
ReadPage(p)
  PAGE *p;
{
  char *s;

#ifdef EMM
  if (p->flags & PAGE_IN_EMM)
  {
    /* The page is in EMM but not in conventional memory */
    EMM_SwapInPage(p);
    p->LRUcount = LRUclock++;
  }
  else
#endif

  if (p->flags & PAGE_ON_DISK)
  {
#ifdef NOTDEF
    if (VMDebug)
    {
      fprintf(DebugFp, "Swapping In -- ReadPage(%08lx)\n", p);
    }
#endif

    /* Obtain a text buffer which the swapped page will be read into. */
    if ((s = AllocPageText(p, p->pagesize)) == NULL)
      return -1;

    /* Seek to the proper place and read the page. */
    lseek(VMFile.fd, (long) (p->pagesize * p->diskaddr), 0);
    if (read(VMFile.fd, p->memaddr = s, p->pagesize) != p->pagesize)
    {
      err("FATAL ERROR! read() failed in ReadPage()");
      die(-1);
    }

    /* Say that the page is now in conventional memory as well as on disk. */
    p->flags |= PAGE_IN_MEM;
    p->LRUcount = LRUclock++;
  }

  return 0;
}


/*
  WritePage()
  
  if the page is on disk or 
      it's in memory and there is a copy out on disk and the page isn't dirty
    return
    
  find a free sector in the VM file
  seek to the free sector and write the page
  clear the dirty bit
  make an entry in the page/disk table and put the page in there
*/

WritePage(p)
  PAGE *p;
{
  unsigned sector;

  /* If the page is not in memory, then don't write it to disk */
  if (!(p->flags & PAGE_IN_MEM))
    return 0;
    
  /* The page has a disk sector allocated to it already */
  if ((p->flags & PAGE_ON_DISK) && !(p->flags & IS_DIRTY))
    return 0;    /* the in-mem copy is the same as the copy on disk */
  
  if ((sector = FindSlotFree()) == 0xFFFF)
  {
    err("VMM - No more slots free.");
    return -1;
  }

  /* See to the sector and dump the page text. */ 
  lseek(VMFile.fd, (long) (sector * (long) p->pagesize), 0);
  if (write(VMFile.fd, p->memaddr, p->pagesize) != p->pagesize)
  {
    err("FATAL ERROR! write() failed in WritePage()");
    die(-1);
  }
  
  VMFile.slottable[sector].page = p;
  p->diskaddr = (long) sector;
  p->flags |= PAGE_ON_DISK;
  p->flags &= ~IS_DIRTY;
  p->LRUcount = LRUclock++;
}


SwapOutAllPages()
{
  PAGE *p;
  for (p = PageList;  p;  p = p->next)
    SwapoutPage(p, YES);
}


/*
  This is called from AllocPageText() when there is no more DOS memory free
  and no more Expanded memory free to allocate a page.
*/
SwapoutPage(p, free_it)
  PAGE *p;
{
  WritePage(p);
  if (free_it)
  {
#ifdef EMM
    if (p->flags & PAGE_IN_EMM)
      FreeEMMPage(p);
    else
#endif
    if (p->flags & PAGE_IN_MEM)
      my_free(p->memaddr);
  }
  p->flags &= ~PAGE_IN_MEM;
}


SwapInAllPages()
{
  PAGE *p;
  for (p = PageList;  p;  p = p->next)
    SwapinPage(p);
}

SwapinPage(p)
  PAGE *p;
{
  ReadPage(p);
}


/* FindLRUPage 
     Finds the Least Recently Used page and returns a pointer to it.
*/
PAGE *FindLRUPage()
{
  PAGE *p;
  PAGE *retp = NULL;
  unsigned long minLRU = 0xFFFFFFFF;
  
  for (p = PageList;  p;  p = p->next)
  {
    if ((p->flags & PAGE_IN_MEM)  && 
        !(p->flags & PAGE_IN_EMM) &&
        !(p->flags & NON_SWAPPABLE) &&
         p->LRUcount <= minLRU)
    {
      retp = p;
      minLRU = p->LRUcount;
    }
  }
  
  return retp;
}


/* FindSlotFree
     returns the first unused entry in VMFile.slottable
*/
FindSlotFree()
{
  register int i;
  
  for (i = 0;  i < MaxPageSlots;  i++)
    if (VMFile.slottable[i].page == NULL)
      return i;
  return -1;
}


/*************************************************************************/
/*                                                                       */
/*               Routines to allocate mem from a page                    */
/*                                                                       */
/*************************************************************************/

/*
  MyAlloc(n)
  
  We want to allocate n bytes from the system.
  
  Make sure that n is less than VMPageSize.
  Make sure that n is a mutiple of 8.

  Find a page which has a contiguous block of n bytes free. Give preference
    to a page which is already in memory.
  If a page has n bytes free but not contiguous, then we will do
    compaction on the page.
  If there is still no page with n bytes free, then allocate a new page.
  
  At this point, we have a page 'p' with at least n bytes free.
  
  Decrease the bytes-free count of the page.
  Link the unallocated bytes onto the page's free list.
  Update the MaxContiguousFree count of the page.

  Return the Page/Offset value to the caller.
*/

HANDLE pascal MyAlloc(needed)
  unsigned needed;
{
  FREEINFO *f, *prevf, *newf;
  PAGE     *p, *FindNBytesFree();
  unsigned offset, bytes_needed, bytes_left;
  unsigned maxcontig, new_offset;
  HANDLE h;

  needed = (needed + sizeof(FREEINFO));
  if (needed <= 0 || needed > VMPageSize)
  {
    return (HANDLE) NULL;
  }

#ifdef NOTDEF
  if (VMDebug)
  {
    printf("MyAlloc(%d)\n", needed);
    getch();
  }
#endif

  /* Return a page that has at least 'needed' bytes free */
  if ((p = FindNContigBytesFree(needed)) == NULL)
  {
#ifdef NOTDEF
    if (VMDebug)
    {
      fprintf(DebugFp,
              "MyAlloc() - FindNBytes couldn't find %d bytes free\n", needed);
    }
#endif
error:
    err("VMM - MyAlloc returns NULL");
    return (HANDLE) NULL; 
  }

  /* Traverse the list of free chunks in the page and find the first    */
  /* chunk with 'needed' bytes free. 'F' will be the addr of the chunk. */
  maxcontig = 0;
  offset = p->freebyte;

  for (f = (FREEINFO *) (p->memaddr + p->freebyte);  f->bytesfree < needed;
                                  f = (FREEINFO *) (p->memaddr + offset))
  {
    prevf = f;          /* save ptr to previous chunk for linking */
    if ((offset = f->nextfree) == FREELIST_END)
      /* If we get here, then there is not 'needed' contiguous bytes free */
      goto error;
    maxcontig = umax(maxcontig, f->bytesfree);
  }
      
  /* Unlink and relink f (make sure there is enough room for the link) */
  bytes_left = f->bytesfree - needed;
  if (bytes_left <= sizeof(FREEINFO))  /* less than 4 bytes remaining? */
  {
    needed = f->bytesfree;  /* no room for the link - alloc the whole thing */
    bytes_left = 0;
  }

  /* If the chunk that we are allocating is smaller than the page's  */
  /* biggest free chunk, then there should be no change to the max.  */
  /* We set maxcontig equal to the page's maxcontig so that we won't */
  /* traverse the rest of the free chain below.                      */
  if (f->bytesfree < p->maxcontigfree)
    maxcontig = p->maxcontigfree;

  if (bytes_left == 0)
  { /* We allocate the entire chunk */
    if (offset == p->freebyte)          /* The chunk is the 1st free one  */
      p->freebyte = f->nextfree;        /*    so, relink the head pointer.*/
    else
      prevf->nextfree = f->nextfree;    /* Relink the previous chunk to next */
    new_offset = f->nextfree;
  }

  else /* if (bytes_left) */
  { /* There is some space left over in the chunk */
    if (offset == p->freebyte)
      p->freebyte = offset + needed;
    else
      prevf->nextfree = offset + needed;
    /* Create a new chunk from the remaining bytes */
    newf = (FREEINFO *) (p->memaddr + offset + needed);
    newf->nextfree = f->nextfree;
    newf->bytesfree = bytes_left;
    maxcontig = umax(maxcontig, newf->bytesfree);
    new_offset = offset + needed;
  }

  /* Now we traverse the rest of the freelist looking for a chunk */
  /* with more bytes free than maxcontig.                         */
  if (maxcontig < p->maxcontigfree && new_offset != FREELIST_END)
  {
    FREEINFO *f2;
    for (f2 = (FREEINFO *) (p->memaddr + new_offset);
         f2->bytesfree < p->maxcontigfree;
         f2 = (FREEINFO *) (p->memaddr + new_offset))
    if ((new_offset = f2->nextfree) == FREELIST_END)
      break;
    maxcontig = umax(maxcontig, f2->bytesfree);
  }

  p->bytesfree -= needed;    /* decrease # of free bytes in the page */
  p->maxcontigfree = maxcontig;
  f->bytesfree = needed;     /* set the length field in the returned chunk */
  
  /* Clear the allocated memory to zeroes */
  memset(p->memaddr + offset + sizeof(FREEINFO), '\0', needed-sizeof(FREEINFO));

  /* Return offset */
  h = (HANDLE) (((long) p->id) << 16) | (long) (offset + sizeof(FREEINFO));
#ifdef NOTDEF
  if (VMDebug)
  {
    fprintf(DebugFp, "MyAlloc() - returning %04ld\n", h);
    getch();
  }
#endif
  return h;
}


/* Return a pointer to a page with N bytes free */
PAGE *FindNContigBytesFree(needed)
  unsigned needed;      /* # of bytes needed */
{
  PAGE *diskpage = NULL;
  PAGE *emmpage = NULL;
  PAGE *p;
  
  /* Traverse the page list looking for a page with the needed */
  /* amount of bytes free in one contiguous chunk.             */
  for (p = PageList;  p;  p = p->next)
  {
    if (p->maxcontigfree >= needed)
    {
      if (p->flags & PAGE_IN_MEM)
      { /* If the page is in memory, then return it immediately */
        return p;
      }
#ifdef EMM
     else if (p->flags & PAGE_IN_EMM)
     {
       /* The page is in EM but not in conventional memory */
       if (!emmpage)  emmpage = p;
     }
#endif
      else if (p->flags & PAGE_ON_DISK)
      { /* If the page is on disk, then mark it as the candidate */
        if (!diskpage) diskpage = p;
      }
    }
  }
  
  /* At this point, we have no memory-based page with n contiguous bytes,
     and possibly a disk-based page with n contiguous bytes */

#ifdef EMM
  if (emmpage)
  {
    SwapinPage(emmpage);
    return emmpage;
  }
  else
#endif

  if (diskpage)
  {
#ifdef NOTDEF
    if (VMDebug)
    {
      fprintf(DebugFp, "FindNBytesFree(%d) - about to Swapin\n", needed);
      getch();
    }
#endif
    SwapinPage(diskpage);
    CompactifyPage(diskpage);
    return diskpage;
  }
  else
  {
    /* No disk page had the needed bytes!!! Try to allocate a new page! */
    return AllocPage();
  }
}


CompactifyPage(p)
  PAGE *p;
{
}


int pascal MyFree(h)
  HANDLE h;
{
  char *s;
  int  pid;
  PAGE *pg;
  FREEINFO *f, *hFree, *prevf;
  unsigned fOffset, hOffset, prevfOffset;

  /* Swap the page in if necessary */
  if ((s = MemDeref(h)) == NULL)
    return;

  pid = (int) ((h >> 16) & 0x0000FFFF);
  hOffset = (int) (h & 0x0000FFFF);
  hOffset -= sizeof(FREEINFO);
  for (pg = PageList;  pg && pg->id != pid;  pg = pg->next)  ;
  SET_PAGE_DIRTY(pg);

#define NEWFREE

#ifdef OLDFREE
  f = FREEPRT(pg, hOffset);
  f->nextfree  = pg->freebyte;
  pg->freebyte  = hOffset;
  pg->maxcontigfree = umax(f->bytesfree, pg->maxcontigfree);
  pg->bytesfree += f->bytesfree;
#endif /* OLDFREE */

#ifdef NEWFREE

  hFree = FREEPTR(pg, hOffset);

  pg->bytesfree += hFree->bytesfree;

  /* See if we have an empty free list */
  if (pg->freebyte >= pg->pagesize)
  {
    /*
         pg          h
       freebyte---->nextfree--->X
    */
    pg->freebyte = hOffset;
    pg->maxcontigfree = hFree->bytesfree;
    hFree->nextfree = FREELIST_END;
    return;
  }
  
  /* Traverse free chain until we get a free chunk whose address */
  /*  is larger than the address of the chunk about to be freed. */
  for (f = FREEPTR(pg, (fOffset = pg->freebyte));
       hOffset > fOffset && f->nextfree != FREELIST_END;
       prevfOffset=fOffset, prevf=f, f = FREEPTR(pg, (fOffset = f->nextfree)))
    ;
    
  /* See if we should insert the new chunk after the tail */
  /*
       100         200
        f           h
     nextfree--->nextfree--->X

  */
  if (hOffset > fOffset)        /* we got here cause we hit the end */
  {
    /* Try to combine chunks f and h */
    if (fOffset + f->bytesfree == hOffset)
    {
      f->bytesfree += hFree->bytesfree;
      /* We should examine the block after f for coalescing */
    }
    else        /* Can't combine */
    {
      hFree->nextfree = FREELIST_END;
      f->nextfree = hOffset;
      /* We should examine the block after h for coalescing */
set_f_to_h:
      f = hFree;
      fOffset = hOffset;
      pg->maxcontigfree = umax(pg->maxcontigfree, hFree->bytesfree);
    }
  }
  
  /* See if we should insert before the first free chunk */
  else if (pg->freebyte == fOffset)
  {
    /*
         pg->freebyte = 300

         200     300
          h------>f
    */
    
    hFree->nextfree = fOffset;
    pg->freebyte = hOffset;
    /* We should examine the block after h for coalescing */
    goto set_f_to_h;
  }
  
  /* We must be inserting between two existing free chunks */
  else
  {
    /*
       100         200        300
      prevf         h          f
     nextfree--->nextfree--->nextfree--->
    */
    /* See if we can coalesce prevf and h */
    if (prevfOffset + prevf->bytesfree == hOffset)
    {
      prevf->bytesfree += hFree->bytesfree;
      /* We should examine the block after prevf for coalescing */
      f = prevf;
      fOffset = prevfOffset;
      pg->maxcontigfree = umax(pg->maxcontigfree, prevf->bytesfree);
    }
    else
    {
      hFree->nextfree = prevf->nextfree;
      prevf->nextfree = hOffset;
      /* We should examine the block after h for coalescing */
      goto set_f_to_h;
    }
  }
  
  /* We want to examine the block after chunk f to see if we can coalesce */
  if (f->nextfree != FREELIST_END  &&  fOffset + f->bytesfree == f->nextfree)
  {
    hFree = FREEPTR(pg, f->nextfree);
    f->nextfree = hFree->nextfree;
    f->bytesfree += hFree->bytesfree;
    pg->maxcontigfree = umax(pg->maxcontigfree, f->bytesfree);
  }

#endif /* NEWFREE */

}

#if (DOS || OS2)
#include <dos.h>

#ifdef TC
#include <alloc.h>
#endif


char *mymalloc(size)
  unsigned int size;
{
  char *s;
  unsigned seg;
  unsigned paras;
  
  /* We know that we have no DOS memory left */
  if (Err_OutOfDOSMemory)
    return NULL;

  paras = (size + 15) >> 4;

#ifdef TC
/*if (allocmem(paras,&seg) != -1)*/
  if ((s = malloc(size)) == NULL)
#else 
  if (_dos_allocmem(paras, &seg) != 0)
#endif
  {
    Err_OutOfDOSMemory = YES;
    return NULL;
  }

#ifdef TC
  memset(s, 0, size);
#else
  FP_SEG(s) = seg;
  FP_OFF(s) = 0;
  memset(s, 0, paras << 4);
#endif
  return s;
}

my_free(s)
  char *s;
{
#ifdef EMM
#endif
#ifdef TC
  free(s);
/*freemem(FP_SEG(s));*/
#else 
  _dos_freemem(FP_SEG(s));
#endif
  Err_OutOfDOSMemory = NO;
}
#else
#ifdef UNIX
char *mymalloc(size)
  unsigned int size;
{
    return(calloc(size, 1));
}
my_free(s)
  char *s;
{
    free(s);
}
#endif
#endif


SetVMPageSize(kbytes)
{
  VMPageSize = (unsigned) kbytes * 1024;
}


/***************************************************************************/
/*                                                                         */
/*                    EMS SUPPORT ROUTINES FOR THE VMM                     */
/*                                                                         */
/***************************************************************************/

#ifdef EMM

PAGE *PagesInConvMemory[4] = { NULL, NULL, NULL, NULL };
unsigned EMM_ConventionalSeg;
char EMMIsInstalled = NO;

EMM_init()
{
  if (EMM_Installed() == 0 && EMM_GetStatus() == 0)
  {
    EMMIsInstalled = YES;
    EMM_GetPageFrameAddr(&EMM_ConventionalSeg);
    SetVMPageSize(16);
  }
}

/* We use EMM_allocmem if _dos_allocmem() fails to allocate a page */
EMM_allocmem(PAGE *p)
{
  unsigned handle;
  int      status;

  if (!EMMIsInstalled)
    return -1;

  if ((status = EMM_AllocatePages(1, &p->EMMhandle)) != 0)
    return status;
    
  EMM_SwapInPage(p);
  memset(p->memaddr, 0, VMPageSize);
  return 0;
}

EMM_TouchMemPage(p)
  PAGE *p;
{
  register int  i;

  if (!EMMIsInstalled)
    return -1;

  for (i = 0;  i < 4;  i++)
    if (PagesInConvMemory[i] == p)
    {
      EMM_MapPage(p->EMMhandle, 0, i);
      return 0;
    }
}

EMM_SwapInPage(inpage)
  PAGE *inpage;
{
  /* This is called from ReadPage() when we want to dereference a page
     which is in Expanded memory but not in conventional memory yet.
     We must find the LRU page out of the 4 pages which are in conventional
     memory and map page p into that 16K slot.
  */
  PAGE *outpage;
  int  iOut;

  if (!EMMIsInstalled)
    return -1;

  iOut = FindEMMLruPage();
  outpage = PagesInConvMemory[iOut];
  if (outpage)
    outpage->flags &= ~PAGE_IN_MEM;

  EMM_MapPage(inpage->EMMhandle, 0, iOut);
  inpage->flags |= (PAGE_IN_MEM | PAGE_IN_EMM);
  PagesInConvMemory[iOut] = inpage;
#ifdef TC
  inpage->memaddr = MK_FP(EMM_ConventionalSeg + (iOut << 10), 0);
#else
  FP_SEG(inpage->memaddr) = EMM_ConventionalSeg + (iOut << 10);
  FP_OFF(inpage->memaddr) = 0;
#endif
  return 0;
}

FindEMMLruPage()
{
  int  i;
  PAGE *p;
  int reti = -1;
  unsigned long minLRU = 0xFFFFFFFF;

  if (!EMMIsInstalled)
    return -1;

  for (i = 0;  i < 4;  i++)
    if ((p = PagesInConvMemory[i]))
    {
      if (p->LRUcount < minLRU)
      {
        reti = i;
        minLRU = p->LRUcount;
      }
    }
    else
      return i; /* we have a free slot! */

  return reti;
}

FreeEMMPage(p)
  PAGE *p;
{
  register int  i;

  if (!EMMIsInstalled)
    return -1;

  EMM_FreePages(p->EMMhandle);
  p->flags &= ~PAGE_IN_EMM;

  /*
    NULL out the entry in PagesInConvMemory[]
  */
  for (i = 0;  i < 4 && PagesInConvMemory[i] != p;  i++)
    ;
  if (i < 4)
    PagesInConvMemory[i] = NULL;

  return 0;
}

CloseAllEMMHandles()
{
  PAGE *p;

  if (!EMMIsInstalled)
    return;
    
  for (p = PageList;  p;  p = p->next)
    if (p->flags & PAGE_IN_EMM)
      EMM_FreePages(p->EMMhandle);
}

#endif /* EMM */


/***************************************************************************/
/*                                                                         */
/*                    DEBUGGING ROUTINES FOR THE VMM                       */
/*                                                                         */
/***************************************************************************/

pascal DisplayPagelistInfo()
{
  PAGE *p;
  int  i;
  
  for (i = 0, p = PageList;  p && i <= TotalPages;  p = p->next, i++)
    DisplayPageInfo(p);
}

DisplayPageInfo(p)
  PAGE *p;
{
#ifdef DEBUG
  FREEINFO *f;
  unsigned offset;

  fprintf(DebugFp, "PAGE #%d [%p]\n", p->id, p);
  fprintf(DebugFp, "--------------------------\n");
  fprintf(DebugFp, "  mem           [%p]\n",    p->memaddr);
  fprintf(DebugFp, "  disk          [%08lx]\n", p->diskaddr);
#ifdef EMM
  fprintf(DebugFp, "  EMMhandle     [%d]\n",    p->EMMhandle);
#endif
  fprintf(DebugFp, "  freebyte      [%u]\n",    p->freebyte);
  fprintf(DebugFp, "  bytesfree     [%u]\n",    p->bytesfree);
  fprintf(DebugFp, "  maxcontig     [%u]\n",    p->maxcontigfree);
  fprintf(DebugFp, "  flags         [%x]\n",    p->flags);
  fprintf(DebugFp, "  FREE LIST\n");

  if (p->flags & PAGE_IN_MEM)
  {
    char *start, *end;
    start = p->memaddr;  end = start + VMPageSize;

    for (f = FREEPTR(p, (offset=p->freebyte));  offset != FREELIST_END;
          offset = f->nextfree, f = FREEPTR(p, offset))
    {
      if (((char *) f) < start || ((char *) f) >= end || offset >= VMPageSize)
      {
        fprintf(DebugFp, "ERROR!!! Bad condition in this page's free list\n");
        return NO;
      }
      fprintf(DebugFp, "\toffset [%u]   size [%u]   next [%u]\n",
                                  offset, f->bytesfree, f->nextfree);
    }
  }

  fprintf(DebugFp, "\n");
#endif
}

/*
  VMCheckIntegrity()
    returns NO if the VMM is corrupted
*/
VMCheckIntegrity()
{
#ifdef DEBUG
  int  i, j;
  PAGE *p;
  FREEINFO *f;
  unsigned offset;

  for (p = PageList, i = 0;  p && i <= TotalPages;  p = p->next, i++)
  {
    if (p->flags & PAGE_IN_MEM)
    {
      char *start, *end;
      start = p->memaddr;  end = start + VMPageSize;
 
      for (f = FREEPTR(p, (offset=p->freebyte));  offset != FREELIST_END;
            offset = f->nextfree, f = FREEPTR(p, offset))
      {
        if (((char *) f) < start || ((char *) f) >= end || offset >= VMPageSize)
          return NO;
      }
    }
  }

  return (p) ? NO : YES;
#endif
}


#ifdef DEBUG
VMDumpLineInfo(line)
  HANDLE line;
{
  int  pid, offset;
  PAGE *p, *prevp;

  /* Separate the handle into the page id and the offset within that page */ 
  pid = (int) ((line >> 16) & 0x0000FFFF);
  offset = (int) (line & 0x0000FFFF);
  
  fprintf(DebugFp, "-----------------------------------------\n");
  fprintf(DebugFp, "DUMPING LINE INFO for line\n");
  fprintf(DebugFp, "Handle [%08lx]\n", line);

  /* Search the linked list of pages for the page with id 'pid'. */ 
  for (prevp = p = PageList;  p && p->id != pid;  prevp = p, p = p->next)
    ;

  if (p)
    DisplayPageInfo(p);
  fprintf(DebugFp, "-----------------------------------------\n");
}
#endif

