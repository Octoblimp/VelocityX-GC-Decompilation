/* THP SDK JPEG decoder (thp.a THPDec.o): frame header parsing, Huffman tables, bitstream setup. */
#include "common.h"
#include "thp/THPDec.h"

extern THPFileInfo *__THPInfo; /* decoder state of the frame being decoded */
/* Huffman tables chosen for each component (DC and AC) by __THPPrepBitStream. */
extern THPHuffmanTab *Ydchuff;
extern THPHuffmanTab *Udchuff;
extern THPHuffmanTab *Vdchuff;
extern THPHuffmanTab *Yachuff;
extern THPHuffmanTab *Uachuff;
extern THPHuffmanTab *Vachuff;
extern u8 *__THPHuffmanSizeTab;
extern u8 *__THPHuffmanBits;
extern u16 *__THPHuffmanCodeTab;
s32 THPInit(void);

/* Compiler settings in effect where this code sat in the merged unit. */
#pragma pool_data off
#pragma use_lmw_stmw on

static void __THPSetupBuffers(void) {
    extern u8 *__THPWorkArea;
    extern s16 *__THPMCUBuffer[6];
    s16 *buffer = (s16 *)(((u32)__THPWorkArea + 0x1F) & ~0x1F);
    __THPMCUBuffer[0] = buffer;
    __THPMCUBuffer[1] = buffer + 64;
    __THPMCUBuffer[2] = buffer + 128;
    __THPMCUBuffer[3] = buffer + 192;
    __THPMCUBuffer[4] = buffer + 256;
    __THPMCUBuffer[5] = buffer + 320;
}

static s32 __THPReadFrameHeader(void)
{
  u8 *p;
  u8 *q;
  u8 off;
  u8 i;
  u8 b;
  __THPInfo->c = __THPInfo->c + 2;
  p = __THPInfo->c;
  __THPInfo->c = p + 1;
  if ((*p) != 8)
  {
    return 0xA;
  }
  p = __THPInfo->c;
  __THPInfo->yPixelSize = (p[0] << 8) | p[1];
  __THPInfo->c = __THPInfo->c + 2;
  p = __THPInfo->c;
  __THPInfo->xPixelSize = (p[0] << 8) | p[1];
  __THPInfo->c = __THPInfo->c + 2;
  p = __THPInfo->c;
  __THPInfo->c = p + 1;
  if ((*p) != 3)
  {
    return 0xC;
  }
  off = 0;
  for (i = 0; i < 3; i++)
  {
    __THPInfo->c = __THPInfo->c + 1;
    p = __THPInfo->c;
    __THPInfo->c = p + 1;
    b = *p;
    if (((i == 0) && (b != 0x22)) || ((i != 0) && ((*p) != 0x11)))
    {
      return 0x13;
    }
    q = __THPInfo->c;
    __THPInfo->c = q + 1;
    (&__THPInfo->components[0].quantizationTableSelector)[off] = *q;
    off += 6;
  }

  return 0;
}

static s32 __THPReadScaneHeader(void) {
    u8 i;
    s32 idx;
    u8 *p;
    s8 b;

    __THPInfo->c = __THPInfo->c + 2;
    p = __THPInfo->c;
    __THPInfo->c = p + 1;
    if (*p != 3) {
        return 0xC;
    }
    idx = 0;
    for (i = 0; i < 3; i++) {
        __THPInfo->c = __THPInfo->c + 1;
        p = __THPInfo->c;
        __THPInfo->c = p + 1;
        b = *p;
        *((u8 *)__THPInfo + idx + THP_INFO_OFS(components[0].DCTableSelector)) = b >> 4;
        *((u8 *)__THPInfo + idx + THP_INFO_OFS(components[0].ACTableSelector)) = b & 0xF;
        if (!(__THPInfo->validHuffmanTabs & (1 << (b >> 4)))) {
            return 0xF;
        }
        if (!(__THPInfo->validHuffmanTabs & (1 << ((b & 0xF) + 1)))) {
            return 0xF;
        }
        idx += 6;
    }
    __THPInfo->c = __THPInfo->c + 3;
    __THPInfo->MCUsPerRow = (__THPInfo->xPixelSize + 0xF) / 16;
    __THPInfo->components[0].predDC = 0;
    __THPInfo->components[1].predDC = 0;
    __THPInfo->components[2].predDC = 0;
    return 0;
}

