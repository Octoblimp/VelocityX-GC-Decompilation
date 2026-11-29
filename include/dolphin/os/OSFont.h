#ifndef DOLPHIN_OS_OSFONT_H
#define DOLPHIN_OS_OSFONT_H

/* The IPL ROM fonts (the parts of the SDK's OSFont.h used here). */

#include <dolphin/os.h>

#define OS_FONT_ENCODE_ANSI 0u
#define OS_FONT_ENCODE_SJIS 1u

/* Where the compressed fonts are in the IPL ROM, and their sizes. */
#define OS_FONT_ROM_SIZE_ANSI   0x03000
#define OS_FONT_ROM_SIZE_SJIS   0x4D000
#define OS_FONT_ROM_OFFSET_ANSI 0x1FCF00
#define OS_FONT_ROM_OFFSET_SJIS 0x1AFF00

/* The size of the buffer OSInitFont needs. */
#define OS_FONT_SIZE_ANSI (288 + 131072)
#define OS_FONT_SIZE_SJIS (3840 + 1179648)

typedef struct OSFontHeader {
    u16 fontType;      /* 0x00 */
    u16 firstChar;     /* 0x02 */
    u16 lastChar;      /* 0x04 */
    u16 invalChar;     /* 0x06 */
    u16 ascent;        /* 0x08 */
    u16 descent;       /* 0x0A */
    u16 width;         /* 0x0C: widest character */
    u16 leading;       /* 0x0E */
    u16 cellWidth;     /* 0x10 */
    u16 cellHeight;    /* 0x12 */
    u32 sheetSize;     /* 0x14: bytes of one sheet */
    u16 sheetFormat;   /* 0x18: GX_TF_I4 (0) or GX_TF_IA4 (2) */
    u16 sheetColumn;   /* 0x1A */
    u16 sheetRow;      /* 0x1C */
    u16 sheetWidth;    /* 0x1E */
    u16 sheetHeight;   /* 0x20 */
    u16 widthTable;    /* 0x22: offset of the per-character width table */
    u32 sheetImage;    /* 0x24: offset of the packed 2bpp sheets */
    u32 sheetFullSize; /* 0x28: bytes of all the expanded sheets */
    u8 c0;             /* 0x2C: texel value for each 2-bit level */
    u8 c1;
    u8 c2;
    u8 c3;
} OSFontHeader;

u16 OSGetFontEncode(void);
u32 OSLoadFont(OSFontHeader *fontData, void *temp);
BOOL OSInitFont(OSFontHeader *fontData);
char *OSGetFontTexture(char *string, void **image, s32 *x, s32 *y, s32 *width);

#endif
