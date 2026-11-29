/* GBA connectivity: JOYBOOTs the GBA client program on every port and runs the per-port link protocol. */
#include "common.h"
#include <dolphin/os.h>
#include <dolphin/gba.h>

/* This file was built with register save/restore done by lmw/stmw. */
#pragma use_lmw_stmw on

void *memset(void *dst, int c, u32 n);
int memcmp(const void *a, const void *b, u32 n);
void OSReport(const char *fmt, ...);
u32 SIProbe(s32 chan);
void GameSettings_GameBoyConnected(void);

/* <dolphin/dvd.h> */
typedef void (*DVDCallback)(s32 result, DVDFileInfo *fileInfo);
BOOL DVDOpen(const char *fileName, DVDFileInfo *fileInfo);
BOOL DVDClose(DVDFileInfo *fileInfo);
BOOL DVDReadAsyncPrio(DVDFileInfo *fileInfo, void *addr, s32 length, s32 offset, DVDCallback callback, s32 prio);
DVDDiskID *DVDGetCurrentDiskID(void);

#define SI_ERROR_UNKNOWN 0x0040
#define SI_GBA           0x00040000 /* SIProbe() type of a GBA on the port */

/* Per-port link states */
enum {
    GBA_STATE_JOYBOOT,        /* send the client program */
    GBA_STATE_BOOTING,        /* GBAJoyBootAsync running; JBCallback moves on */
    GBA_STATE_BOOTED,         /* check the boot result and the client's context */
    GBA_STATE_CONNECTED,      /* exchange pad data every frame */
    GBA_STATE_SETPORT,        /* send a fresh context */
    GBA_STATE_CONTEXT_DIFFER, /* tell the client its context is stale */
    GBA_STATE_RESET,
    GBA_STATE_REBOOT,         /* start waiting for the client to reboot */
    GBA_STATE_REBOOT_WAIT
};

/* Commands sent to the client (first byte of the word) */
#define FROMGC_REQUEST_PADDATA 0x10000000
#define FROMGC_SETPORT         0x30000000
#define FROMGC_CONTEXT_DIFFER  0x50000000
#define FROMGC_GET_CONTEXT     0x60000000
#define TOGC_PADDATA           0x20 /* first byte of the client's reply to FROMGC_REQUEST_PADDATA */

#define GBA_CLIENT_ID 0x41483845 /* "AH8E", sent by the booted client */

/* Status flags of a running client: both "program status" flags set. */
#define GBA_JSTAT_CLIENT (GBA_JSTAT_PSF1 | GBA_JSTAT_PSF0)

#define GBA_JOYBOOT_TIMEOUT_MS  4000
#define GBA_TRANSFER_TIMEOUT_MS 100
#define GBA_REBOOT_TIMEOUT_MS   500

/* GBA cartridge header inside the client image */
#define GBA_IMAGE_DISK_ID_OFFSET  0xAC /* game code */
#define GBA_IMAGE_CHECKSUM_OFFSET 0xBD /* complement check over 0xA0..0xBC */

/* Link context, kept by both sides: the client sends its copy back so a rebooted or
   swapped GBA can be told apart from one that is still in the same session (0x20 bytes). */
typedef struct GBAContext {
    u8 booted;      /* 0x00 */
    u8 port;        /* 0x01 */
    u8 setting;     /* 0x02 owned by the client */
    u8 valid;       /* 0x03 */
    s32 hostId;     /* 0x04 HostId of this boot of the game */
    u32 key;        /* 0x08 session key (a tick count) */
    s32 data;       /* 0x0C owned by the client */
    u8 pad10[0x10];
} GBAContext;

