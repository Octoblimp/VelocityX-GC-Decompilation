#ifndef DOLPHIN_TRK_H
#define DOLPHIN_TRK_H

/* MetroTRK (TRK_MINNOW_DOLPHIN): the CodeWarrior debugger nub linked into the game. */

#include "common.h"

#define TRK_MSG_BUFFER_SIZE 0x880 /* payload bytes per message buffer */
#define TRK_MSG_BUFFER_COUNT 3

/* Error codes */
#define TRK_ERR_NONE 0
#define TRK_ERR_NO_BUFFER 0x300
#define TRK_ERR_BUFFER_FULL 0x301
#define TRK_ERR_BUFFER_EMPTY 0x302
#define TRK_ERR_QUEUE_FULL 0x100
#define TRK_ERR_DISPATCH 0x500
#define TRK_ERR_INVALID_MEMORY 0x700
#define TRK_ERR_INVALID_REGISTER 0x701
#define TRK_ERR_MEMORY_FAULT 0x702
#define TRK_ERR_UNSUPPORTED 0x703
#define TRK_ERR_NO_REPLY 0x800

/* Message ACK byte and reply codes */
#define TRK_ACK 0x80
#define TRK_REPLY_NO_ERROR 0
#define TRK_REPLY_ERROR 1
#define TRK_REPLY_PACKET_SIZE 2
#define TRK_REPLY_CWDS_ERROR 3
#define TRK_REPLY_UNSUPPORTED_COMMAND 0x10
#define TRK_REPLY_PARAM_ERROR 0x11
#define TRK_REPLY_UNSUPPORTED_OPTION 0x12
#define TRK_REPLY_INVALID_MEMORY 0x13
#define TRK_REPLY_INVALID_REGISTER 0x14
#define TRK_REPLY_MEMORY_FAULT 0x15
#define TRK_REPLY_NOT_STOPPED 0x16
#define TRK_REPLY_OS_ERROR 0x20
#define TRK_REPLY_EXCEPTION_ERROR 0x21
#define TRK_REPLY_ACCESS_ERROR 0x22

/* Event types */
#define TRK_EVENT_NULL 0
#define TRK_EVENT_SHUTDOWN 1
#define TRK_EVENT_REQUEST 2
#define TRK_EVENT_BREAKPOINT 3
#define TRK_EVENT_EXCEPTION 4
#define TRK_EVENT_SUPPORT 5

/* One message buffer (0x890 bytes); gTRKMsgBufs holds three of them. */
typedef struct TRKBuffer {
    u32 mutex;                     /* 0x00 */
    s32 inUse;                     /* 0x04 */
    u32 length;                    /* 0x08 */
    u32 position;                  /* 0x0C */
    u8 data[TRK_MSG_BUFFER_SIZE];  /* 0x10 */
} TRKBuffer;

typedef struct TRKEvent {
    u8 type;      /* 0x00 */
    u8 pad_01[3];
    s32 eventId;  /* 0x04 */
    void *data;   /* 0x08: message buffer id, -1 when none */
} TRKEvent;

/* Two-slot ring buffer of pending events. */
typedef struct TRKEventQueue {
    s32 mutex;                     /* 0x00 */
    s32 count;                     /* 0x04 */
    s32 head;                      /* 0x08 */
    u8 events[0x24 - 0xC];         /* 0x0C: two 12-byte TRKEvent slots */
    s32 nextId;                    /* 0x24 */
} TRKEventQueue;

/* Debugger-side state of the stopped program (gTRKState). */
typedef struct TRKState {
    u32 gpr[32];           /* 0x00 */
    u32 lr;                /* 0x80 */
    u32 ctr;               /* 0x84 */
    u32 xer;               /* 0x88 */
    s32 msr;               /* 0x8C */
    u32 dar;               /* 0x90 */
    u32 dsisr;             /* 0x94 */
    s32 isStopped;         /* 0x98 */
    s32 inputActivated;    /* 0x9C */
    void *inputPendingPtr; /* 0xA0 */
} TRKState;

