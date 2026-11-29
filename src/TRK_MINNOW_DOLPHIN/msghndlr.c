/* MetroTRK: handlers for the debugger's commands (connect, read/write memory and registers, step, ...). */

#include <dolphin/trk.h>

#define TRK_OPTION_SERIAL_IO 1

/* Lives in .bss; declared in .data so it is addressed absolutely (see trk.h). */
extern s32 IsTRKConnected;

#pragma optimization_level 2

/* TRK "set option" command handler: reads (command, option, value) from the message
   buffer, applies the serial-IO option if option == 1, then sends an ack (or an
   error reply on a malformed message), retrying up to 3 times. */
void TRKDoSetOption(TRKBuffer *buf) {
    u8 command = 0;
    u8 option = 0;
    u8 value = 0;
    s32 err;
    s32 retries;
    u32 pos;

    TRKSetBufferPosition(buf, 0);
    err = TRKReadBuffer1_ui8(buf, &command);
    if (err == 0) {
        err = TRKReadBuffer1_ui8(buf, &option);
    }
    if (err == 0) {
        err = TRKReadBuffer1_ui8(buf, &value);
    }
    if (err != 0) {
        TRKResetBuffer(buf, 1);
        pos = buf->position;
        if (pos < TRK_MSG_BUFFER_SIZE) {
            buf->position = pos + 1;
            buf->data[pos] = TRK_ACK;
            buf->length += 1;
        }
        pos = buf->position;
        if (pos < TRK_MSG_BUFFER_SIZE) {
            buf->position = pos + 1;
            buf->data[pos] = 1;
            buf->length += 1;
        }
        retries = 3;
        do {
            err = TRKMessageSend(buf);
            retries--;
        } while (err != 0 && retries > 0);
    } else if (option == TRK_OPTION_SERIAL_IO) {
        SetUseSerialIO(value);
    }
    TRKResetBuffer(buf, 1);
    pos = buf->position;
    if (pos < TRK_MSG_BUFFER_SIZE) {
        buf->position = pos + 1;
        buf->data[pos] = TRK_ACK;
        buf->length += 1;
    }
    pos = buf->position;
    if (pos < TRK_MSG_BUFFER_SIZE) {
        buf->position = pos + 1;
        buf->data[pos] = 0;
        buf->length += 1;
    }
    retries = 3;
    do {
        err = TRKMessageSend(buf);
        retries--;
    } while (err != 0 && retries > 0);
}

void TRKDoStop(TRKBuffer *buf) {
    s32 result, retry;
    u8 status;

    /* Stop the target, reply with a status code, then send the stop
       event (0x80) and the status byte to the debugger. */
    switch (TRKTargetStop()) {
    case 0:
        status = 0;
        break;
    case 0x704:
        status = 0x21;
        break;
    case 0x705:
        status = 0x22;
        break;
    case 0x706:
        status = 0x20;
        break;
    default:
        status = 1;
        break;
    }
    TRKResetBuffer(buf, 1);
    if (buf->position < TRK_MSG_BUFFER_SIZE) {
        u32 n = buf->position;
        buf->position = n + 1;
        buf->data[n] = TRK_ACK;
        buf->length++;
    }
    if (buf->position < TRK_MSG_BUFFER_SIZE) {
        u32 n = buf->position;
        buf->position = n + 1;
        buf->data[n] = status;
        buf->length++;
    }
    retry = 3;
    do {
        result = TRKMessageSend(buf);
        retry--;
    } while (result && retry > 0);
}

void TRKDoStep(TRKBuffer *buf) {
    s32 result,retry; u32 start,end; u8 command,step;
    if(buf->length<3){TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=2;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);}
    else{TRKSetBufferPosition(buf,0);result=TRKReadBuffer1_ui8(buf,&command);if(result==0)result=TRKReadBuffer1_ui8(buf,&step);switch(step){
    case 0:case 0x10:
    if(result==0)result=TRKReadBuffer1_ui8(buf,(u8 *)&end);if(end<1){TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=0x11;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);}
    else if(TRKTargetStopped()==0){TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=0x16;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);}
    else{TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=0;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);if(result==0)TRKTargetSingleStep(end,step==0x10);}break;
    case 1:case 0x11:
    if(buf->length!=10){TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=2;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);}
    else{if(result==0)result=TRKReadBuffer1_ui32(buf,(u8 *)&start);if(result==0)result=TRKReadBuffer1_ui32(buf,(u8 *)&end);result=TRKTargetGetPC();if(result<start||result>end){TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=0x11;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);}
    else if(TRKTargetStopped()==0){TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=0x16;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);}
    else{TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=0;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);if(result==0)TRKTargetStepOutOfRange(start,end,step==0x11);}}break;
    default:TRKResetBuffer(buf,1);if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=TRK_ACK;buf->length++;}if(buf->position<TRK_MSG_BUFFER_SIZE){u32 n=buf->position;buf->position=n+1;buf->data[n]=0x12;buf->length++;}retry=3;do{result=TRKMessageSend(buf);retry--;}while(result&&retry>0);}}
}

