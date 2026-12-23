/*************************************************************************/
/* DISPDRV.C  -  implements display drivers for the ME editor.           */
/*   This is used when the user specified the -v<drviver> option on the  */
/* command line.                                                         */
/*                                                                       */
/* (C) Copyright  1986   Marc Adler    All Rights Reserved               */
/*************************************************************************/

#include <stdio.h>
#include <fcntl.h>
#include "defs.h"

/*
  Display driver info. This is really the header that must be found in
  the driver file.
*/
typedef struct dispdrvinfo
{
  unsigned magic;	  /* must be "EM" */
#define DRVMAGIC 0x454D  /* EM */
  unsigned height;  /* # of rows in the new mode */
  unsigned width;   /* # of cols inthe new mode  */
  unsigned EnableCodeLength;	/* # of bytes of code following for enabling */
  /* The code for enabling the alternate video mode follows. The code should
     be EnableCodeLength bytes long. Following that should be the code to
     turn the alternate display mode off.
  */
  char     EnableCode[1];
} DISPDRV_INFO;


char bDriverLoaded = NO;
DISPDRV_INFO *CurrDispDrv = NULL;


DispDrvLoad(drvname)
  char *drvname;
{
  MY_FILE *f;
  int     fd;
  unsigned magic;
  long    flength, filelength();
  DISPDRV_INFO *drv;

#ifdef DOS
  /*
     See if the driver is anywhere in our ME or DOS path.
  */
  if ((f = sysfile_open(drvname, O_RDONLY | O_BINARY)) == NULL)
    return NO;
  fd = f->_file;

  /*
     Check the signature to insure it's really a driver.
  */
  read(fd, &magic, sizeof(magic));
  if (magic != DRVMAGIC)
  {
error:
    my_close(f);
    return NO;
  }

  /*
     Allocate memory to hold the driver, then read the entire driver.
  */
  flength = filelength(fd);
  if ((drv = (DISPDRV_INFO *) emalloc((unsigned int) flength)) == NULL)
    goto error;
  lseek(fd, 0L, 0);
  read(fd, (char *) drv, (unsigned int) flength);

  SetAltScreen(drv->height, drv->width);

  my_close(f);
  CurrDispDrv = drv;
  return bDriverLoaded = YES;
#endif /* DOS */
}


DispDrvUnload()
{
#ifdef DOS
  if (bDriverLoaded)
  {
    DispDrvDisable();
    free((char *) CurrDispDrv);
    bDriverLoaded = NO;
    return YES;
  }
#endif /* DOS */

  return NO;
}


DispDrvEnable()
{
#ifdef DOS

  DISPDRV_INFO *drv;
  char *pfEnable;

  if (bDriverLoaded)
  {
    drv = CurrDispDrv;
    /*
       Enable the alternate display mode.
    */
    (* ( (void (*)()) drv->EnableCode )) ();

    /*
      Make sure ME knows about the new dimensions.
    */
    screen.length = drv->height-1;
    screen.width = drv->width;
    gen_rowtable(drv->height, drv->width);

    return YES;
  }

#endif /* DOS */

  return NO;
}


DispDrvDisable()
{
#ifdef DOS

  DISPDRV_INFO *drv;
  char *pfEnable;

  if (bDriverLoaded)
  {
    /*
      Call the routine which disables the alternate display mode.
    */
    drv = CurrDispDrv;
    pfEnable = (char *) drv->EnableCode;
    (* ( (void (*)()) (pfEnable + drv->EnableCodeLength))) ();

    screen.width = 80;
    screen.length= 24;
    gen_rowtable(drv->height, drv->width);

    return YES;
  }

#endif /* DOS */

  return NO;
}
