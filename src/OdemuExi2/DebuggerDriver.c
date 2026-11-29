/* Hudson debugger driver (DebuggerDriver.c in the SDK's OdemuExi2 library): talks to the
 * debugger host through the EXI channel 2 debug device, using its status register, mailbox
 * and two alternating 4 KB buffers in the device's memory. */

#include <dolphin/os/OSInterrupt.h>

/* EXI channel 2 registers: [10] = channel status / chip select, [13] = control, [14] = immediate data. */
volatile u32 __DBEXIRegs[16] : 0xCC006800;
#define DB_EXI_REGS ((volatile u32 *)0xCC006800)
volatile u32 __PIRegsDB[12] : 0xCC003000;

#define DB_MAIL_MARKER     0x1F000000 /* top bits of a data-ready mail */
#define DB_SEND_BUFFER     0x1C000    /* device address of the target -> host buffers */
#define DB_RECV_BUFFER     0x1E000    /* device address of the host -> target buffers */
#define DB_BUFFER_SIZE     0x1000
#define DB_STATUS_MAIL_IN  1          /* status: the host has posted a mail */
#define DB_STATUS_BUSY     2          /* status: the host has not taken the last mail */

/* Counts the messages sent; its low bit picks the send buffer. */
static u8 SendCount = 0x80;

/* .sbss is laid out in reverse declaration order. */
static s8 EXIInputFlag;                       /* set when the host has data for us */
static u32 pEXIInputFlag;                     /* &EXIInputFlag, handed out by DBInitComm */
static s32 RecvDataLeng;                      /* length of the pending host message */
static s32 SendMailData;                      /* the last data-ready mail from the host */
void (*DBGCallback)(s16, void *);
void (*MTRCallback)(s32);

static s32 DBGEXIImm(void *buffer, s32 bytecounter, s32 wr);
static s32 DBGWrite(s32 address, s32 *buffer, s32 byteCount);
static s32 DBGRead(s32 address, s32 destination, s32 byteCount);
static s32 DBGReadStatus(s32 *status);
static s32 DBGReadMailbox(s32 *mail);
static void MWCallback(void);
static void DBGHandler(s32 interrupt, void *context);

/* Intentionally empty: the debugger connection needs no closing. */
void DBClose(void) {
}

/* Intentionally empty: the debugger connection needs no opening. */
void DBOpen(void) {
}

/* Sends `size` bytes to the debugger host: waits until the mailbox is free, writes the data into the
   alternating send buffer, posts the mail (0x1F marker, send count, length) and waits for completion. */
s32 DBWrite(void *data, u32 size) {
    u32 busyFlag, v, mail;
    s32 interrupts, err, cmd, off;
    interrupts=OSDisableInterrupts();
    do {
        __DBEXIRegs[10]=(__DBEXIRegs[10]&0x405)|0xC0;
        v=0x40000000; err=!DBGEXIImm(&v,2,1);
        while(__DBEXIRegs[13]&1){}
        err |= !DBGEXIImm(&busyFlag,4,0);
        while(__DBEXIRegs[13]&1){}
        __DBEXIRegs[10]&=0x405;
    } while(busyFlag&DB_STATUS_BUSY);
    SendCount++;
    if(SendCount&1) off=DB_BUFFER_SIZE; else off=0;
    cmd=off|DB_SEND_BUFFER;
    while(!DBGWrite(cmd,data,(size+3)&~3)){}
    do {
        __DBEXIRegs[10]=(__DBEXIRegs[10]&0x405)|0xC0;
        v=0x40000000; err=!DBGEXIImm(&v,2,1);
        while(__DBEXIRegs[13]&1){}
        err |= !DBGEXIImm(&busyFlag,4,0);
        while(__DBEXIRegs[13]&1){}
        __DBEXIRegs[10]&=0x405;
    } while(busyFlag&DB_STATUS_BUSY);
    mail=DB_MAIL_MARKER|(SendCount<<16)|size;
    do {
        __DBEXIRegs[10]=(__DBEXIRegs[10]&0x405)|0xC0;
        v=(mail&0x1FFFFFFF)|0xC0000000; err=!DBGEXIImm(&v,4,1);
        while(__DBEXIRegs[13]&1){}
        __DBEXIRegs[10]&=0x405;
    } while(err);
    do {
        do {
            __DBEXIRegs[10]=(__DBEXIRegs[10]&0x405)|0xC0;
            v=0x40000000; err=!DBGEXIImm(&v,2,1);
            while(__DBEXIRegs[13]&1){}
            err |= !DBGEXIImm(&busyFlag,4,0);
            while(__DBEXIRegs[13]&1){}
            __DBEXIRegs[10]&=0x405;
        } while(err);
    } while(busyFlag&DB_STATUS_BUSY);
    OSRestoreInterrupts(interrupts);
    return 0;
}