/* JPEG zig-zag order: the natural (row-major) index of each coefficient, padded with
   63s so that a corrupt run length stays inside the block. */
static const u8 __THPJpegNaturalOrder[80] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
    63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63, 63,
};

/* AAN IDCT scale factors: cos(k * pi / 16) * sqrt(2) for k > 0. */
static const f64 __THPAANScaleFactor[8] = {
    1.0f, 1.387039845f, 1.306562965f, 1.175875602f,
    1.0f, 0.785694958f, 0.541196100f, 0.275899379f,
};

static s32 __THPReadQuantizationTable(void)
{
    f32 tmp[64];
    f64 *q;
    u16 length;
    u16 i;
    u16 j;
    u16 r;
    u16 k;
    u32 qt;
    u8 *ptr;
    const u8 *nat;

    q = (f64 *)__THPAANScaleFactor;
    ptr = __THPInfo->c;
    __THPInfo->c = ptr + 2;
    length = (u16) ((ptr[0] << 8) | ptr[1]) - 2;
    do {
        nat = __THPJpegNaturalOrder;
        ptr = __THPInfo->c;
        __THPInfo->c = ptr + 1;
        qt = *ptr;
        for (i = 0; i < 64; i += 8) {
            for (j = 0; j < 8; j++) {
                ptr = __THPInfo->c;
                __THPInfo->c = ptr + 1;
                tmp[nat[(u16)(i + j)]] = (f32) *ptr;
            }
        }
        for (r = 0; r < 8; r++) {
            for (k = 0; k < 8; k++) {
                *(f32 *)((u8 *)__THPInfo->quantTabs + (qt << 8) + (u16)(r * 8 + k) * 4) = (f32) (q[k] * (tmp[(u16)(r * 8 + k)] * q[r]));
            }
        }
        length -= 0x41;
    } while (length != 0);
    return 0;
}

extern u8 *__THPWorkArea;
static void __THPHuffGenerateSizeTable(void);
static void __THPHuffGenerateCodeTable(void);
static void __THPHuffGenerateDecoderTables(u8);
static s32 __THPReadHuffmanTableSpecification(void) {
    u8 i;
    u8 id;
    u8 t_class;
    u8 tab_index;
    u16 length;
    u16 num_Vij;
    u8 **c;

    __THPHuffmanSizeTab = __THPWorkArea;
    __THPHuffmanCodeTab = (u16 *)(__THPWorkArea + 0x101);
    c = &__THPInfo->c;
    length = (u16)(((*c)[0] << 8) | (*c)[1]);
    *c += 2;
    length -= 2;
    for (;;) {
        u32 b = *__THPInfo->c++;
        id = (u8)(b & 15);
        t_class = (u8)((s32)b >> 4);
        __THPHuffmanBits = __THPInfo->c;
        tab_index = (u8)((id << 1) + t_class);
        num_Vij = 0;
        for (i = 0; i < 16; i++) {
            num_Vij += *__THPInfo->c++;
        }
        __THPInfo->huffmanTabs[tab_index].Vij = __THPInfo->c;
        __THPInfo->c += num_Vij;
        __THPHuffGenerateSizeTable();
        __THPHuffGenerateCodeTable();
        __THPHuffGenerateDecoderTables(tab_index);
        length -= (17 + num_Vij);
        __THPInfo->validHuffmanTabs |= (1 << tab_index);
        if (length == 0) break;
    }
    return 0;
}

static void __THPHuffGenerateSizeTable(void) {
    s32 n;
    s32 i;
    u8 size;
    s32 len;
    s32 count;

    n = 0;
    i = 1;
    do {
        size = i;
        len = __THPHuffmanBits[i - 1];
        if (len != 0) {
            count = len >> 3;
            if (count != 0) {
                do {
                    __THPHuffmanSizeTab[n++] = size;
                    __THPHuffmanSizeTab[n++] = size;
                    __THPHuffmanSizeTab[n++] = size;
                    __THPHuffmanSizeTab[n++] = size;
                    __THPHuffmanSizeTab[n++] = size;
                    __THPHuffmanSizeTab[n++] = size;
                    __THPHuffmanSizeTab[n++] = size;
                    __THPHuffmanSizeTab[n++] = size;
                } while (--count != 0);
                len &= 7;
                if (len != 0) {
                    goto tail;
                }
            } else {
tail:
                do {
                    __THPHuffmanSizeTab[n++] = size;
                    len--;
                } while (len != 0);
            }
        }
        i++;
    } while (i <= 16);
    __THPHuffmanSizeTab[n] = 0;
}

