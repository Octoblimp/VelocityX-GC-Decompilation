#ifndef THP_THPDEC_H
#define THP_THPDEC_H

/* Private state of the THP SDK JPEG decoder (thp.a THPDec.o). */

#include "dolphin/types.h"

typedef s16 THPCoeff;
typedef f32 THPQuantTab[64];

/* One Huffman table: a 5-bit quick lookup plus the canonical decode tables. */
typedef struct THPHuffmanTab {
    u8 quick[32];       /* 0x00: symbol for a 5-bit prefix, 0xFF = longer code */
    u8 increment[32];   /* 0x20: code length for each quick entry */
    u8 *Vij;            /* 0x40: symbol values */
    s32 maxCode[18];    /* 0x44 */
    s32 valPtr[18];     /* 0x8C */
    u8 Vij1;            /* 0xD4 */
    u8 pad[11];         /* 0xD5 */
} THPHuffmanTab;        /* 0xE0 */

typedef struct THPComponent {
    u8 quantizationTableSelector; /* 0x00 */
    u8 DCTableSelector;           /* 0x01 */
    u8 ACTableSelector;           /* 0x02 */
    THPCoeff predDC;              /* 0x04: running DC predictor */
} THPComponent;                   /* 0x06 */

typedef struct THPFileInfo {
    THPQuantTab quantTabs[3];       /* 0x000 */
    THPHuffmanTab huffmanTabs[4];   /* 0x300: DC0, AC0, DC1, AC1 */
    THPComponent components[3];     /* 0x680: Y, U, V */
    u16 xPixelSize;                 /* 0x692 */
    u16 yPixelSize;                 /* 0x694 */
    u16 MCUsPerRow;                 /* 0x696 */
    u16 decompressedY;              /* 0x698 */
    u8 *c;                          /* 0x69C: read cursor into the frame */
    u32 currByte;                   /* 0x6A0: current bitstream word */
    u32 cnt;                        /* 0x6A4: bit position in currByte */
    u8 validHuffmanTabs;            /* 0x6A8: bit per loaded Huffman table */
    u8 RST;                         /* 0x6A9: restart markers enabled */
    u16 nMCU;                       /* 0x6AA: restart interval */
    u16 currMCU;                    /* 0x6AC: MCUs left until the next restart */
    u8 *dLC[3];                     /* 0x6B0: Y, U, V output planes */
} THPFileInfo;

/* Byte offset of a THPFileInfo field; the decoder walks some tables by byte offset. */
#define THP_INFO_OFS(field) ((u32)&((THPFileInfo *)0)->field)
#define THP_HUFF_OFS(field) ((u32)&((THPHuffmanTab *)0)->field)
#define THP_HUFFTAB_SIZE 0xE0

#endif