/* Reads `size` bytes (rounded up to 4) from the debugger's receive buffer into `dst`, then resets the receive state. */
s32 DBRead(s32 dst, s32 size) {
    s32 interrupts;
    s32 mailboxOffset;

    interrupts = OSDisableInterrupts();
    if (SendMailData & 0x10000) {
        mailboxOffset = DB_BUFFER_SIZE;
    } else {
        mailboxOffset = 0;
    }
    DBGRead(mailboxOffset + DB_RECV_BUFFER, dst, (size + 3) & 0xFFFFFFFC);
    RecvDataLeng = 0;
    EXIInputFlag = 0;
    OSRestoreInterrupts(interrupts);
    return 0;
}

/* Polls the debugger EXI mailbox for a pending host-to-target message; returns the received data length (0 if none). */
s32 DBQueryData(void) {
    s32 mail;
    s32 interrupts;

    EXIInputFlag = 0;
    if (RecvDataLeng == 0) {
        interrupts = OSDisableInterrupts();
        DBGReadStatus(&mail);
        if (mail & DB_STATUS_MAIL_IN) {
            DBGReadMailbox(&mail);
            mail &= 0x1FFFFFFF;
            if ((mail & DB_MAIL_MARKER) == DB_MAIL_MARKER) {
                SendMailData = mail;
                RecvDataLeng = mail & 0x7FFF;
                EXIInputFlag = 1;
            }
        }
        OSRestoreInterrupts(interrupts);
    }
    return RecvDataLeng;
}

/* Masks the debugger-related interrupts, installs the MW debugger callback and handler, then unmasks the EXI debug interrupt. */
void DBInitInterrupts(void) {
    __OSMaskInterrupts(0x18000);
    __OSMaskInterrupts(0x40);
    DBGCallback = (void (*)(s16, void *))MWCallback;
    __OSSetInterruptHandler(0x19, (__OSInterruptHandler)DBGHandler);
    __OSUnmaskInterrupts(0x40);
}

/* Sets up debugger communication: hands the caller a pointer to the EXI input
   flag, stores the MTR callback, and masks the debugger EXI interrupts. */
void DBInitComm(u32 *inputFlagPtr, void (*mtrCallback)(s32)) {
    s32 interrupts;

    interrupts = OSDisableInterrupts();
    pEXIInputFlag = (u32)&EXIInputFlag;
    *inputFlagPtr = pEXIInputFlag;
    MTRCallback = mtrCallback;
    __OSMaskInterrupts(0x18000);
    *(volatile u32 *)0xCC006828 = 0;
    OSRestoreInterrupts(interrupts);
}

/* Debugger (EXI) interrupt handler: acknowledges the PI interrupt and forwards to the registered callback. */
static void DBGHandler(s32 interrupt, void *context) {
    __PIRegsDB[0] = 0x1000;
    if (DBGCallback) {
        DBGCallback(interrupt, context);
    }
}

/* EXI callback: flags that input is available and forwards to the registered MTR callback, if any. */
static void MWCallback(void) {
    s8 inputReady = 1;
    EXIInputFlag = inputReady;
    if (MTRCallback) {
        MTRCallback(0);
    }
}

/* Chip-select helpers for the debug device (device v on channel 2). Each returns TRUE so the
   callers can fold them into their error flags. */
static inline BOOL DBGEXISelectDevB(u32 v) {
    u32 regs = __DBEXIRegs[10];
    regs &= 0x405;
    regs |= 0x80 | (v << 4);
    __DBEXIRegs[10] = regs;
    return TRUE;
}
static inline BOOL DBGEXISyncRegsB(void) {
    while (__DBEXIRegs[13] & 1) {}
    return TRUE;
}
static inline BOOL DBGEXIDeselectRegsB(void) {
    __DBEXIRegs[10] &= 0x405;
    return TRUE;
}