#pragma opt_propagation off
#pragma scheduling off
static void __THPHuffGenerateCodeTable(void) {
    u8 *sizeTab = __THPHuffmanSizeTab;
    u16 i = 0;
    u16 *codeTab = __THPHuffmanCodeTab;
    u16 code = 0;
    u8 size = sizeTab[0];
    s32 shift = 1;

    for (; sizeTab[i] != 0; size++) {
        for (; sizeTab[i] == size; i++, code++) {
            codeTab[i] = code;
        }
        code = (u16)(code << shift);
    }
}
#pragma scheduling reset
#pragma opt_propagation reset
/* Builds maxCode/valPtr for code lengths 1..16 (unrolled by four). p = word i of the table, so
 * p[MAXCODE_WORD] is maxCode[i] and p[VALPTR_WORD] is valPtr[i]. */
#define MAXCODE_WORD (THP_HUFF_OFS(maxCode) / 4)
#define VALPTR_WORD (THP_HUFF_OFS(valPtr) / 4)
static void __THPHuffGenerateDecoderTables(u8 tabIndex) {
    s32 *base;
    s32 *p;
    s32 n;
    s32 i;
    s32 k;

    base = (s32 *)((u8 *)__THPInfo + (tabIndex * THP_HUFFTAB_SIZE + THP_INFO_OFS(huffmanTabs)));
    n = 0;
    i = 1;
    p = base + 1;
    for (k = 0; k < 4; ++k) {
        if (__THPHuffmanBits[i - 1]) {
            p[VALPTR_WORD] = n - __THPHuffmanCodeTab[n];
            n += __THPHuffmanBits[i - 1];
            p[MAXCODE_WORD] = __THPHuffmanCodeTab[n - 1];
        } else {
            p[MAXCODE_WORD] = -1;
            p[VALPTR_WORD] = -1;
        }
        ++i;
        ++p;

        if (__THPHuffmanBits[i - 1]) {
            p[VALPTR_WORD] = n - __THPHuffmanCodeTab[n];
            n += __THPHuffmanBits[i - 1];
            p[MAXCODE_WORD] = __THPHuffmanCodeTab[n - 1];
        } else {
            p[MAXCODE_WORD] = -1;
            p[VALPTR_WORD] = -1;
        }
        ++i;
        ++p;

        if (__THPHuffmanBits[i - 1]) {
            p[VALPTR_WORD] = n - __THPHuffmanCodeTab[n];
            n += __THPHuffmanBits[i - 1];
            p[MAXCODE_WORD] = __THPHuffmanCodeTab[n - 1];
        } else {
            p[MAXCODE_WORD] = -1;
            p[VALPTR_WORD] = -1;
        }
        ++i;
        ++p;

        if (__THPHuffmanBits[i - 1]) {
            p[VALPTR_WORD] = n - __THPHuffmanCodeTab[n];
            n += __THPHuffmanBits[i - 1];
            p[MAXCODE_WORD] = __THPHuffmanCodeTab[n - 1];
        } else {
            p[MAXCODE_WORD] = -1;
            p[VALPTR_WORD] = -1;
        }
        ++i;
        ++p;
    }
    ((THPHuffmanTab *)base)->maxCode[17] = 0xFFFFF; /* sentinel */
}

/* THP JPEG decoder: parses a DRI (restart interval) marker, storing the interval and resetting the restart counter. */
static void __THPRestartDefinition(void) {
    __THPInfo->RST = 1;
    __THPInfo->c += 2;
    __THPInfo->nMCU = (u16)((__THPInfo->c[0] << 8) | __THPInfo->c[1]);
    __THPInfo->c += 2;
    __THPInfo->currMCU = __THPInfo->nMCU;
}

/* Byte offsets of huffmanTabs[0] fields; the quick-table fill below walks the four
 * tables by byte offset (tab * 0xE0) with code length (len) words at +4 * len. */