extern TRKState gTRKState;   /* targimpl.c (.bss) */
extern u8 gTRKCPUState[];    /* targimpl.c (.bss): saved registers, see targimpl.c for the layout */
extern u32 lc_base[];        /* dolphin_trk.c (.bss): locked-cache base address */

/* Data that other files read. */
extern s32 gTRKBigEndian;               /* nubinit.c */
extern u8 *gTRKInputPendingPtr;          /* serpoll.c */

/* mainloop.c */
void TRKNubMainLoop(void);

/* nubevent.c */
void TRKDestructEvent(TRKEvent *event);
void TRKConstructEvent(void *event, s32 type);
s32 TRKPostEvent(void *event);
s32 TRKGetNextEvent(TRKEvent *event);
s32 TRKInitializeEventQueue(void);

/* nubinit.c */
void TRKNubWelcome(void);
s32 TRKTerminateNub(void);
s32 TRKInitializeNub(void);

/* msg.c */
s32 TRKMessageSend(TRKBuffer *buf);

/* msgbuf.c */
s32 TRKReadBuffer_ui32(TRKBuffer *buf, u32 *dst, s32 count);
s32 TRKReadBuffer_ui8(TRKBuffer *buf, u8 *dst, s32 count);
s32 TRKReadBuffer1_ui64(TRKBuffer *buf, u8 *dst);
s32 TRKReadBuffer1_ui32(TRKBuffer *buf, u8 *dst);
s32 TRKReadBuffer1_ui16(TRKBuffer *buf, u8 *dst);
s32 TRKReadBuffer1_ui8(TRKBuffer *buf, u8 *dst);
s32 TRKAppendBuffer_ui32(TRKBuffer *buf, s32 *values, s32 count);
s32 TRKAppendBuffer_ui8(TRKBuffer *buf, u8 *src, s32 count);
s32 TRKAppendBuffer1_ui64(TRKBuffer *buf, s64 value);
s32 TRKAppendBuffer1_ui32(TRKBuffer *buf, s32 value);
s32 TRKAppendBuffer1_ui16(TRKBuffer *buf, u16 value);
s32 TRKReadBuffer(TRKBuffer *buf, void *dst, u32 size);
s32 TRKAppendBuffer(TRKBuffer *buf, u8 *src, s32 length);
s32 TRKSetBufferPosition(TRKBuffer *buf, s32 position);
void TRKResetBuffer(TRKBuffer *buf, u8 keepData);
void TRKReleaseBuffer(s32 id);
TRKBuffer *TRKGetBuffer(s32 id);
s32 TRKGetFreeBuffer(s32 *id, TRKBuffer **buf);
s32 TRKInitializeMessageBuffers(void);

/* serpoll.c */
s32 TRKTerminateSerialHandler(void);
s32 TRKInitializeSerialHandler(void);
void TRKProcessInput(s32 bufferId);
void TRKGetInput(void);
s32 TRKTestForPacket(void);

/* usr_put.c */
void usr_put_initialize(void);
int usr_puts_serial(const char *msg);

/* dispatch.c */
s32 TRKDispatchMessage(TRKBuffer *buf);
int TRKInitializeDispatcher(void);

/* msghndlr.c */
void TRKStandardACK(TRKBuffer *buf, u8 cmd, u8 err);
void SetTRKConnected(s32 connected);
s32 GetTRKConnected(void);

/* support.c */
s32 HandlePositionFileSupportRequest(s32 file, s32 *offset, u8 origin, u8 *ioResult);
s32 HandleCloseFileSupportRequest(s32 fileHandle, u8 *ioResult);
s32 HandleOpenFileSupportRequest(const char *path, u8 mode, s32 *fileHandle, u8 *ioResult);
s32 TRKRequestSend(TRKBuffer *buf, s32 *replyId, s32 minLength, s32 retries, s32 timeout);
s32 TRKSuppAccessFile(u32 file, u8 *data, u32 *size, u8 *ioResult, s32 needReply, s32 read);

