/**********************************************************************/
/* TELLMEM.C - tells the user how much memory is left in the system   */
/*                                                                    */
/* Copyright (C) 1986   Marc Adler    All Rights Reserved             */
/**********************************************************************/

#include <stdio.h>
#include "defs.h"

pascal print_mem()
{
  char buf[64];

  sprintf(buf, "Free memory is about %l bytes", how_much_mem());
  err(buf);
}