#define QUICK_OFS 0x300     /* huffmanTabs[0].quick */
#define INCREMENT_OFS 0x320 /* huffmanTabs[0].increment */
#define VIJ_OFS 0x340       /* huffmanTabs[0].Vij */
#define MAXCODE1_OFS 0x348  /* huffmanTabs[0].maxCode[1] */
#define VALPTR1_OFS 0x390   /* huffmanTabs[0].valPtr[1] */

/* Aligns the read cursor to a word, primes the bit reader, builds the 5-bit quick
 * lookup of every loaded Huffman table and selects the per-component tables. */
static void __THPPrepBitStream(s32 unused0, s32 unused1, void *unusedInfo) {
    u32 cursor;
    u32 bitCount;
    u32 alignedCursor;
    s32 tabIndex;
    s32 tabOfs;
    s32 quickIndex;
    s32 pairsLeft;
    u32 code;
    u32 len;
    u32 prefix;
    u32 nextCode;
    s32 nextQuickIndex;
    s8 codeLen;
    u8 *lenTab;
    u8 *tab;

    cursor = (u32)__THPInfo->c;
    bitCount = __THPInfo->cnt;
    alignedCursor = cursor & ~3;
    if (bitCount != 0x21) {
        __THPInfo->cnt = bitCount - ((3 - (cursor & 3)) * 8);
    } else {
        __THPInfo->cnt = ((cursor & 3) * 8) + 1;
    }
    tabIndex = 0;
    tabOfs = 0;
    __THPInfo->c = (u8 *)alignedCursor;
    __THPInfo->currByte = *(u32 *)alignedCursor;
    do {
        if (__THPInfo->validHuffmanTabs & (1 << tabIndex)) {
            pairsLeft = 0x10;
            quickIndex = tabOfs;
            code = 0;
            do {
                len = 0;
                *((u8 *)__THPInfo + tabOfs + code + QUICK_OFS) = 0xFF;
                while (len < 5) {
                    tab = (u8 *)__THPInfo + tabOfs;
                    lenTab = tab + len * 4;
                    prefix = code >> (4 - len);
                    if ((s32) prefix <= *(s32 *)(lenTab + MAXCODE1_OFS)) {
                        codeLen = len + 1;
                        len = 0x63;
                        *((u8 *)__THPInfo + quickIndex + QUICK_OFS) = *(u8 *)(prefix + *(u32 *)(lenTab + VALPTR1_OFS) + *(u32 *)(tab + VIJ_OFS));
                        *((u8 *)__THPInfo + quickIndex + INCREMENT_OFS) = codeLen;
                    }
                    len += 1;
                }
                nextCode = code + 1;
                *((u8 *)__THPInfo + tabOfs + nextCode + QUICK_OFS) = 0xFF;
                len = 0;
                nextQuickIndex = quickIndex + 1;
                while (len < 5) {
                    tab = (u8 *)__THPInfo + tabOfs;
                    lenTab = tab + len * 4;
                    prefix = nextCode >> (4 - len);
                    if ((s32) prefix <= *(s32 *)(lenTab + MAXCODE1_OFS)) {
                        codeLen = len + 1;
                        len = 0x63;
                        *((u8 *)__THPInfo + nextQuickIndex + QUICK_OFS) = *(u8 *)(prefix + *(u32 *)(lenTab + VALPTR1_OFS) + *(u32 *)(tab + VIJ_OFS));
                        *((u8 *)__THPInfo + nextQuickIndex + INCREMENT_OFS) = codeLen;
                    }
                    len += 1;
                }
                quickIndex = nextQuickIndex + 1;
                code = nextCode + 1;
                pairsLeft -= 1;
            } while (pairsLeft != 0);
        }
        tabIndex += 1;
        tabOfs += 0xE0;
    } while (tabIndex < 4);
    Ydchuff = (THPHuffmanTab *)((u8 *)__THPInfo + (__THPInfo->components[0].DCTableSelector * 2 * THP_HUFFTAB_SIZE + THP_INFO_OFS(huffmanTabs)));
    Udchuff = (THPHuffmanTab *)((u8 *)__THPInfo + (__THPInfo->components[1].DCTableSelector * 2 * THP_HUFFTAB_SIZE + THP_INFO_OFS(huffmanTabs)));
    Vdchuff = (THPHuffmanTab *)((u8 *)__THPInfo + (__THPInfo->components[2].DCTableSelector * 2 * THP_HUFFTAB_SIZE + THP_INFO_OFS(huffmanTabs)));
    Yachuff = (THPHuffmanTab *)((u8 *)__THPInfo + ((__THPInfo->components[0].ACTableSelector * 2 + 1) * THP_HUFFTAB_SIZE + THP_INFO_OFS(huffmanTabs)));
    Uachuff = (THPHuffmanTab *)((u8 *)__THPInfo + ((__THPInfo->components[1].ACTableSelector * 2 + 1) * THP_HUFFTAB_SIZE + THP_INFO_OFS(huffmanTabs)));
    Vachuff = (THPHuffmanTab *)((u8 *)__THPInfo + ((__THPInfo->components[2].ACTableSelector * 2 + 1) * THP_HUFFTAB_SIZE + THP_INFO_OFS(huffmanTabs)));
}

