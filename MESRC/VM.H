#define NO              0
#define YES             1

#define MAXSLOTS        1024
#define PAGESIZE        4096
#define EMM_PAGESIZE    16384
#define MAXPATHLEN      65

extern unsigned VMPageSize;
extern unsigned MaxPageSlots;

typedef unsigned PAGEID;
typedef unsigned long HANDLE;

/* uncomment this to use EMM
#define EMM
*/

/*
  Expanded Memory thoughts :
  
  A physical EMM page is 16K, however an ME page is usually 4K. If an
  ME page is in EMM, we need to keep track of the following :
    1) The EMM handle corresponding to the ME page. (int EMM_handle)
    2) The EMM logical page within the EMM handle. Since we always allocate
       1 page per EMM handle, this value will always be 0.
    3) The location of the EMM page in conventional memory. (char far *memaddr)
    4) The location of the ME page within the EMM page. Usually, we can
       fit 4 ME pages inside an EMM page.
       
  A better thing to do would be to increase the ME page size to 16K iff we
  detect that an EMM is installed. This will get rid of item 4 above.

  Since we can only fit 4 EMM pages in the 64K of conventional memory
  which EMM uses, we must implement an LRU scheme to swap EMM pages out.
*/


typedef struct page
{
  struct page *next;            /* chain to next free page in list */

#ifdef NOTDEF
  union
  {
#endif
    char far *memaddr;
    unsigned long diskaddr;
#ifdef EMM
    unsigned EMMhandle;         /* high byte is EMM handle, lo byte is page # */
#endif
#ifdef NOTDEF
  } uaddr;
#endif

  PAGEID   id;                  /* page identifier */
  unsigned long LRUcount;       /* least-recently-used count      */
  unsigned pagesize;            /* how many bytes is this page    */
  unsigned freebyte;            /* index of 1st free byte in page */
  unsigned bytesfree;           /* # of bytes free in this page   */
  unsigned maxcontigfree;       /* max # of contiguous free bytes */

  unsigned flags;
#define PAGE_IN_MEM     0x0001
#define PAGE_ON_DISK    0x0002
#define IS_DIRTY        0x0004
#define SET_PAGE_DIRTY(p)		((p)->flags |= IS_DIRTY)
#define NON_SWAPPABLE   0x0008
#define PAGE_IN_EMM     0x0010
} PAGE;


typedef struct disktable
{
#define SECTOR_FREE ((PAGE *) NULL)
  PAGE     *page;
} PAGE_DISK_ENTRY;


typedef struct freeinfo
{
  unsigned nextfree;        /* offset of next free entry (0xFFFF at end) */
#define FREELIST_END  0xFFFF
  unsigned bytesfree;       /* # of bytes in this chunk */
} FREEINFO;


typedef struct vmfile
{
  char filename[MAXPATHLEN];    /* name of the VM file */
  int  fd;                      /* file handle to the VM file */
  PAGE_DISK_ENTRY slottable[MAXSLOTS];
} VMFILE;

#define ARE_HANDLES_ON_SAME_PAGE(h1, h2) (((h1)&0xFFFF0000)==((h2)&0xFFFF0000))



extern char VMDebug;
extern unsigned TotalPages;
extern char VMInitialized;
extern PAGE *PageList;
extern VMFILE VMFile;
extern int  MaxBuffersAllowed;

/*global*/  int VMInit(void);
/*global*/  int VMTerminate(void);
/*global*/  char *AllocPageText(struct page *, unsigned int );
/*global*/  struct page *AllocPage(void);
/*global*/  int ReadPage(struct page *);
/*global*/  int WritePage(struct page *);
/*global*/  int SwapoutPage(struct page *,int );
/*global*/  int SwapinPage(struct page *);
/*global*/  struct page *FindLRUPage(void);
/*global*/  int FindSlotFree(void);
/*global*/  struct page *FindNBytesFree(unsigned int );
/*global*/  struct page *FindNContigBytesFree(unsigned int );
/*global*/  int CompactifyPage(struct page *);

/*global*/  HANDLE pascal MyAlloc(unsigned int );
/*global*/  char *pascal MemDeref(HANDLE);
/*global*/  PAGE *pascal PageDeref(HANDLE);
/*global*/  void pascal VMPageUnlock(HANDLE h);
/*global*/  void pascal VMPageLock(HANDLE h);
/*global*/  void pascal MakePageDirty(HANDLE h);
/*global*/  int pascal MyFree(HANDLE h);

