#include "iso_tp.h"
#include <string.h>
#include <stdio.h>
#include <unistd.h> /* usleep */

void isotp_init(IsoTpContext* ctx) {
    if (!ctx) return;
    memset(ctx, 0, sizeof(*ctx));
}

void isotp_clear(IsoTpContext* ctx) {
    if (!ctx) return;
    memset(ctx->txBuff, 0, ISOTP_CANBUS_FRAME_SIZE);
    memset(ctx->rxBuff, 0, ISOTP_MAX_APPLICATION_MESSAGE_LENGTH);
    ctx->bufferOverrun = false;
    ctx->rxBuffPosition = 0;
    ctx->rxBytesToReceive = 0;
    ctx->rxFrameCount = 0;
    ctx->fcReceived = false;
    ctx->fcBlockSize = 0;
    ctx->fcSeparationTimeMs = 0;
    ctx->framesSentSinceFC = 0;
}

static uint encode_multi_frame(IsoTpContext* ctx, byte* src, uint len, void (*send_frame)(void* user, byte* src, uint len), void* user) {
    /* First Frame */
    ctx->txBuff[0] = 0x10 | ((len >> 8) & 0x0f);
    ctx->txBuff[1] = len & 0xff;
    memcpy(ctx->txBuff + 2, src, ISOTP_MAX_ISOTP_FIRST_FRAME_PAYLOAD_LENGTH);
    send_frame(user, ctx->txBuff, ISOTP_CANBUS_FRAME_SIZE);

    ctx->framesSentSinceFC = 0;
    ctx->fcReceived = false;

    /* If a receiver responds synchronously with FC via send_frame callback (common in tests), fcReceived will be set. */
    /* If not set, we fall back to default behavior (no BS/STmin).
       No active waiting loop here to keep MCU-friendly.
    */

    uint bytesEncoded = ISOTP_MAX_ISOTP_FIRST_FRAME_PAYLOAD_LENGTH;
    uint seqNo = 1;
    while (bytesEncoded < len) {
        if (ctx->fcBlockSize != 0 && ctx->framesSentSinceFC >= ctx->fcBlockSize) {
            /* Expect receiver to send another FC synchronously; if it doesn't, continue anyway */
            ctx->fcReceived = false;
            ctx->framesSentSinceFC = 0;
        }

        byte cf[ISOTP_CANBUS_FRAME_SIZE];
        memset(cf, 0, ISOTP_CANBUS_FRAME_SIZE);
        cf[0] = 0x20 | (seqNo & 0x0f);

        uint nextLen = len - bytesEncoded;
        if (nextLen > ISOTP_MAX_ISOTP_CONSECUTIVE_FRAME_PAYLOAD_LENGTH)
            nextLen = ISOTP_MAX_ISOTP_CONSECUTIVE_FRAME_PAYLOAD_LENGTH;

        memcpy(cf + 1, src + bytesEncoded, nextLen);
        send_frame(user, cf, ISOTP_CANBUS_FRAME_SIZE);

        ++seqNo;
        bytesEncoded += nextLen;

        ++ctx->framesSentSinceFC;

        if (ctx->fcSeparationTimeMs != 0) {
            usleep(ctx->fcSeparationTimeMs * 1000);
        }
    }

    return 0;
}

uint isotp_transmit(IsoTpContext* ctx, byte* src, uint len, void (*send_frame)(void* user, byte* src, uint len), void* user) {
    if (!ctx || !src || !send_frame) return 1;
    if (len == 0 || len > ISOTP_MAX_APPLICATION_MESSAGE_LENGTH) return 1;

    if (len > ISOTP_MAX_ISOTP_SINGLE_FRAME_PAYLOAD_LENGTH) {
        return encode_multi_frame(ctx, src, len, send_frame, user);
    }

    /* Single Frame */
    byte sf[ISOTP_CANBUS_FRAME_SIZE];
    memset(sf, 0, ISOTP_CANBUS_FRAME_SIZE);
    sf[0] = (byte)len;
    memcpy(sf + 1, src, len);
    send_frame(user, sf, ISOTP_CANBUS_FRAME_SIZE);

    return 0;
}

