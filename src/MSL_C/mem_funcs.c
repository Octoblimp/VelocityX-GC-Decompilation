/* MSL C: the __copy_longs helpers memmove uses (mem_funcs.c in the original library). */

#include "common.h"

void __copy_longs_rev_unaligned(void *dst, const void *src, unsigned int n)
{
  unsigned int i;
  unsigned int v1;
  unsigned int v2;
  unsigned int src_len;
  unsigned int ls;
  unsigned int rs;
  unsigned int wordSize;
  unsigned char *cps = (unsigned char *) src;
  unsigned char *cpd = (unsigned char *) dst;
  cps += n;
  cpd += n;
  if ((i = ((unsigned int) cpd) & 3) != 0)
  {
    n -= i;
    do
    {
      *(--cpd) = *(--cps);
    }
    while (--i);
  }
  src_len = ((unsigned int) cps) & 3;
  i = 3;
  ls = src_len << i;
  rs = 32 - ls;
  cps += (wordSize = 4) - src_len;
  i = n >> i;
  v1 = *(--((unsigned int *) cps));
  do
  {
    v2 = *(--((unsigned int *) cps));
    *(--((unsigned int *) cpd)) = (v2 << ls) | (v1 >> rs);
    v1 = *(--((unsigned int *) cps));
    *(--((unsigned int *) cpd)) = (v1 << ls) | (v2 >> rs);
  }
  while (--i);
  if (n & 4)
  {
    v2 = *(--((unsigned int *) cps));
    *(--((unsigned int *) cpd)) = (v2 << ls) | (v1 >> rs);
  }
  n &= wordSize - 1;
  if (n)
  {
    cps += src_len;
    do
    {
      *(--cpd) = *(--cps);
    }
    while (--n);
  }
}

void __copy_longs_unaligned(void *dst, const void *src, unsigned long n) {
    unsigned long i;
    unsigned long v1, v2;
    unsigned long offset, lshift, rshift;
    u8 *cpd = (u8 *)dst - 1;
    u8 *cps = (u8 *)src - 1;
    u32 *lpd;
    u32 *lps;

    i = (-((unsigned long)dst)) & 3;
    if (i) {
        n -= i;
        do {
            *++cpd = *++cps;
        } while (--i);
    }

    offset = ((unsigned long)(cps + 1)) & 3;
    lpd = (u32 *)(cpd - 3);
    lps = (u32 *)(cps + 1 - offset);
    lshift = offset << 3;
    rshift = 32 - lshift;

    v1 = *++lps;
    i = n >> 3;
    do {
        v2 = lps[1];
        lpd[1] = (v1 << lshift) | (v2 >> rshift);
        v1 = lps[2];
        lps += 2;
        lpd += 2;
        *lpd = (v2 << lshift) | (v1 >> rshift);
    } while (--i);

    if (n & 4) {
        v2 = *++lps;
        *++lpd = (v1 << lshift) | (v2 >> rshift);
    }

    cps = (u8 *)lps + 3;
    cpd = (u8 *)lpd + 3;
    n &= 3;
    if (n) {
        cps -= 4 - offset;
        do {
            *++cpd = *++cps;
        } while (--n);
    }
}

// Copies n bytes backwards from src to dst (for overlapping moves where dst > src):
// first the bytes up to a 4-byte aligned destination, then 32 bytes per loop
// iteration, then the remaining whole longs, then the trailing bytes.
void __copy_longs_rev_aligned(void *dst, const void *src, unsigned int n)
{
  unsigned char *cps;
  unsigned char *cpd;
  unsigned int wordSize;
  unsigned long i;
  cps = ((unsigned char *) src) + n;
  cpd = ((unsigned char *) dst) + n;
  i = ((unsigned long) cpd) & 3;
  if (i)
  {
    n -= i;
    do
    {
      *(--cpd) = *(--cps);
    }
    while (--i);
  }
  i = n >> 5;
  if (i)
  {
    do
    {
      cps -= 4;
      cpd -= 4;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
      cps -= 4;
      cpd -= 4;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
      cps -= (wordSize = 4);
      cpd -= wordSize;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
      cps -= wordSize;
      cpd -= wordSize;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
      cps -= wordSize;
      cpd -= wordSize;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
      cps -= wordSize;
      cpd -= wordSize;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
      cps -= wordSize;
      cpd -= wordSize;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
      cps -= wordSize;
      cpd -= wordSize;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
    }
    while (--i);
  }
  i = (n & 31) >> 2;
  if (i)
  {
    do
    {
      cps -= wordSize;
      cpd -= wordSize;
      *((unsigned long *) cpd) = *((unsigned long *) cps);
    }
    while (--i);
  }
  n &= wordSize - 1;
  if (n)
  {
    do
    {
      *(--cpd) = *(--cps);
    }
    while (--n);
  }
}
void __copy_longs_aligned(void *dst, const void *src, unsigned int n)
{
  unsigned long i;
  unsigned int wordSize;
  unsigned char *cps = ((unsigned char *) src) - 1;
  unsigned char *cpd = ((unsigned char *) dst) - 1;
  i = (-((unsigned long) dst)) & 3;
  if (i)
  {
    n -= i;
    do
    {
      *(++cpd) = *(++cps);
    }
    while (--i);
  }
  cps -= 3;
  cpd -= 3;
  ;
  if (n >> 5)
  {
    do
    {
      *((unsigned long *) (cpd + 4)) = *((unsigned long *) (cps + 4));
      *((unsigned long *) (cpd + 8)) = *((unsigned long *) (cps + 8));
      *((unsigned long *) (cpd + 12)) = *((unsigned long *) (cps + 12));
      *((unsigned long *) (cpd + 16)) = *((unsigned long *) (cps + 16));
      *((unsigned long *) (cpd + 20)) = *((unsigned long *) (cps + 20));
      *((unsigned long *) (cpd + 24)) = *((unsigned long *) (cps + 24));
      *((unsigned long *) (cpd + 28)) = *((unsigned long *) (cps + 28));
      *((unsigned long *) (cpd + 32)) = *((unsigned long *) (cps + 32));
      cps += 32;
      cpd += 32;
    }
    while (--i);
  }
  i = (n & 31) >> 2;
  if (i)
  {
    do
    {
      *((unsigned long *) (cpd + 4)) = *((unsigned long *) (cps + 4));
      cps += (wordSize = 4);
      cpd += wordSize;
    }
    while (--i);
  }
  cps += 3;
  cpd += 3;
  n &= wordSize - 1;
  if (n)
  {
    do
    {
      *(++cpd) = *(++cps);
    }
    while (--n);
  }
}
