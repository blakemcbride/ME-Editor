#define UFARFUNC   unsigned far pascal

#define ERROR_MOUSE_NO_DEVICE	385

#define EVENT_MOUSEMOVE	    0x0200	
#define EVENT_LBUTTONDOWN   0x0201
#define EVENT_LBUTTONUP	    0x0202
#define EVENT_LBUTTONDBLCLK 0x0203
#define EVENT_RBUTTONDOWN   0x0204
#define EVENT_RBUTTONUP	    0x0205
#define EVENT_RBUTTONDBLCLK 0x0206
#define EVENT_MBUTTONDOWN   0x0207
#define EVENT_MBUTTONUP	    0x0208
#define EVENT_MBUTTONDBLCLK 0x0209

#define MOVE_WITH_NO_BUTTONS    0x01
#define MOVE_WITH_BUTTON1       0x02
#define BUTTON1_DOWN            0x04
#define MOVE_WITH_BUTTON2       0x08
#define BUTTON2_DOWN            0x10
#define MOVE_WITH_BUTTON3       0x20
#define BUTTON3_DOWN            0x40


struct EventInfo
{
  unsigned Mask;
  unsigned long Time;
  unsigned Row;
  unsigned Col;
};

struct PtrLoc
{
  unsigned RowPos;
  unsigned ColPos;
};

struct QueInfo
{
  unsigned Events;
  unsigned QSize;
};


typedef struct mouseparams
{
  int m1,m2,m3,m4;
} MOUSEPARAMS;

extern  void MOUSECALL(struct mouseparams *p);
extern  int MOUSE_Init(void);
extern  void MOUSE_ShowCursor(void);
extern  void MOUSE_HideCursor(void);
extern  void MOUSE_GetStatus(int *button,int *curx,int *cury);
extern  void MOUSE_SetPos(int x,int y);
extern  void MOUSE_GetPress(int btn,int *bnow,int *bcount,int *x,int *y);
extern  void MOUSE_SetHBounds(int l,int r);
extern  void MOUSE_SetVBounds(int t,int b);
extern  void MOUSE_SetGraphicsCursor(int hspot,int vspot,void far *cmask);
extern  void MOUSE_SetSpeed(int x,int y);
extern  void MOUSE_GetRelease(int btn,int *bnow,int *bcount,int *x,int *y);
extern  void MOUSE_SetCursorMode(int cursor,int scrnmask,int cursmask);
extern  void MOUSE_SetThreshold(int x);
extern  void MOUSE_SetSubroutine(int mask,void (cdecl far *func)());
extern  void MOUSE_GetMotion(int *x,int *y);
extern  void MOUSE_LightPen(int sw);
extern  void MOUSE_ConditionalOff(int x1,int y1,int x2,int y2);

extern  unsigned int pascal far MouOpen(char far *name,unsigned int far *handle);
extern  unsigned int pascal far MouReadEventQue(struct EventInfo far *event,unsigned int far *pfWait,unsigned int handle);
extern  unsigned int pascal far MouSetDevStatus(unsigned int far *status,unsigned int handle);
extern  unsigned int pascal far MouGetNumQueEl(struct QueInfo far *info,unsigned int handle);
extern  unsigned int pascal far MouSetPtrPos(struct PtrLoc far *loc,unsigned int handle);