/* Sends a "continue" reply (ACK 0x80 + status) to the host; if the target was
   stopped, status is 0 and the target is resumed once the message is sent. */
void TRKDoContinue(TRKBuffer *buf) {
    s32 err;
    s32 retries;
    u32 pos;

    if (TRKTargetStopped() == 0) {
        TRKResetBuffer(buf, 1);
        pos = buf->position;
        if (pos < TRK_MSG_BUFFER_SIZE) {
            buf->position = pos + 1;
            buf->data[pos] = TRK_ACK;
            buf->length += 1;
        }
        pos = buf->position;
        if (pos < TRK_MSG_BUFFER_SIZE) {
            buf->position = pos + 1;
            buf->data[pos] = 0x16;
            buf->length += 1;
        }
        retries = 3;
        do {
            err = TRKMessageSend(buf);
            retries--;
        } while (err != 0 && retries > 0);
    } else {
        TRKResetBuffer(buf, 1);
        pos = buf->position;
        if (pos < TRK_MSG_BUFFER_SIZE) {
            buf->position = pos + 1;
            buf->data[pos] = TRK_ACK;
            buf->length += 1;
        }
        pos = buf->position;
        if (pos < TRK_MSG_BUFFER_SIZE) {
            buf->position = pos + 1;
            buf->data[pos] = 0;
            buf->length += 1;
        }
        retries = 3;
        do {
            err = TRKMessageSend(buf);
            retries--;
        } while (err != 0 && retries > 0);
        if (err == 0) {
            TRKTargetContinue();
        }
    }
}

/* TRK debugger "flush cache" command: reads (options, start, end) from the request,
   flushes the range, and replies with an ack or an error code. */
void TRKDoFlushCache(void *request) {
    TRKBuffer *buf = (TRKBuffer *)request; /* taking it as void * changes register allocation */
    s32 retry, result;
    u8 command;
    u8 options;
    u32 start;
    u32 end;
    if (buf->length != 10) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 2; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    TRKSetBufferPosition(buf, 0);
    result = TRKReadBuffer1_ui8(buf, &command);
    if (result == 0) result = TRKReadBuffer1_ui8(buf, &options);
    if (result == 0) result = TRKReadBuffer1_ui32(buf, (u8 *)&start);
    if (result == 0) result = TRKReadBuffer1_ui32(buf, (u8 *)&end);
    if (start > end) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0x13; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    if (result == 0) result = TRKTargetFlushCache(options, start, end);
    if (result == 0) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
    }
    if (result != 0) {
        switch (result) {
        case 0x703: result = 0x12; break;
        default: result = 3; break;
        }
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = result; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    } else {
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    }
}

void TRKDoWriteRegisters(void *request) {
    TRKBuffer *buf = (TRKBuffer *)request; /* taking it as void * changes register allocation */
    s32 retry, result, err;
    u8 cmd;
    u8 type;
    u16 first;
    u16 last;
    u32 len;
    if (buf->length <= 6) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 2; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    TRKSetBufferPosition(buf, 0);
    err = TRKReadBuffer1_ui8(buf, &cmd);
    if (err == 0) err = TRKReadBuffer1_ui8(buf, &type);
    if (err == 0) err = TRKReadBuffer1_ui16(buf, (u8 *)&first);
    if (err == 0) TRKReadBuffer1_ui16(buf, (u8 *)&last);
    if (first > last) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0x14; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    switch (type) {
    case 0: result = TRKTargetAccessDefault(first, last, (TRKBuffer *)buf, &len, 0); break;
    case 1: result = TRKTargetAccessFP(first, last, (TRKBuffer *)buf, &len, 0); break;
    case 2: result = TRKTargetAccessExtended1(first, last, (TRKBuffer *)buf, &len, 0); break;
    case 3: result = TRKTargetAccessExtended2(first, last, (TRKBuffer *)buf, &len, 0); break;
    default: result = 0x703; break;
    }
    if (result == 0) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
    }
    if (result != 0) {
        switch (result) {
        case 0x703: result = 0x12; break;
        case 0x701: result = 0x14; break;
        case 0x302: result = 2; break;
        case 0x702: result = 0x15; break;
        case 0x704: result = 0x21; break;
        case 0x705: result = 0x22; break;
        case 0x706: result = 0x20; break;
        default: result = 3; break;
        }
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = result; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    } else {
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    }
}