extern s32 __THPOldGQR5;
extern s32 __THPOldGQR6;
static void __THPDecompressiMCURow512x448(void);
static void __THPDecompressiMCURow640x480(void);
static void __THPDecompressiMCURowNxN(void);
static void __THPDecompressYUV(s32 tileY, s32 tileU, s32 tileV) {
    u16 imageHeight;
    u16 currentY;

    __THPInfo->dLC[0] = (u8 *)tileY;
    __THPInfo->dLC[1] = (u8 *)tileU;
    __THPInfo->dLC[2] = (u8 *)tileV;
    currentY = __THPInfo->decompressedY;
    imageHeight = __THPInfo->yPixelSize;
    __THPOldGQR5 = 0;
    __THPOldGQR6 = 0;
    __THPPrepBitStream(0, 0, __THPInfo);
    if (__THPInfo->xPixelSize == 0x200 && imageHeight == 0x1C0) {
        while (currentY < imageHeight) {
            __THPDecompressiMCURow512x448();
            currentY += 0x10;
        }
    } else if (__THPInfo->xPixelSize == 0x280 && imageHeight == 0x1E0) {
        while (currentY < imageHeight) {
            __THPDecompressiMCURow640x480();
            currentY += 0x10;
        }
    } else {
        while (currentY < imageHeight) {
            __THPDecompressiMCURowNxN();
            currentY += 0x10;
        }
    }
}

static void __THPDecompressiMCURow512x448(void) {
}

static void __THPDecompressiMCURow640x480(void) {
}

static void __THPDecompressiMCURowNxN(void) {
    LCQueueWait(3);
}

/* maxCode/valPtr of a Huffman table, addressed from a byte pointer: indexing the
 * typed arrays reorders the address arithmetic. */
#define HUFF_MAXCODE(t) ((s32 *)((u8 *)(t) + THP_HUFF_OFS(maxCode)))
#define HUFF_VALPTR(t) ((s32 *)((u8 *)(t) + THP_HUFF_OFS(valPtr)))