/* mutex_TRK.c */
s32 TRKReleaseMutex(void *mutex);
s32 TRKAcquireMutex(void *mutex);
s32 TRKInitializeMutex(void *mutex);

/* notify.c */
s32 TRKDoNotifyStopped(u8 notifyCode);

/* flush_cache.c, mem_TRK.c */
void TRK_flush_cache(u32 addr, u32 length);
void TRK_memset(void *dst, s32 value, u32 n);
void TRK_memcpy(void *dst, void *src, u32 n);

/* targimpl.c */
s32 __TRK_get_MSR(void *unused);
void __TRK_set_MSR(u32 msr);
void TRKSwapAndGo(void);
s32 TRKTargetStop(void);
void TRKTargetSetStopped(s32 stopped);
s32 TRKTargetStopped(void);
s32 TRKTargetFlushCache(s32 options, u32 start, u32 end);
s32 TRKTargetSupportRequest(void);
s32 TRKTargetGetPC(void);
s32 TRKTargetStepOutOfRange(s32 start, s32 end, s32 stepOver);
s32 TRKTargetSingleStep(s32 count, s32 stepOver);
void TRKTargetAddExceptionInfo(TRKBuffer *buf);
void TRKTargetAddStopInfo(TRKBuffer *buf);
s32 TRKTargetInterrupt(TRKEvent *event);
void TRKPostInterruptEvent(void);
s32 TRKTargetCPUType(u8 *info);
s32 TRKTargetSupportMask(u8 *mask);
s32 TRKTargetVersions(u8 *versions);
s32 TRKTargetAccessDefault(u32 first, u32 last, TRKBuffer *buf, u32 *length, s32 read);
s32 TRKTargetAccessFP(u32 first, u32 last, TRKBuffer *buf, u32 *length, s32 read);
s32 TRKTargetAccessExtended1(u32 first, u32 last, TRKBuffer *buf, u32 *length, s32 read);
s32 TRKTargetAccessExtended2(u32 first, u32 last, TRKBuffer *buf, u32 *length, s32 read);
s32 TRKTargetAccessMemory(void *data, u32 start, void *length, s32 memorySpace, s32 read);
void TRKTargetSetInputPendingPtr(void *ptr);
s32 TRKValidMemory32(u32 addr, u32 length, u32 readWrite);

/* dolphin_trk.c */
s32 TRKInitializeTarget(void);
u32 TRKTargetTranslate(u32 addr);
void __TRK_reset(void);
void EnableMetroTRKInterrupts(void);

/* main_TRK.c */
void TRK_main(void);

/* mpc_7xx_603e.c */
s32 TRKTargetCPUMinorType(void);
void TRKSaveExtended1Block(void);
void TRKRestoreExtended1Block(void);

/* dolphin_trk_glue.c */
void TRKLoadContext(void *ctx, s32 exc);
void TRKUARTInterruptHandler(void);
void TRK_board_display(void *message);
void UnreserveEXI2Port(void);
void ReserveEXI2Port(void);
s32 TRKReadUARTPoll(u8 *out);
s32 WriteUART1(s8 byte);
s32 WriteUARTFlush(void);
void EnableEXI2Interrupts(void);
s32 TRKInitializeIntDrivenUART(s32 unused0, s32 unused1, s32 unused2, void *inputPendingPtr);
s32 InitMetroTRKCommTable(s32 transport);
void TRKEXICallBack(s32 chan, void *context);

/* targsupp.c: support traps (twui) for the debugger */
u8 TRKConsoleRequest(s32 command, s32 read, s32 *length, s32 buf); /* TRKAccessFile */
s32 TRKCloseFile(s32 command, s32 handle);

/* targcont.c */
s32 TRKTargetContinue(void);

/* target_options.c */
u8 GetUseSerialIO(void);
void SetUseSerialIO(u8 enable);

#endif
