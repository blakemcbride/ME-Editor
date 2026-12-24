#include "ctype.h"

/* Macros call these with any number. A parameter of type char would rely on */
/*   the caller to cut it down to a byte, which not all compilers do.        */

f_tolower(int c)
{
	return tolower(c & 0xFF);
}
f_toupper(int c)
{
	return toupper(c & 0xFF);
}
f_isalnum(int c)
{
  return isalnum(c & 0xFF);
}
f_isalpha(int c)
{
  return isalpha(c & 0xFF);
}
f_isascii(int c)
{
  return isascii(c & 0xFF);
}
f_iscntrl(int c)
{
  return iscntrl(c & 0xFF);
}
f_isdigit(int c)
{
  return isdigit(c & 0xFF);
}
f_isgraph(int c)
{
  return isgraph(c & 0xFF);
}
f_islower(int c)
{
  return islower(c & 0xFF);
}
f_isprint(int c)
{
  return isprint(c & 0xFF);
}
f_ispunct(int c)
{
  return ispunct(c & 0xFF);
}
f_isspace(int c)
{
  return isspace(c & 0xFF);
}
f_isupper(int c)
{
  return isupper(c & 0xFF);
}
f_isxdigit(int c)
{
  return isxdigit(c & 0xFF);
}