/* One controller port (0x74 bytes) */
typedef struct GBALink {
    s32 state;            /* 0x00 GBA_STATE_* */
    u8 status;            /* 0x04 GBA_JSTAT_* */
    u8 pad5[3];
    u8 *image;            /* 0x08 client program */
    s32 imageLength;      /* 0x0C */
    s32 bootResult;       /* 0x10 GBAJoyBootAsync result */
    GBAContext out;       /* 0x14 context sent to the client */
    GBAContext in;        /* 0x34 context read back from the client */
    u32 confirmedKey;     /* 0x54 key the client echoed back */
    u32 clientId;         /* 0x58 GBA_CLIENT_ID once the client has answered */
    s32 unk5C;            /* 0x5C */
    u32 portWord;         /* 0x60 port id, sent to every client */
    u32 replyWord;        /* 0x64 */
    s32 deviceType;       /* 0x68 SIProbe() result */
    u32 startTick;        /* 0x6C tick the current wait began */
    s32 replyOk;          /* 0x70 */
} GBALink;

/* Error messages, laid out back to back (0x430 bytes) */
typedef struct GBAErrorMessages {
    char joybootTimeout[0x20];
    char commBeforeCommand[0x44];
    char commCommand[0x54];
    char commBeforeRead[0x40];
    char commRead[0x3C];
    char commBeforeWrite[0x40];
    char commWrite[0x3C];
    char setportBeforeCommand[0x3C];
    char setportCommand[0x48];
    char setportBeforeWrite[0x3C];
    char setportWrite[0x38];
    char setportBeforeRead[0x3C];
    char setportRead[0x38];
    char differBeforeCommand[0x44];
    char differCommand[0x50];
    char differWait[0x48];
    char joyrebootTimeout[0x24];
    char unknownStatus[0x14];
} GBAErrorMessages;

static void GbaOpen__Fl(s32 chan);
static void JBCallback__Fll(s32 chan, s32 result);

extern s32 gLinkFinished;
extern s32 HostId;
/* Param is only declared inside each function until its definition below: with a file-scope
   declaration MWCC merges Param[chan] with the link pointers and allocates registers differently.
   It also fixes the .bss layout: this compiler lays .bss out in order of first use, and the first
   use of the file-scope objects is ClientImage in GBACloseCallback, then Param, then GBAfileInfo. */

/* Checks the context the client sent back against ours. A match (same session) goes back to
   GBA_STATE_CONNECTED; a fresh client gets a new context (GBA_STATE_SETPORT); a stale one is told
   so (GBA_STATE_CONTEXT_DIFFER) after the key exchange below, and a mismatch reboots it. */