static void __THPHuffDecodeDCTCompY(void *infoPtr, s16 *out) {
    THPFileInfo *info = infoPtr;
    s32 pos;
    u32 bits;
    s32 n, value, k, run;
    THPHuffmanTab *table;
    u8 *sizes;
    s32 len, code, symbol;
    u32 peek;
    s32 *max;
    __dcbz(out, 0);
    pos = info->cnt;
    bits = info->currByte;
    table = Ydchuff;
    sizes = table->increment;
    peek = __rlwnm(bits, pos + 4, 27, 31);
    if (pos <= 28) {
        symbol = table->quick[peek];
        if (symbol != 255) pos += sizes[peek];
        else {
            pos += 5; len = 5; max = HUFF_MAXCODE(table) + 5;
            for (;;) {
                peek <<= 1;
                if (pos == 33) {
                    u32 *p = (u32 *)info->c; bits = *++p; info->c = (u8 *)p;
                    pos = 1; peek = (peek & ~1) | (bits >> 31);
                    code = *++max;
                    for (;;) {
                        ++pos; ++len;
                        if ((s32)peek <= code) break;
                        peek = (peek << 1) | __rlwnm(bits, pos, 31, 31);
                        code = *++max;
                    }
                    break;
                }
                peek |= __rlwnm(bits, pos, 31, 31); code = *++max; ++pos; ++len;
                if ((s32)peek <= code) break;
            }
            symbol = table->Vij[peek + HUFF_VALPTR(table)[len]];
        }
    } else {
        if (pos != 33) {
            if (pos != 32) {
                symbol = table->quick[peek];
                len = pos + sizes[peek];
                if (symbol != 255 && len <= 33) pos = len;
                else {
                    u32 *p = (u32 *)info->c;
                    s32 left = 33 - pos;
                    code = bits & ~(-1 << left); len = left + 1; max = HUFF_MAXCODE(table) + left;
                    bits = *++p; info->c = (u8 *)p;
                    code = (code << 1) | (bits >> 31); ++max; pos = 2;
                    while (code > *max) { code = (code << 1) + __rlwnm(bits, pos, 31, 31); ++len; ++max; ++pos; }
                    symbol = table->Vij[code + HUFF_VALPTR(table)[len]];
                }
            } else {
                u32 *p = (u32 *)info->c;
                peek = __rlwnm(bits, pos + 4, 27, 31); bits = *++p; info->c = (u8 *)p;
                peek = (peek & 16) | (bits >> 28); symbol = table->quick[peek]; pos = sizes[peek];
                if (symbol == 255) {
                    u32 joined = (peek << 27) | (bits >> 1);
                    len = 5; max = HUFF_MAXCODE(table) + 5;
                    do { peek = joined >> (31 - len); ++len; } while ((s32)peek > *++max);
                    pos = len; symbol = table->Vij[peek + HUFF_VALPTR(table)[len]];
                }
            }
        } else {
            u32 *p = (u32 *)info->c; bits = *++p; info->c = (u8 *)p;
            peek = bits >> 27; symbol = table->quick[peek]; pos = sizes[peek] + 1;
            if (symbol == 255) {
                len = 5; do { peek = bits >> (31 - len); ++len; } while ((s32)peek > HUFF_MAXCODE(table)[len]);
                pos = len + 1; symbol = table->Vij[peek + HUFF_VALPTR(table)[len]];
            }
        }
    }
    n = symbol;
    info->cnt = pos; info->currByte = bits;
    __dcbz(out, 32);
    __dcbz(out, 64);
    value = 0;
    if (n) {
        {
            s32 left = 33 - pos, remain = n - left;
            u32 valueBits;
            if (remain <= 0) { valueBits = bits << (pos - 1); pos += n; value = valueBits >> (32 - n); }
            else { u32 *p = (u32 *)info->c; valueBits = bits << (pos - 1); bits = *++p; info->c = (u8 *)p; pos = remain + 1; value = (valueBits + (bits >> left)) >> (32 - n); }
        }
        if ((s32)__cntlzw(value) > 32 - n) value += (-1 << n) + 1;
    }
    __dcbz(out, 96);
    info->components[0].predDC += value;
    out[0] = info->components[0].predDC;
    for (k = 1; k < 64; ++k) {
        table = Yachuff;
        sizes = table->increment;
        peek = __rlwnm(bits, pos + 4, 27, 31);
        if (pos <= 28) {
            symbol = table->quick[peek];
            if (symbol != 255) pos += sizes[peek];
            else {
                pos += 5; len = 5; max = HUFF_MAXCODE(table) + 5;
                for (;;) {
                    peek <<= 1;
                    if (pos == 33) {
                        u32 *p = (u32 *)info->c; bits = *++p; info->c = (u8 *)p;
                        pos = 1; peek = (peek & ~1) | (bits >> 31);
                        code = *++max;
                        for (;;) {
                            ++pos; ++len;
                            if ((s32)peek <= code) break;
                            peek = (peek << 1) | __rlwnm(bits, pos, 31, 31);
                            code = *++max;
                        }
                        break;
                    }
                    peek |= __rlwnm(bits, pos, 31, 31); code = *++max; ++pos; ++len;
                    if ((s32)peek <= code) break;
                }
                symbol = table->Vij[peek + HUFF_VALPTR(table)[len]];
            }
        } else {
            if (pos != 33) {
                if (pos != 32) {
                    symbol = table->quick[peek];
                    len = pos + sizes[peek];
                    if (symbol != 255 && len <= 33) pos = len;
                    else {
                        u32 *p = (u32 *)info->c;
                        s32 left = 33 - pos;
                        code = bits & ~(-1 << left); len = left + 1; max = HUFF_MAXCODE(table) + left;
                        bits = *++p; info->c = (u8 *)p;
                        code = (code << 1) | (bits >> 31); ++max; pos = 2;
                        while (code > *max) { code = (code << 1) + __rlwnm(bits, pos, 31, 31); ++len; ++max; ++pos; }
                        symbol = table->Vij[code + HUFF_VALPTR(table)[len]];
                    }
                } else {
                    u32 *p = (u32 *)info->c;
                    peek = __rlwnm(bits, pos + 4, 27, 31); bits = *++p; info->c = (u8 *)p;
                    peek = (peek & 16) | (bits >> 28); symbol = table->quick[peek]; pos = sizes[peek];
                    if (symbol == 255) {
                        u32 joined = (peek << 27) | (bits >> 1);
                        len = 5; max = HUFF_MAXCODE(table) + 5;
                        do { peek = joined >> (31 - len); ++len; } while ((s32)peek > *++max);
                        pos = len; symbol = table->Vij[peek + HUFF_VALPTR(table)[len]];
                    }
                }
            } else {
                u32 *p = (u32 *)info->c; bits = *++p; info->c = (u8 *)p;
                peek = bits >> 27; symbol = table->quick[peek]; pos = sizes[peek] + 1;
                if (symbol == 255) {
                    len = 5; do { peek = bits >> (31 - len); ++len; } while ((s32)peek > HUFF_MAXCODE(table)[len]);
                    pos = len + 1; symbol = table->Vij[peek + HUFF_VALPTR(table)[len]];
                }
            }
        }
        n = symbol;
        run = n >> 4;
        n &= 15;
        if (n) {
            k += run;
            {
                s32 left = 33 - pos, remain = n - left;
                u32 valueBits;
                if (remain <= 0) { valueBits = bits << (pos - 1); pos += n; value = valueBits >> (32 - n); }
                else { u32 *p = (u32 *)info->c; valueBits = bits << (pos - 1); bits = *++p; info->c = (u8 *)p; pos = remain + 1; value = (valueBits + (bits >> left)) >> (32 - n); }
            }
            if ((s32)__cntlzw(value) > 32 - n) value += (-1 << n) + 1;
            out[__THPJpegNaturalOrder[k]] = value;
        } else if (run == 15) k += 15;
        else break;
    }
    info->cnt = pos;
    info->currByte = bits;
}