/* TRK debugger command: read registers. Parses the request (options, first and last register), replies ACK and
   appends the registers of the requested kind (default, FP, extended 1/2) to the reply, or replies with an error code. */
void TRKDoReadRegisters(TRKBuffer *buf) {
    s32 retry, result, err, accessResult;
    u8 command;
    u8 options;
    u16 firstRegister;
    u16 lastRegister;
    u32 registersLength[1];
    if (buf->length != 6) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 2; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    TRKSetBufferPosition(buf, 0);
    err = TRKReadBuffer1_ui8(buf, &command);
    if (err == 0) err = TRKReadBuffer1_ui8(buf, &options);
    if (err == 0) err = TRKReadBuffer1_ui16(buf, (u8 *)&firstRegister);
    if (err == 0) err = TRKReadBuffer1_ui16(buf, (u8 *)&lastRegister);
    if (firstRegister > lastRegister) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0x14; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    if (err == 0) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
    }
    switch (options & 7) {
    case 0: accessResult = TRKTargetAccessDefault(firstRegister, lastRegister, buf, registersLength, 1); break;
    case 1: accessResult = TRKTargetAccessFP(firstRegister, lastRegister, buf, registersLength, 1); break;
    case 2: accessResult = TRKTargetAccessExtended1(firstRegister, lastRegister, buf, registersLength, 1); break;
    case 3: accessResult = TRKTargetAccessExtended2(firstRegister, lastRegister, buf, registersLength, 1); break;
    default: accessResult = 0x703; break;
    }
    if (accessResult != 0) {
        switch (accessResult) {
        case 0x703: result = 0x12; break;
        case 0x701: result = 0x14; break;
        case 0x702: result = 0x15; break;
        case 0x704: result = 0x21; break;
        case 0x705: result = 0x22; break;
        case 0x706: result = 0x20; break;
        default: result = 3; break;
        }
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = result; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    } else {
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    }
}

/* TRK debugger command: write target memory. Parses the request (options, length, address), writes the payload into target memory and sends an ACK or an error reply. */
void TRKDoWriteMemory(void *request) {
    TRKBuffer *buf = (TRKBuffer *)request; /* taking it as void * changes register allocation */
    s32 retry, result;
    u8 cmd;
    u8 options;
    u16 length;
    u32 addr;
    u8 data[0x800];
    u32 len;
    if ((u32)buf->length <= 8) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 2; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    TRKSetBufferPosition(buf, 0);
    result = TRKReadBuffer1_ui8(buf, &cmd);
    if (result == 0) result = TRKReadBuffer1_ui8(buf, &options);
    if (result == 0) result = TRKReadBuffer1_ui16(buf, (u8 *)&length);
    if (result == 0) result = TRKReadBuffer1_ui32(buf, (u8 *)&addr);
    if (options & 2) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0x12; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    if ((u32)buf->length != length + 8 || length > 0x800) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0x11; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        return;
    }
    if (result == 0) {
        len = length;
        result = TRKReadBuffer(buf, data, len);
        if (result == 0) {
            result = TRKTargetAccessMemory(data, addr, &len, ((options >> 3) & 1) ^ 1, 0);
        }
        length = len;
    }
    if (result == 0) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
    }
    if (result == 0) result = TRKAppendBuffer1_ui16(buf, length);
    if (result != 0) {
        switch (result) {
        case 0x702: result = 0x15; break;
        case 0x700: result = 0x13; break;
        case 0x704: result = 0x21; break;
        case 0x705: result = 0x22; break;
        case 0x706: result = 0x20; break;
        default: result = 3; break;
        }
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = result; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    } else {
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    }
}

/* TRK debugger command: reply with the target CPU type (7 version bytes), or an error reply on failure. */
void TRKDoCPUType(TRKBuffer *buf) {
    s32 retry, result;
    u8 cpuInfo[7];
    if (buf->length != 1) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 2; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    } else {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
        result = TRKTargetCPUType(cpuInfo);
        if (result == 0) {
            u8 d = cpuInfo[0];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = cpuInfo[1];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = cpuInfo[2];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = cpuInfo[3];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = cpuInfo[4];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = cpuInfo[5];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = cpuInfo[6];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result != 0) {
            TRKResetBuffer(buf, 1);
            if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
            if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 3; buf->length++; }
            retry = 3;
            do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        } else {
            retry = 3;
            do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        }
    }
}

/* TRK debugger handler: with a non-1 request, sends back the support-mask
   query reply (0x80, 2); otherwise replies with the target's 32-byte support
   mask, or an error packet (0x80, 3) if building it failed. */
