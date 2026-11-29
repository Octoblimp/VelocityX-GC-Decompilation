/* MSL C: wide-character to multibyte (UTF-8) conversion (mbstring.c in the original library). */

#include "common.h"

short strncpy(char *dst, const char *src, u32 n);
static s32 unicode_to_UTF8(char *dst, u16 ch);

/* Lead-byte marker for a 1-, 2- or 3-byte UTF-8 sequence (index = length). */
const char UTF8_FirstByteMark[4] = { 0x00, 0x00, 0xC0, 0xE0 };

#pragma use_lmw_stmw on
/* Converts a UTF-16 string to UTF-8 in dst, writing at most n bytes; returns bytes written. */
u32 wcstombs(char *dst, u16 *src, u32 n)
{
  int charLen;
  unsigned int written = 0;
  char encoded[8];
  u16 *cur;
  if ((dst == NULL) || (src == NULL))
  {
    return 0;
  }
  cur = src;
  while (written <= n)
  {
    if ((*cur) == 0)
    {
      dst[written] = 0;
      break;
    }
    else
    {
      charLen = unicode_to_UTF8(encoded, *(cur++));
      if ((written + charLen) <= n)
      {
        strncpy(dst + written, encoded, charLen);
        written += charLen;
      }
      else
      {
        break;
      }
    }
  }

  return written;
}
/* Encodes a UTF-16 code unit as UTF-8 into dst; returns the byte count (0 if dst is NULL). */
static s32 unicode_to_UTF8(char *dst, u16 ch) {
    char firstByteMark[4];
    s32 numBytes;
    char *p;
    *(s32 *)firstByteMark = *(s32 *)UTF8_FirstByteMark;
    if (dst == NULL) {
        return 0;
    }
    if (ch < 0x80) {
        numBytes = 1;
    } else if (ch < 0x800) {
        numBytes = 2;
    } else {
        numBytes = 3;
    }
    p = dst + numBytes;
    switch (numBytes) {
    case 3:
        *--p = (ch & 0x3F) | 0x80;
        ch = (ch >> 6) & 0x3FF;
    case 2:
        *--p = (ch & 0x3F) | 0x80;
        ch = (ch >> 6) & 0x3FF;
    case 1:
        *--p = ch | firstByteMark[numBytes];
        break;
    }
    return numBytes;
}