static void __THPHuffDecodeDCTCompU(void *infoPtr, s16 *block)
{
    THPFileInfo *info = infoPtr;
    s32 code;

    code = info->cnt;
    if (code > 0x1C) {
        return;
    }
    info->cnt = code + 4;
    block[0] = 0;
}

static void __THPHuffDecodeDCTCompV(void *infoPtr, s16 *block)
{
    THPFileInfo *info = infoPtr;
    s32 code;

    code = info->cnt;
    if (code > 0x1C) {
        return;
    }
    info->cnt = code + 4;
    block[0] = 0;
}

/* __THPIDCTWorkspace as THPInit sees it: the locked-cache work pointers for the
 * 512- and 640-wide decoders follow 0x100 bytes of IDCT scratch. */
typedef struct THPIDCTWorkspace {
    u8 pad_00[0x100];
    u32 LCWork512[3]; /* 0x100 */
    u32 LCWork640[3]; /* 0x10C */
} THPIDCTWorkspace;

#define THP_LOCKED_CACHE 0xE0000000

s32 THPInit(void) {
    extern u8 __THPIDCTWorkspace[];
    extern s32 __THPInitFlag;
    u8 *ws = __THPIDCTWorkspace;
    u32 base = THP_LOCKED_CACHE;
    ((THPIDCTWorkspace *)ws)->LCWork512[0] = base;
    ((THPIDCTWorkspace *)ws)->LCWork512[1] = base + 0x2000;
    ((THPIDCTWorkspace *)ws)->LCWork512[2] = base + 0x2800;
    ((THPIDCTWorkspace *)ws)->LCWork640[0] = THP_LOCKED_CACHE;
    ((THPIDCTWorkspace *)ws)->LCWork640[1] = THP_LOCKED_CACHE + 0x2800;
    ((THPIDCTWorkspace *)ws)->LCWork640[2] = THP_LOCKED_CACHE + 0x3200;
    __THPInitFlag = 1;
    return 1;
}