void TRKDoSupportMask(TRKBuffer *buf) {
        s32 retry, result;
    u8 mask[32];
    if (buf->length != 1) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 2; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    } else {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
        result = TRKTargetSupportMask(mask);
        if (result == 0) result = TRKAppendBuffer(buf, mask, 0x20);
        if (result == 0) {
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = 2; buf->length++; }
        }
        if (result != 0) {
            TRKResetBuffer(buf, 1);
            if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
            if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 3; buf->length++; }
            retry = 3;
            do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        } else {
            retry = 3;
            do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        }
    }
}

/* TRK "versions" command handler: replies with the target's four version bytes
   (command 0x80 + status 0 on success, 2 for a bad request length, 3 on error),
   retrying the send up to three times. */
void TRKDoVersions(TRKBuffer *buf) {
    s32 retry, result;
    u8 ver[4];
    if ((u32)buf->length != 1) {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 2; buf->length++; }
        retry = 3;
        do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    } else {
        TRKResetBuffer(buf, 1);
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
        if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
        result = TRKTargetVersions(ver);
        if (result == 0) {
            u8 d = ver[0];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = ver[1];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = ver[2];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result == 0) {
            u8 d = ver[3];
            if (buf->position >= TRK_MSG_BUFFER_SIZE) result = 0x301;
            else { u32 n = buf->position; buf->position = n + 1; result = 0; buf->data[n] = d; buf->length++; }
        }
        if (result != 0) {
            TRKResetBuffer(buf, 1);
            if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
            if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 3; buf->length++; }
            retry = 3;
            do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        } else {
            retry = 3;
            do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
        }
    }
}

/* Resets the TRK message buffer and sends a reset packet (a 0x80 byte followed by a
 * 0 byte), retrying the send up to three times, then resets the TRK link. */
s32 TRKDoReset(TRKBuffer *buf) {
    s32 result, retry;
    TRKResetBuffer(buf, 1);
    if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
    if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
    retry = 3;
    do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    __TRK_reset();
    return 0;
}

s32 TRKDoDisconnect(TRKBuffer *buf) {
    s32 retry, result;
    s32 event[4];
    /* Marks TRK as disconnected, sends a disconnect message (a 0x80 then a 0x00 byte
       appended to the buffer), retries the send up to 3 times, and posts a
       disconnect event if the send succeeded. */
    IsTRKConnected = 0;
    TRKResetBuffer(buf, 1);
    if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
    if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
    retry = 3;
    do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    if (result == 0) {
        TRKConstructEvent(event, 1);
        TRKPostEvent(event);
    }
    return result;
}

/* Connects to the target: marks TRK as connected, then sends the connect message (0x80, then a 0x00 byte) with up to three attempts. */
s32 TRKDoConnect(TRKBuffer *buf) {
    s32 result, retry;
    IsTRKConnected = 1;
    TRKResetBuffer(buf, 1);
    if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
    if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0; buf->length++; }
    retry = 3;
    do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
    return result;
}

/* Answers an unsupported TRK command: resets the reply buffer, appends the
 * error code 0x80 and the reply code 0x10, then sends it, retrying up to three times. */
void TRKDoUnsupported(TRKBuffer *buf) {
    s32 result, retry;
    TRKResetBuffer(buf, 1);
    if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = TRK_ACK; buf->length++; }
    if (buf->position < TRK_MSG_BUFFER_SIZE) { u32 n = buf->position; buf->position = n + 1; buf->data[n] = 0x10; buf->length++; }
    retry = 3;
    do { result = TRKMessageSend(buf); retry--; } while (result && retry > 0);
}

/* Starts a TRK reply in buffer b with the command byte cmd and error code err,
 * then sends it, retrying up to three times while the send fails. */
void TRKStandardACK(TRKBuffer *b, u8 cmd, u8 err) {
    s32 tries;
    s32 result;
    TRKResetBuffer(b, 1);
    if (b->position < TRK_MSG_BUFFER_SIZE) {
        b->data[b->position++] = cmd;
        b->length++;
    }
    if (b->position < TRK_MSG_BUFFER_SIZE) {
        b->data[b->position++] = err;
        b->length++;
    }
    tries = 3;
    do {
        result = TRKMessageSend(b);
        tries--;
    } while (result != 0 && tries > 0);
}

/* Stores the TRK (debugger) connected flag; IsTRKConnected is the flag's symbol (it is also a function name). */
void SetTRKConnected(s32 connected) {
    IsTRKConnected = connected;
}

/* Returns the TRK (debugger) connection flag stored in IsTRKConnected. */
s32 GetTRKConnected(void) {
    return IsTRKConnected;
}