/* Reads the debugger's status word into *status. Returns 1 if every transfer succeeded, 0 otherwise. */
static s32 DBGReadStatus(s32 *status) {
    BOOL total = FALSE;
    u32 cmd;

    total |= !DBGEXISelectDevB(4);
    cmd = 0x40000000;
    total |= !DBGEXIImm(&cmd, 2, 1);
    total |= !DBGEXISyncRegsB();
    total |= !DBGEXIImm(status, 4, 0);
    total |= !DBGEXISyncRegsB();
    DBGEXIDeselectRegsB();
    return !total;
}

/* Sends a write command for device address `address`, then the payload word by word. Returns 1 on success. */
static s32 DBGWrite(s32 address, s32 *buffer, s32 byteCount) {
    BOOL failed = FALSE;
    s32 *source = buffer;
    u32 command;
    u32 value;

    failed |= !DBGEXISelectDevB(4);
    command = ((address << 8) & 0x01FFFC00) | 0xA0000000;
    failed |= !DBGEXIImm(&command, 4, 1);
    failed |= !DBGEXISyncRegsB();
    while (byteCount != 0) {
        value = *source++;
        failed |= !DBGEXIImm(&value, 4, 1);
        failed |= !DBGEXISyncRegsB();
        byteCount -= 4;
        if (byteCount < 0) {
            byteCount = 0;
        }
    }
    DBGEXIDeselectRegsB();
    return !failed;
}

/* Sends a read command for device address `address`, then reads the data word by word into `destination`. Returns 1 on success. */
static s32 DBGRead(s32 address, s32 destination, s32 byteCount) {
    BOOL failed = FALSE;
    u32 *dst = (u32 *)destination;
    u32 command;
    u32 value;

    failed |= !DBGEXISelectDevB(4);
    command = ((address << 8) & 0x01FFFC00) | 0x20000000;
    failed |= !DBGEXIImm(&command, 4, 1);
    failed |= !DBGEXISyncRegsB();
    while (byteCount != 0) {
        failed |= !DBGEXIImm(&value, 4, 0);
        failed |= !DBGEXISyncRegsB();
        *dst++ = value;
        byteCount -= 4;
        if (byteCount < 0) {
            byteCount = 0;
        }
    }
    DBGEXIDeselectRegsB();
    return !failed;
}

/* Reads the host's mailbox word into *mail. Returns 1 if every transfer succeeded, 0 otherwise. */
static s32 DBGReadMailbox(s32 *mail) {
    BOOL total = FALSE;
    u32 cmd;

    total |= !DBGEXISelectDevB(4);
    cmd = 0x60000000;
    total |= !DBGEXIImm(&cmd, 2, 1);
    total |= !DBGEXISyncRegsB();
    total |= !DBGEXIImm(mail, 4, 0);
    total |= !DBGEXISyncRegsB();
    DBGEXIDeselectRegsB();
    return !total;
}

/* One immediate EXI transfer of 1-4 bytes: wr != 0 writes buffer (big-endian packed into the
   data register), wr == 0 reads into buffer. Always returns 1. */
static s32 DBGEXIImm(void *buffer, s32 bytecounter, s32 wr) {
    u32 write = wr;
    u8 *tempPointer;
    u32 writeOutValue;
    int i;
    u32 *cr;

    if (write) {
        tempPointer = buffer;
        writeOutValue = 0;
        for (i = 0; i < bytecounter; i++) {
            u8 *temp = ((u8 *)buffer) + i;
            writeOutValue |= *temp << ((3 - i) << 3);
        }
        DB_EXI_REGS[14] = writeOutValue;
    }
    cr = (u32 *)DB_EXI_REGS;
    *(volatile u32 *)(cr += 13) = 1 | write << 2 | (bytecounter - 1) << 4;
    while (*(volatile u32 *)cr & 1) {
    }
    if (!write) {
        writeOutValue = DB_EXI_REGS[14];
        tempPointer = buffer;
        for (i = 0; i < bytecounter; i++) {
            *tempPointer++ = writeOutValue >> ((3 - i) << 3);
        }
    }
    return 1;
}