/* Incoming frame processing */
bool isotp_process_rx_frame(IsoTpContext* ctx, byte* src, uint len) {
    if (!ctx || !src) return false;
    if (len != ISOTP_CANBUS_FRAME_SIZE) return false;

    uint frameType = src[0] >> 4;
    switch (frameType) {
        case 0: /* Single Frame */
        {
            if (ctx->rxBuffPosition != 0) { ctx->bufferOverrun = true; return false; }
            ctx->rxBytesToReceive = 0;
            ctx->rxBuffPosition = src[0] & 0x0f;
            memcpy(ctx->rxBuff, src + 1, ctx->rxBuffPosition);
            return true;
        }
        case 1: /* First Frame */
        {
            if (ctx->rxBuffPosition != 0) { ctx->bufferOverrun = true; return false; }
            ctx->rxBytesToReceive = ((src[0] & 0x0f) << 8) | src[1];
            memcpy(ctx->rxBuff + ctx->rxBuffPosition, src + 2, ISOTP_MAX_ISOTP_FIRST_FRAME_PAYLOAD_LENGTH);
            ctx->rxBuffPosition = ISOTP_MAX_ISOTP_FIRST_FRAME_PAYLOAD_LENGTH;
            if (ctx->rxBytesToReceive >= ISOTP_MAX_ISOTP_FIRST_FRAME_PAYLOAD_LENGTH)
                ctx->rxBytesToReceive -= ISOTP_MAX_ISOTP_FIRST_FRAME_PAYLOAD_LENGTH;
            else ctx->rxBytesToReceive = 0;
            ctx->rxFrameCount = 1;
            return true;
        }
        case 2: /* Consecutive Frame */
        {
            if (ctx->bufferOverrun) return false;
            uint currSeq = src[0] & 0x0f;
            if ((ctx->rxFrameCount & 0x0f) != currSeq) return false;
            if (ctx->rxBytesToReceive == 0) return false;

            uint toRead = ISOTP_MAX_ISOTP_CONSECUTIVE_FRAME_PAYLOAD_LENGTH;
            if (ctx->rxBytesToReceive < toRead) toRead = ctx->rxBytesToReceive;
            memcpy(ctx->rxBuff + ctx->rxBuffPosition, src + 1, toRead);
            ctx->rxBuffPosition += toRead;
            ctx->rxBytesToReceive -= toRead;
            ++ctx->rxFrameCount;
            return true;
        }
        case 3: /* Flow Control */
        {
            uint flowStatus = src[0] & 0x0f;
            uint bs = src[1];
            uint stmin = src[2];
            uint stMs = 0;
            if (stmin <= 0x7f) stMs = stmin;
            else stMs = 0;

            ctx->fcBlockSize = bs;
            ctx->fcSeparationTimeMs = stMs;

            if (flowStatus == 0) { /* CTS */
                ctx->fcReceived = true;
                return true;
            } else if (flowStatus == 1) { /* WAIT */
                ctx->fcReceived = false;
                return true;
            } else {
                ctx->bufferOverrun = true;
                return false;
            }
        }
        default:
            return false;
    }
}

uint isotp_fetch_message(IsoTpContext* ctx, byte* dst, uint maxBytes) {
    if (!ctx || !dst) return 0;
    uint toCopy = (maxBytes < ctx->rxBuffPosition) ? maxBytes : ctx->rxBuffPosition;
    memcpy(dst, ctx->rxBuff, toCopy);
    ctx->bufferOverrun = false;
    ctx->rxBuffPosition = 0;
    ctx->rxBytesToReceive = 0;
    ctx->rxFrameCount = 0;
    return toCopy;
}