static void GbaOpen__Fl(s32 chan) {
    extern GBALink Param[];
    u32 writeKey;
    u32 readKey;
    GBALink *link;
    u32 *key;
    u8 *setting;
    s32 *data;
    GBALink *connection;
    u8 savedSetting;
    s32 savedData;
    u32 last;
    s32 ok;
    s32 retry;
    s32 status;
    u8 *ps;
    u8 *st;
    GBAContext *in;
    GBAContext *out;

    ok = 0;
    retry = 0;
    link = &Param[chan];
    key = &link->out.key;
    last = link->in.key;
    link->in.key = link->out.key;
    if (link->in.booted == 0) {
        if (link->in.valid == 0) {
            /* Fresh client: build a new context around the values it chose */
            memset(&link->out, 0, sizeof(GBAContext));
            Param[chan].out.port = chan;
            Param[chan].out.valid = 1;
            Param[chan].out.hostId = HostId;
            Param[chan].out.setting = Param[chan].in.setting;
            Param[chan].out.data = Param[chan].in.data;
            Param[chan].confirmedKey = OSGetTick();
            *key = Param[chan].confirmedKey;
            link->state = GBA_STATE_SETPORT;
        } else {
            if (memcmp(&link->in, &link->out, sizeof(GBAContext)) == 0 &&
                (last == *key || last == Param[chan].confirmedKey)) {
                *key = last;
                ok = 1;
                Param[chan].confirmedKey = last;
            }
            if (ok == 0) {
                retry = 1;
                link->state = GBA_STATE_CONTEXT_DIFFER;
            }
        }
    } else {
        /* Same session: the client may have changed its own fields, take them over */
        in = &link->in;
        out = &link->out;
        savedSetting = in->setting;
        in->setting = out->setting;
        savedData = in->data;
        in->data = out->data;
        setting = &link->out.setting;
        data = &link->out.data;
        if (memcmp(in, out, sizeof(GBAContext)) == 0 &&
            (last == *key || last == Param[chan].confirmedKey)) {
            *key = last;
            ok = 1;
            Param[chan].confirmedKey = last;
            *setting = savedSetting;
            *data = savedData;
        }
        if (ok == 0) {
            link->state = GBA_STATE_REBOOT;
        }
    }
    if (ok == 0 && retry == 0) {
        return;
    }

    /* Key exchange: write the key and read it back */
    connection = (GBALink *)((u8 *)Param + chan * (s32)sizeof(GBALink));
    ps = &connection->status;
    /* st is rebuilt from the raw address on purpose: this exact form gives the original lbzu */
    if (GBAGetStatus(chan, ps) != 0 ||
        (st = (u8 *)((u32)Param + chan * (s32)sizeof(GBALink)), *(st += 4)) != GBA_JSTAT_CLIENT) {
        return;
    }
    if (retry != 0) {
        writeKey = last;
    } else {
        writeKey = OSGetTick();
        *key = writeKey;
    }
    if (GBAWrite(chan, (u8 *)&writeKey, ps) != 0 || (*st & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
        return;
    }
    if (GBAGetStatus(chan, ps) != 0 || *st != (GBA_JSTAT_CLIENT | GBA_JSTAT_SEND)) {
        return;
    }
    status = GBARead(chan, (u8 *)&readKey, ps);
    if (retry != 0 || status != 0 || writeKey != readKey || (*st & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
        return;
    }
    Param[chan].confirmedKey = writeKey;
    connection->state = GBA_STATE_CONNECTED;
}

const char g_gbaGameCode[] = "GHWE";
const char g_gbaSourceFile[] = "gba.c";
const GBAErrorMessages g_gbaErrorMessages = {
    "Timeout to JOYBOOT (chan=%d).\n",
    "GbaCommunication: An error occurred before to command (chan=%d).\n",
    "GbaCommunication: An error occurred to command 'FROMGC_REQUEST_PADDATA' (chan=%d).\n",
    "GbaCommunication: An error occurred before to read (chan=%d).\n",
    "GbaCommunication: An error occurred in reading (chan=%d).\n",
    "GbaCommunication: An error occurred before to write (chan=%d).\n",
    "GbaCommunication: An error occurred in writing (chan=%d).\n",
    "GbaSetport: An error occurred before to command (chan=%d).\n",
    "GbaSetport: An error occurred to command 'FROMGC_SETPORT' (chan=%d).\n",
    "GbaSetport: An error occurred before to write (chan=%d).\n",
    "GbaSetport: An error occurred in writing (chan=%d).\n",
    "GbaSetport: An error occurred before to read (chan=%d).\n",
    "GbaSetport: An error occurred in reading (chan=%d).\n",
    "GbaContextDiffer: An error occurred before to command (chan=%d).\n",
    "GbaSetport: An error occurred to command 'FROMGC_CONTEXT_DIFFER' (chan=%d).\n",
    "GbaContextDiffer: An error occurred in waiting to be done (chan=%d).\n",
    "Timeout to JOYREBOOT (chan=%d).\n",
    "Unkonwn status.\n",
};

/* Reads the client's id once it has booted. */
static inline s32 GbaReadClientId(s32 chan, u8 *ps, u32 *idp) {
    u32 id;

    if (GBAGetStatus(chan, ps) != 0 || *ps != (GBA_JSTAT_PSF1 | GBA_JSTAT_SEND)) {
        return 0;
    }
    if (GBARead(chan, (u8 *)&id, ps) != 0) {
        return 0;
    }
    if (id == GBA_CLIENT_ID) {
        *idp = id;
    } else {
        *idp = 0;
        return 0;
    }
    return 1;
}

/* Answers with the game code; the client then reports itself as running. */
static inline s32 GbaSendGameCode(s32 chan, u8 *ps) {
    u8 *st;

    if (GBAGetStatus(chan, ps) != 0 || *(st = ps) != GBA_JSTAT_PSF1) {
        return 0;
    }
    if (GBAWrite(chan, (u8 *)&g_gbaGameCode, ps) != 0) {
        return 0;
    }
    if (GBAGetStatus(chan, ps) != 0 || *st != GBA_JSTAT_CLIENT) {
        return 0;
    }
    if (*st == GBA_JSTAT_CLIENT) {
        gLinkFinished = 1;
        GameSettings_GameBoyConnected();
    }
    return 1;
}

/* Id check, game code, then reads the client's context into link->in. */
static inline s32 GbaJoyBootHandshake(s32 chan, GBALink *link, u8 *ps, u32 *idp) {
    u32 cmd;
    u8 *st;
    u32 i;
    u32 *buf;

    if (GbaReadClientId(chan, ps, idp) == 0) {
        return 0;
    }
    if (*idp != GBA_CLIENT_ID) {
        return 0;
    }
    if (GbaSendGameCode(chan, ps) == 0) {
        return 0;
    }
    cmd = FROMGC_GET_CONTEXT;
    if (GBAWrite(chan, (u8 *)&cmd, ps) != 0 || (*ps & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
        return 0;
    }
    buf = (u32 *)&link->in;
    st = &link->status;
    for (i = 0; i < sizeof(GBAContext); i += 4, buf++) {
        if (GBAGetStatus(chan, ps) != 0 || *st != (GBA_JSTAT_CLIENT | GBA_JSTAT_SEND)) {
            return 0;
        }
        if (GBARead(chan, (u8 *)buf, ps) != 0 || (*st & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
            return 0;
        }
    }
    return 1;
}

/* The same three steps, written against Param[chan].status (used after a reset). */
static inline s32 GbaReadClientIdP(s32 chan, u8 *ps, u32 *idp) {
    extern GBALink Param[];
    u32 id;

    if (GBAGetStatus(chan, ps) != 0 || Param[chan].status != (GBA_JSTAT_PSF1 | GBA_JSTAT_SEND)) {
        return 0;
    }
    if (GBARead(chan, (u8 *)&id, ps) != 0) {
        return 0;
    }
    if (id == GBA_CLIENT_ID) {
        *idp = id;
    } else {
        *idp = 0;
        return 0;
    }
    return 1;
}

static inline s32 GbaSendGameCodeP(s32 chan, u8 *ps, u8 *st) {
    if (GBAGetStatus(chan, ps) != 0 || *st != GBA_JSTAT_PSF1) {
        return 0;
    }
    if (GBAWrite(chan, (u8 *)&g_gbaGameCode, ps) != 0) {
        return 0;
    }
    if (GBAGetStatus(chan, ps) != 0 || *st != GBA_JSTAT_CLIENT) {
        return 0;
    }
    if (*st == GBA_JSTAT_CLIENT) {
        gLinkFinished = 1;
        GameSettings_GameBoyConnected();
    }
    return 1;
}

static inline s32 GbaJoyBootHandshakeP(s32 chan, GBALink *link, u8 *ps, u32 *idp) {
    extern GBALink Param[];
    u32 cmd;
    u8 *st;
    u32 *buf;
    u32 i;

    if (GbaReadClientIdP(chan, ps, idp) == 0) {
        return 0;
    }
    if (*idp != GBA_CLIENT_ID) {
        return 0;
    }
    if (GbaSendGameCodeP(chan, ps, &Param[chan].status) == 0) {
        return 0;
    }
    cmd = FROMGC_GET_CONTEXT;
    if (GBAWrite(chan, (u8 *)&cmd, ps) != 0 ||
        (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
        return 0;
    }
    buf = (u32 *)&link->in;
    st = &link->status;
    for (i = 0; i < sizeof(GBAContext); i += 4, buf++) {
        if (GBAGetStatus(chan, ps) != 0 || *st != (GBA_JSTAT_CLIENT | GBA_JSTAT_SEND)) {
            return 0;
        }
        if (GBARead(chan, (u8 *)buf, ps) != 0 || (*st & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
            return 0;
        }
    }
    return 1;
}

/* Boots the client again, or gives up on the port after GBA_JOYBOOT_TIMEOUT_MS. */
static inline void GbaJoyBootRetry(s32 chan) {
    extern GBALink Param[];
    if (OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_JOYBOOT_TIMEOUT_MS) {
        OSReport(g_gbaErrorMessages.joybootTimeout, chan);
        Param[chan].state = GBA_STATE_JOYBOOT;
        return;
    }
    Param[chan].state = GBA_STATE_BOOTING;
    GBAJoyBootAsync(chan, chan * 2, 2, Param[chan].image, Param[chan].imageLength, &Param[chan].status,
                    JBCallback__Fll);
}

/* GBAJoyBootAsync callback */
static void JBCallback__Fll(s32 chan, s32 result) {
    extern GBALink Param[];
    Param[chan].state = GBA_STATE_BOOTED;
    Param[chan].bootResult = result;
}

/* GBA_STATE_BOOTED: on success reset the client and do the handshake; if the boot state is
   unknown the client may already be running, so try the handshake directly. Otherwise reboot. */
static void GbaCheckJBResult__Fl(s32 chan) {
    extern GBALink Param[];
    u8 *status;
    u32 discard;
    GBALink *link = Param + chan;

    if (link->bootResult == GBA_READY) {
        status = &link->status;
        if (GBAReset(chan, status) == 0) {
            memset(&Param[chan].out, 0, sizeof(GBAContext));
            Param[chan].out.booted = 1;
            Param[chan].out.port = chan;
            Param[chan].out.valid = 1;
            Param[chan].out.hostId = HostId;
            Param[chan].clientId = 0;
            if (GbaJoyBootHandshakeP(chan, link, status, &Param[chan].clientId) != 0) {
                GbaOpen__Fl(chan);
            }
        }
        return;
    }
    if (link->bootResult == GBA_JOYBOOT_UNKNOWN_STATE) {
        status = &link->status;
        if ((link->status & (GBA_JSTAT_SEND | GBA_JSTAT_RECV)) == (GBA_JSTAT_SEND | GBA_JSTAT_RECV)) {
            if ((link->status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_PSF0) {
                GBARead(chan, (u8 *)&discard, status);
            }
        } else {
            if (GbaJoyBootHandshake(chan, link, status, &Param[chan].clientId) != 0) {
                GbaOpen__Fl(chan);
                return;
            }
        }
    }
    GbaJoyBootRetry(chan);
}

/* GBA_STATE_CONNECTED: requests the client's pad data, then sends it the port words of all
   four ports. Any error or timeout drops the port back to GBA_STATE_JOYBOOT. */
static void GbaCommunication__Fl(s32 chan) {
    extern GBALink Param[];
    const GBAErrorMessages *msg = &g_gbaErrorMessages;
    u32 cmd;
    s32 i;

    Param[chan].startTick = OSGetTick();
    do {
        if (GBAGetStatus(chan, &Param[chan].status) != 0 ||
            (Param[chan].status & ~GBA_JSTAT_RECV) != GBA_JSTAT_CLIENT ||
            OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_TRANSFER_TIMEOUT_MS) {
            OSReport(msg->commBeforeCommand, chan);
            Param[chan].state = GBA_STATE_JOYBOOT;
            return;
        }
    } while (Param[chan].status != GBA_JSTAT_CLIENT);
    cmd = FROMGC_REQUEST_PADDATA;
    if (GBAWrite(chan, (u8 *)&cmd, &Param[chan].status) != 0 ||
        (Param[chan].status & ~GBA_JSTAT_RECV) != GBA_JSTAT_CLIENT) {
        OSReport(msg->commCommand, chan);
        Param[chan].state = GBA_STATE_JOYBOOT;
        return;
    }

    Param[chan].startTick = OSGetTick();
    do {
        if (GBAGetStatus(chan, &Param[chan].status) != 0 ||
            (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT ||
            OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_TRANSFER_TIMEOUT_MS) {
            OSReport(msg->commBeforeRead, chan);
            Param[chan].state = GBA_STATE_JOYBOOT;
            return;
        }
    } while ((Param[chan].status & (GBA_JSTAT_SEND | GBA_JSTAT_RECV)) != GBA_JSTAT_SEND);
    Param[chan].replyOk = 0;
    if (GBARead(chan, (u8 *)&Param[chan].replyWord, &Param[chan].status) != 0 ||
        (Param[chan].replyWord >> 24) != TOGC_PADDATA ||
        (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
        OSReport(msg->commRead, chan);
        Param[chan].state = GBA_STATE_JOYBOOT;
        return;
    }
    Param[chan].replyOk = 1;

    for (i = 0; i < GBA_MAX_CHAN; i++) {
        Param[chan].startTick = OSGetTick();
        do {
            if (GBAGetStatus(chan, &Param[chan].status) != 0 ||
                (Param[chan].status & ~GBA_JSTAT_RECV) != GBA_JSTAT_CLIENT ||
                OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_TRANSFER_TIMEOUT_MS) {
                OSReport(msg->commBeforeWrite, chan);
                Param[chan].state = GBA_STATE_JOYBOOT;
                return;
            }
        } while (Param[chan].status != GBA_JSTAT_CLIENT);
        /* Param[i], not Param[chan]: every client learns the words of all four ports */
        if (GBAWrite(chan, (u8 *)&Param[i].portWord, &Param[chan].status) != 0 ||
            (Param[chan].status & ~GBA_JSTAT_RECV) != GBA_JSTAT_CLIENT) {
            OSReport(msg->commWrite, chan);
            Param[chan].state = GBA_STATE_JOYBOOT;
            return;
        }
    }
}

/* GBA_STATE_SETPORT: sends our context to the client and reads its copy back.
   Ends in GBA_STATE_CONNECTED, or GBA_STATE_JOYBOOT on any error or timeout. */
static void GbaSetport__Fl(s32 chan) {
    extern GBALink Param[];
    const GBAErrorMessages *msg = &g_gbaErrorMessages;
    u32 cmd;
    u32 i;

    Param[chan].startTick = OSGetTick();
    do {
        if (GBAGetStatus(chan, &Param[chan].status) != 0 ||
            (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT ||
            OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_TRANSFER_TIMEOUT_MS) {
            OSReport(msg->setportBeforeCommand, chan);
            Param[chan].state = GBA_STATE_JOYBOOT;
            return;
        }
    } while (Param[chan].status & GBA_JSTAT_RECV);
    cmd = FROMGC_SETPORT;
    if (GBAWrite(chan, (u8 *)&cmd, &Param[chan].status) != 0 ||
        (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
        OSReport(msg->setportCommand, chan);
        Param[chan].state = GBA_STATE_JOYBOOT;
        return;
    }

    for (i = 0; i < sizeof(GBAContext); i += 4) {
        Param[chan].startTick = OSGetTick();
        do {
            if (GBAGetStatus(chan, &Param[chan].status) != 0 ||
                (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT ||
                OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_TRANSFER_TIMEOUT_MS) {
                OSReport(msg->setportBeforeWrite, chan);
                Param[chan].state = GBA_STATE_JOYBOOT;
                return;
            }
        } while (Param[chan].status & GBA_JSTAT_RECV);
        if (GBAWrite(chan, (u8 *)&Param[chan].out + i, &Param[chan].status) != 0 ||
            (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
            OSReport(msg->setportWrite, chan);
            Param[chan].state = GBA_STATE_JOYBOOT;
            return;
        }
    }

    for (i = 0; i < sizeof(GBAContext); i += 4) {
        Param[chan].startTick = OSGetTick();
        do {
            if (GBAGetStatus(chan, &Param[chan].status) != 0 ||
                (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT ||
                OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_TRANSFER_TIMEOUT_MS) {
                OSReport(msg->setportBeforeRead, chan);
                Param[chan].state = GBA_STATE_JOYBOOT;
                return;
            }
        } while (!(Param[chan].status & GBA_JSTAT_SEND));
        if (GBARead(chan, (u8 *)&Param[chan].in + i, &Param[chan].status) != 0 ||
            (Param[chan].status & GBA_JSTAT_FLAGS_MASK) != GBA_JSTAT_CLIENT) {
            OSReport(msg->setportRead, chan);
            Param[chan].state = GBA_STATE_JOYBOOT;
            return;
        }
    }
    Param[chan].state = GBA_STATE_CONNECTED;
}

/* Per-frame link state machine: probes every port and runs its current state. */
static void GbaProc__Fv(void) {
    extern GBALink Param[];
    s32 chan;
    u32 cmd;
    u8 percent;
    const GBAErrorMessages *msg = &g_gbaErrorMessages;

    for (chan = 0; chan < GBA_MAX_CHAN; chan++) {
        if (Param[chan].state == GBA_STATE_CONNECTED) {
            Param[chan].replyOk = 0;
        } else if (Param[chan].state == GBA_STATE_JOYBOOT) {
            /* Don't probe the port while a JOYBOOT is still sending */
            if (GBAGetProcessStatus(chan, &percent) != GBA_BUSY) {
                Param[chan].deviceType = SIProbe(chan);
            }
        }
        if (Param[chan].deviceType != SI_GBA) {
            Param[chan].state = GBA_STATE_JOYBOOT;
            continue;
        }
        switch (Param[chan].state) {
        case GBA_STATE_JOYBOOT:
            Param[chan].clientId = 0;
            if (GBAGetStatus(chan, &Param[chan].status) == 0) {
                Param[chan].startTick = OSGetTick();
                Param[chan].state = GBA_STATE_BOOTING;
                GBAJoyBootAsync(chan, chan * 2, 2, Param[chan].image, Param[chan].imageLength,
                                &Param[chan].status, JBCallback__Fll);
            }
            break;
        case GBA_STATE_BOOTING:
            break;
        case GBA_STATE_BOOTED:
            GbaCheckJBResult__Fl(chan);
            break;
        case GBA_STATE_CONNECTED:
            GbaCommunication__Fl(chan);
            break;
        case GBA_STATE_SETPORT:
            GbaSetport__Fl(chan);
            break;
        case GBA_STATE_CONTEXT_DIFFER:
            Param[chan].startTick = OSGetTick();
            do {
                if (GBAGetStatus(chan, &Param[chan].status) != 0 ||
                    OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_TRANSFER_TIMEOUT_MS) {
                    OSReport(msg->differBeforeCommand, chan);
                    Param[chan].state = GBA_STATE_JOYBOOT;
                    goto next;
                }
            } while (Param[chan].status & GBA_JSTAT_RECV);
            cmd = FROMGC_CONTEXT_DIFFER;
            if (GBAWrite(chan, (u8 *)&cmd, &Param[chan].status) != 0) {
                OSReport(msg->differCommand, chan);
                Param[chan].state = GBA_STATE_JOYBOOT;
                goto next;
            }
            Param[chan].startTick = OSGetTick();
            do {
                if (GBAGetStatus(chan, &Param[chan].status) != 0 ||
                    OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_TRANSFER_TIMEOUT_MS) {
                    OSReport(msg->differWait, chan);
                    Param[chan].state = GBA_STATE_JOYBOOT;
                    goto next;
                }
            } while (Param[chan].status & GBA_JSTAT_RECV);
            Param[chan].state = GBA_STATE_JOYBOOT;
            break;
        case GBA_STATE_RESET:
            GBAReset(chan, &Param[chan].status);
            Param[chan].state = GBA_STATE_JOYBOOT;
            break;
        case GBA_STATE_REBOOT:
            Param[chan].startTick = OSGetTick();
            Param[chan].state = GBA_STATE_REBOOT_WAIT;
            /* fall through */
        case GBA_STATE_REBOOT_WAIT:
            if (GBAReset(chan, &Param[chan].status) != 0) {
                Param[chan].state = GBA_STATE_JOYBOOT;
                break;
            }
            if (OSGetTick() - Param[chan].startTick > (OS_TIMER_CLOCK / 1000) * GBA_REBOOT_TIMEOUT_MS) {
                OSReport(msg->joyrebootTimeout, chan);
                Param[chan].state = GBA_STATE_JOYBOOT;
            }
            break;
        default:
            OSPanic(g_gbaSourceFile, 726, msg->unknownStatus);
            break;
        }
    next:;
    }
}

/* Defined here, after the functions that only use Param through local declarations (see above).
   .sbss comes out in reverse definition order. */
DVDFileInfo GBAfileInfo;
GBALink Param[GBA_MAX_CHAN];
u8 ClientImage[GBA_JOYBOOT_PROGRAM_SIZE_MAX];
s32 gLinkFinished;
DVDDiskID *DiskId;
s32 HostId;
s32 ImageSize;
const char GBAClientImagePath[] = "client_thread.bin";

/* Complement check of a GBA cartridge header */
static inline s32 GbaHeaderChecksum(u8 *image) {
    s32 sum = 0xE7;
    s32 i;
    for (i = 0xA0; i < 0xBD; i++) {
        sum -= image[i];
    }
    return sum;
}

/* Resets every port and builds its port word: 0x40 + port, two bytes that tell the four
   ports apart, and a checksum byte over them. */
static inline void GbaInitLinks(GBALink *link, u8 *image, s32 imageSize) {
    u32 mask;
    u32 bits;
    s32 crc;
    s32 chan;
    s32 k;

    for (chan = 0; chan < GBA_MAX_CHAN; chan++) {
        crc = 0;
        link->state = crc;
        link->deviceType = SI_ERROR_UNKNOWN;
        link->replyOk = crc;
        link->image = image;
        link->imageLength = imageSize;
        link->clientId = crc;
        link->unk5C = crc;
        link->portWord = (chan + 0x40) << 24;
        link->portWord |= ((chan % 2) ? 0xDF : 0) << 16;
        link->portWord |= ((chan / 2) ? 0x8F : 0) << 8;
        bits = link->portWord;
        bits = ((bits >> 16) & 0xFF) | (bits & 0xFF00);
        for (k = 0; k < 2; k++) {
            for (mask = 0x80; mask != 0; mask >>= 1) {
                crc *= 2;
                if (bits & mask) {
                    if (crc & 0x100) {
                        crc ^= 0xCC;
                    } else {
                        crc += 1;
                    }
                } else if (crc & 0x100) {
                    crc ^= 0xCD;
                }
            }
            bits >>= 8;
        }
        for (k = 0; k < 8; k++) {
            crc *= 2;
            if (crc & 0x100) {
                crc ^= 0xCD;
            }
        }
        link->portWord |= (u8)crc;
        link++;
    }
}

/* Client image loaded: stamp this boot's host id and the disc's game code into it,
   fix its header checksum, then set up the ports and the GBA library. */
void GBACloseCallback__FlP11DVDFileInfo(s32 result, DVDFileInfo *fileInfo) {
    DVDClose(fileInfo);
    DiskId = DVDGetCurrentDiskID();
    HostId = OSGetTick();
    *(s32 *)(ClientImage + GBA_JOYBOOT_BOOTPARAM_OFFSET) = HostId;
    *(s32 *)(ClientImage + GBA_IMAGE_DISK_ID_OFFSET) = *(s32 *)DiskId;
    ClientImage[GBA_IMAGE_CHECKSUM_OFFSET] = GbaHeaderChecksum(ClientImage);
    GbaInitLinks(Param, ClientImage, ImageSize);
    GBAInit();
}

/* Loads the GBA client program from disc; GBACloseCallback finishes the setup. */
void GBAConnectivityInit__Fv(void) {
    gLinkFinished = 0;
    DVDOpen(GBAClientImagePath, &GBAfileInfo);
    ImageSize = GBAfileInfo.length;
    DVDReadAsyncPrio(&GBAfileInfo, ClientImage, OSRoundUp32B(GBAfileInfo.length), 0,
                     GBACloseCallback__FlP11DVDFileInfo, 2);
}

void GBAConnectivityLoop__Fv(void) {
    GbaProc__Fv();
}
