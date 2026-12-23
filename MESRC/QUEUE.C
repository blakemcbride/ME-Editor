#include <stdio.h>
#include <memory.h>

#pragma intrinsic(memcpy)

typedef unsigned char BYTE;
typedef unsigned int  WORD;
typedef char *        HANDLE;
#define MEM_ALLOC(n)  emalloc((n))
#define MEM_DEREF(s)  (s)

typedef struct _queue
{
  char *qdata;
  int  qhead,
       qtail;
  int  maxelements;
  int  nelements;
  int  element_width;
  WORD flags;
#define QUEUE_REALLOC  0x0002
} QUEUE;

QUEUE *QueueAlloc();
int   QueueAddData();
BYTE *QueueGetData();
BYTE *QueuePeekData();


QUEUE *QueueAlloc(elsize, maxelements, flags)
  int  elsize;
  int  maxelements;
  WORD flags;
{
  extern BYTE *pascal emalloc();
  QUEUE *q;
  
  if ((q = (QUEUE *) emalloc(sizeof(QUEUE))) == NULL)
    return NULL;

  q->maxelements   = maxelements;
  q->element_width = elsize;
  q->nelements     = 0;
  q->flags         = flags;
  q->qhead = q->qtail = 0;
  q->qdata = MEM_ALLOC(maxelements * elsize);
  return q;
}

QueueFree(queue)
  QUEUE *queue;
{
  free(queue->qdata);
  free(queue);
}

int  QueueAddData(queue, data, nelements)
  QUEUE *queue;
  BYTE  *data;
  int   nelements;
{
  BYTE  *pBuf = MEM_DEREF(queue->qdata);
  int   oldhead = queue->qhead;
  int   width   = queue->element_width;

  while (nelements-- > 0)
  {
    memcpy(&pBuf[queue->qhead * width], data, width);
    if (queue->nelements < queue->maxelements)
      queue->nelements++;
    queue->qhead = (queue->qhead + 1) % queue->maxelements;
    data += width;
  }

  return oldhead;
}

#ifdef NOTDEF

/* This function is how a real queue should operate */

BYTE *QueueGetData(queue, pBuf, numelements)
  QUEUE *queue;
  BYTE  *pBuf;
  int   numelements;
{
  BYTE *s;
  BYTE *orig_buf = pBuf;

  while (numelements-- > 0)
  {
    s = QueuePeekData(queue, queue->qtail);
    memcpy(pBuf, s, queue->element_width);
    pBuf += queue->element_width;
    queue->qtail = (queue->qtail + 1) % queue->maxelements;
  }

  return orig_buf;
}

#else

/* This is how the undo stack operates */
BYTE *QueueGetData(queue, pBuf, numelements, start)
  QUEUE *queue;
  BYTE  *pBuf;
  int   numelements;
  int   start;
{
  BYTE *s;
  BYTE *orig_buf = pBuf;
  int  orig_start = start;

  while (numelements-- > 0)
  {
    s = QueuePeekData(queue, start);
    memcpy(pBuf, s, queue->element_width);
    pBuf += queue->element_width;
    start = (start + 1) % queue->maxelements;
  }

  queue->qhead = orig_start;
  return orig_buf;
}

#endif

BYTE *QueuePeekData(queue, i)
  QUEUE *queue;
{
  BYTE *s = &queue->qdata[i * queue->element_width];
  return s;
}
