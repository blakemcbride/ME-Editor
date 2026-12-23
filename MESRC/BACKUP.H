#define HOLD_OFF_BACKUPS  Suspend_Backups();
#define RESTORE_BACKUPS   Continue_Backups();

#define HOLD 1
#define RELEASE 0


// extern PULONG PDblWrtSusSem;     /* Double buffer write coordination sem. */


extern void InitAsynBkupThd(PTID);
extern void Suspend_Backups(void);
extern void Continue_Backups(void);
extern USHORT ValidateBkupBufrSz (USHORT);
extern void SyncAsynchWrt(BUFINFO *, unsigned char);

typedef struct           /* Struct definition holding Async backup state */
{
    int       modified;
    long      timesbked;
    LINENUMBER curline;
    PCHAR     stackptr;
    char      active,
              bkup_in_progress;  /* backup writing indicator flag */
    SEL       BufSel[2];
    TID       threadID;
    BUFINFO  *BfrWrting;     /* Pointer of buffer currently being backed */
    LINENUMBER lincnt;        /* current line of buffer in transition */
} ASYBST, *pASYBST;

extern char AsyBkIntvl;            /* Time between asynchronous backups */
extern unsigned int Ask4BufrSz;    /* Requested asynchronous buffer size */
