/* Define the vm library we want to use */
/* #define HX */
#define MARCS_VM
/* #define BLAKES_VM */

#ifdef BLAKES_VM
#endif /* BLAKES_VM */

#ifdef MARCS_VM
#include "vm.h"

#define MEM_DEREF(ptr, handle)          ptr = MemDeref(handle)
#define MEM_DEREF_LINE(ptr, handle)     ptr = (LINE *) MemDeref(handle)
#define MEM_ALLOC(size)                 MyAlloc(size)
#define MEM_FREE(h)                     MyFree(h)
#define MEM_INIT()                      VMInit()
#define MEM_TERMINATE()                 VMTerminate()
#define MEM_LOCK(handle)                VMPageLock(handle)
#define MEM_UNLOCK(handle)              VMPageUnlock(handle)
#endif /* MARCS_VM */

#ifdef HX
#include "hx.h"

#define MEM_DEREF(ptr, handle)          ptr = (char *) hxderef(handle, 0)
#define MEM_DEREF_LINE(ptr, handle)     ptr = (LINE *) hxderef(handle, 0)
#define MEM_ALLOC(size)                 hxalloc(size)
#define MEM_FREE(h)                     hxfree(h)
#define MEM_INIT()                      
#define MEM_TERMINATE()                 hxterm()

typedef void far *HANDLE;
#endif /* HX */
