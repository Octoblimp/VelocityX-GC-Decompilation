/* MSL C: the str* functions (string.c in the original library). */

#include "common.h"

/* Returns a pointer to the first occurrence of needle in haystack, or NULL. */
char *strstr(const char *haystack, const char *needle) {
    const u8 *hay = (const u8 *)haystack - 1;
    const u8 *ndl = (const u8 *)needle;
    u32 hayChar, firstChar;

    if (ndl == NULL) {
        return (char *)haystack;
    }
    if ((firstChar = *ndl) == 0) {
        return (char *)haystack;
    }
    while ((hayChar = *++hay) != 0) {
        if (hayChar == firstChar) {
            u32 x, y;
            const u8 *q = hay - 1;
            const u8 *r = ndl - 1;
            do {
                x = *++q;
                y = *++r;
                if (x != y) {
                    break;
                }
            } while (x != 0);
            if (y == 0) {
                return (char *)hay;
            }
        }
    }
    return NULL;
}
/* C library: returns a pointer to the last occurrence of `c` in `s` (or the terminator if c is 0), else NULL. */
char *strrchr(const char *s, int c) {
    const u8 *p = (const u8 *)s - 1;
    u32 target = (u8)c;
    char *last = NULL;
    u32 cur = c;

    while ((cur = *++p) != 0) {
        if (cur == target) {
            last = (char *)p;
        }
    }
    if (last != NULL) {
        return last;
    }
    if (target != 0) {
        return NULL;
    }
    return (char *)p;
}

/* Returns a pointer to the first occurrence of character c in str (the terminator counts), or NULL. */
char *strchr(const char *str, u32 c) {
    const unsigned char *p = (const unsigned char *)str - 1;
    unsigned long target = (u8)c;

    while ((c = *++p) != 0) {
        if (c == target) {
            return (char *)p;
        }
    }
    if (target == 0) {
        return (char *)p;
    }
    return 0;
}

/* Compares two NUL-terminated strings lexicographically, using word-at-a-time
   comparison when both pointers share the same 4-byte alignment. */
int strcmp(const char *str1, const char *str2) {
    const unsigned char *p1 = (const unsigned char *)str1;
    const unsigned char *p2 = (const unsigned char *)str2;
    unsigned long align;
    unsigned int c1;
    int diff;
    unsigned long v1, v2;

    c1 = *p1;
    diff = c1 - *p2;
    if (diff != 0) {
        return diff;
    }

    if (((unsigned long)p2 & 3) == (align = (unsigned long)p1 & 3)) {
        if (align != 0) {
            if (c1 == 0) {
                return 0;
            }
            for (align = 3 - align; align; align--) {
                c1 = *++p1;
                diff = c1 - *++p2;
                if (diff != 0) {
                    return diff;
                }
                if (c1 == 0) {
                    return 0;
                }
            }
            p1++;
            p2++;
        }

        v1 = *(unsigned long *)p1;
        v2 = *(unsigned long *)p2;
        if (!((v1 - 0x01010101) & 0x80808080)) {
            goto cmp_words;
            while (1) {
                v1 = *(unsigned long *)(p1 += 4);
                v2 = *(unsigned long *)(p2 += 4);
                if ((v1 - 0x01010101) & 0x80808080) {
                    break;
                }
            cmp_words:
                if (v1 != v2) {
                    diff = -1;
                    if (v1 > v2) {
                        diff = 1;
                    }
                    return diff;
                }
            }
        }
        c1 = *p1;
        diff = c1 - *p2;
        if (diff != 0) {
            return diff;
        }
    }

    if (c1 == 0) {
        return 0;
    }
    while (1) {
        c1 = *++p1;
        diff = c1 - *++p2;
        if (diff != 0) {
            return diff;
        }
        if (c1 == 0) {
            return 0;
        }
    }
}

/* Appends the string src to the end of dest and returns dest. */
char *strcat(char *dest, const char *src) {
    u8 *s = (u8 *)src - 1;
    u8 *d = (u8 *)dest - 1;
    u8 c;

    while (*++d != 0) {
    }
    d--;
    do {
        c = *++s;
        *++d = c;
    } while (c != 0);
    return dest;
}

/* C library strncpy: copies up to count bytes of src to dst, zero-padding once src's terminator is copied. */
char *strncpy(char *dst, const char *src, u32 count)
{
  u8 ch;
  u8 *s;
  u8 *d;
  s = ((u8 *) src) - 1;
  d = ((u8 *) dst) - 1;
  count += 1;
  while ((--count) != 0)
  {
    ch = *(++s);
    *(++d) = ch;
    if (ch == 0)
    {
      while ((--count) != 0)
      {
        *(++d) = 0;
      }

              return dst;
      }
    }
    return dst;
}

/* Copies the string src, including its terminating zero, to dst. Copies a word at
 * a time when both pointers share alignment, byte by byte otherwise. Returns dst. */
char *strcpy(char *dst, const char *src)
{
  register u8 *destp;
  register u8 *srcp;
  register u32 word;
  register u32 test;
  register u32 misalign;
  int alignMask;
  u8 *bytePtr;
  srcp = (u8 *) src;
  destp = (u8 *) dst;
  alignMask = 3;
  alignMask = ((u32) destp) & alignMask;
  if ((misalign = ((u32) srcp) & 3) != alignMask)
  {
    goto bytecopy;
  }
  if (misalign)
  {
    if ((*destp = *srcp) == 0)
    {
      return dst;
    }
    for (misalign = 3 - misalign; misalign; misalign--)
    {
      if ((*(++destp) = *(++srcp)) == 0)
      {
        return dst;
      }
    }

    ++destp;
    ++srcp;
  }
  word = *((u32 *) srcp);
  test = word + 0xFEFEFEFF;
  test &= 0x80808080;
  if (test)
  {
    goto bytecopy;
  }
  destp -= 4;
  do
  {
    destp += 4;
    *((u32 *) destp) = word;
    srcp += 4;
    word = *((u32 *) srcp);
    if ((destp && destp) && destp)
    {
    }
    test = word + 0xFEFEFEFF;
    test &= 0x80808080;
    if (test)
    {
      goto adjust;
    }
  }
  while (1);
  adjust:
  destp += 4;

  bytecopy:
  if ((*destp = *srcp) == 0)
  {
    return dst;
  }

  do
  {
    bytePtr = ++destp;
    if ((*bytePtr = *(++srcp)) == 0)
    {
      return dst;
    }
  }
  while (1);
  return dst;
}

/* Returns the length of a NUL-terminated string. */
u32 strlen(const char *str) {
    const u8 *p;
    s32 length;
    u8 ch;

    p = (const u8 *)str - 1;
    length = -1;
    do {
        ch = *(++p);
        length++;
    } while (ch != 0);
    return length;
}
