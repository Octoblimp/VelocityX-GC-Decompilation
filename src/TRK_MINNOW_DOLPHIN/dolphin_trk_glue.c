/* MetroTRK: glue between the nub and the Dolphin debug-communication drivers (GDEV / AMC DDH). */

#include <dolphin/trk.h>

#define TRK_TRANSPORT_GDEV 1
#define TRK_UART_READ_MAX 0x110A
#define TRK_UART_WRITE_BLOCK 0x800 /* writes are padded to this size */

#define TRK_UART_NO_DATA 4

/* The active driver's entry points (one of the two sets in InitMetroTRKCommTable):
   0 init, 1 enable interrupts, 2 query data, 3 read, 4 write, 5 open/reserve, 6 close/unreserve. */
void (*gDBCommTable[7])() = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};

static TRKUartState gWritePos;
static u8 gWriteBuf[4364];

void OSReport(const char *msg, ...);
void OSEnableScheduler(void);

/* GDEV (development hardware) driver */
void DBInitComm();
void DBInitInterrupts();
void DBQueryData();
void DBRead();
void DBWrite();
void DBOpen();
void DBClose();
s32 Hu_IsStub();

/* AMC DDH driver */
void EXI2_Init();
void EXI2_EnableInterrupts();
void EXI2_Poll();
void EXI2_ReadN();
void EXI2_WriteN();
void EXI2_Reserve();
void EXI2_Unreserve();
s32 AMC_IsStub();

#pragma dont_inline on
#pragma optimization_level 2

/* Clears bit 1 of the context's state flags. */
void TRKLoadContext(void *ctx, s32 exc) {
    if (*(u16 *)((u8 *)ctx + 0x1a2) & 2) {
        *(u16 *)((u8 *)ctx + 0x1a2) &= ~2;
    }
}

/* Empty in this build. */
void TRKUARTInterruptHandler(void) {
}

/* Prints a message from the nub. */
void TRK_board_display(void *message) {
    OSReport((const char *)message);
}

/* Releases the EXI2 port. */
void UnreserveEXI2Port(void) {
    ((void (*)(void *))gDBCommTable[6])(gDBCommTable);
}

/* Reserves the EXI2 port. */
void ReserveEXI2Port(void) {
    gDBCommTable[5](gDBCommTable);
}

/* Hands out one received byte per call, reading whatever the driver has waiting once the
   buffer is drained. Returns 0 when a byte was stored to *out, otherwise TRK_UART_NO_DATA
   (or -1 if the read failed). */
s32 TRKReadUARTPoll(u8 *out) {
    u32 result = TRK_UART_NO_DATA;
    s32 read;
    TRKUartState *st = &gWritePos;
    if (st->readPos >= st->readLen) {
        st->readPos = 0;
        read = ((s32 (*)(void *))gDBCommTable[2])(gDBCommTable);
        st->readLen = read;
        if (read > 0) {
            if (read > TRK_UART_READ_MAX) st->readLen = TRK_UART_READ_MAX;
            read = ((s32 (*)(void *, s32, void *))gDBCommTable[3])(st->readBuf, st->readLen, gDBCommTable);
            read = (-read | read) >> 31;
            result = read;
            if (read != 0) st->readLen = 0;
        }
    }
    if (st->readPos < st->readLen) {
        s32 pos = st->readPos;
        st->readPos = pos + 1;
        result = 0;
        *out = st->readBuf[pos];
    }
    return result;
}

/* Appends one byte to the outgoing buffer; always succeeds. */
s32 WriteUART1(s8 byte) {
    TRKUartState *st = &gWritePos;
    ((s8 *)gWriteBuf)[st->writeCount++] = byte;
    return 0;
}

/* Pads the outgoing buffer with zeros to a full block and sends it. Returns 0, or -1 if the
   write failed. */
s32 WriteUARTFlush(void) {
    s32 result;
    s32 count;
    u8 *p;
    u32 left;
    u32 blocks;
    u32 padding;

    result = 0;
    count = gWritePos.writeCount;
    p = gWriteBuf + count;
    left = TRK_UART_WRITE_BLOCK - count;
    if (count < TRK_UART_WRITE_BLOCK) {
        blocks = left >> 3;
        padding = left;
        if (blocks != 0) {
            do {
                p[0] = 0;
                p[1] = 0;
                p[2] = 0;
                p[3] = 0;
                p[4] = 0;
                p[5] = 0;
                p[6] = 0;
                p[7] = 0;
                p += 8;
                blocks--;
            } while (blocks != 0);
            left &= 7;
            if (left != 0) {
                goto tail;
            }
        } else {
tail:
            do {
                *p = 0;
                p += 1;
                left--;
            } while (left != 0);
        }
        count += padding;
    }
    gWritePos.writeCount = count;
    if (count != 0) {
        result = ((s32 (*)(void *))gDBCommTable[4])(gWriteBuf);
        gWritePos.writeCount = 0;
        result = (-result | result) >> 31;
    }
    return result;
}

/* Enables the driver's interrupts. */
void EnableEXI2Interrupts(void) {
    gDBCommTable[1](gDBCommTable);
}

/* Initializes the driver, giving it the input-pending flag and TRKEXICallBack. */
s32 TRKInitializeIntDrivenUART(s32 unused0, s32 unused1, s32 unused2, void *inputPendingPtr) {
    void (*callback)(void) = (void (*)(void))TRKEXICallBack;
    ((void (*)(void *, void (*)(void)))gDBCommTable[0])(inputPendingPtr, callback);
    return 0;
}

/* Selects the GDEV or AMC DDH driver. Returns the driver's "is stub" result. */
s32 InitMetroTRKCommTable(s32 transport) {
    s32 isStub;
    if (transport == TRK_TRANSPORT_GDEV) {
        OSReport("MetroTRK : Set to GDEV hardware\n");
        isStub = Hu_IsStub();
        gDBCommTable[0] = DBInitComm;
        gDBCommTable[1] = DBInitInterrupts;
        gDBCommTable[2] = DBQueryData;
        gDBCommTable[3] = DBRead;
        gDBCommTable[4] = DBWrite;
        gDBCommTable[5] = DBOpen;
        gDBCommTable[6] = DBClose;
    } else {
        OSReport("MetroTRK : Set to AMC DDH hardware\n");
        isStub = AMC_IsStub();
        gDBCommTable[0] = EXI2_Init;
        gDBCommTable[1] = EXI2_EnableInterrupts;
        gDBCommTable[2] = EXI2_Poll;
        gDBCommTable[3] = EXI2_ReadN;
        gDBCommTable[4] = EXI2_WriteN;
        gDBCommTable[5] = EXI2_Reserve;
        gDBCommTable[6] = EXI2_Unreserve;
    }
    return isStub;
}

/* Driver callback on incoming data: re-enables the scheduler and returns into the debugger. */
void TRKEXICallBack(s32 chan, void *context) {
    OSEnableScheduler();
    TRKLoadContext(context, 0x500);
}
