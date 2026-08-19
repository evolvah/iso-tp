#ifndef ISOTP_H_
#define ISOTP_H_

#include <stdint.h>
#include <stdbool.h>

typedef uint8_t byte;
typedef unsigned int uint;

#define ISOTP_MAX_APPLICATION_MESSAGE_LENGTH 512
#define ISOTP_CANBUS_FRAME_SIZE 8
#define ISOTP_MAX_ISOTP_SINGLE_FRAME_PAYLOAD_LENGTH 7
#define ISOTP_MAX_ISOTP_FIRST_FRAME_PAYLOAD_LENGTH 6
#define ISOTP_MAX_ISOTP_CONSECUTIVE_FRAME_PAYLOAD_LENGTH 7

typedef struct {
    byte txBuff[ISOTP_CANBUS_FRAME_SIZE];
    byte rxBuff[ISOTP_MAX_APPLICATION_MESSAGE_LENGTH];

    bool bufferOverrun;
    uint rxBuffPosition;
    uint rxFrameCount;
    uint rxBytesToReceive;

    /* Flow control state (no threading in C prototype) */
    bool fcReceived;
    uint fcBlockSize;
    uint fcSeparationTimeMs;
    uint framesSentSinceFC;
} IsoTpContext;

/* Initialize context */
void isotp_init(IsoTpContext* ctx);

/* Clear context */
void isotp_clear(IsoTpContext* ctx);

/* Process an incoming CAN frame */
bool isotp_process_rx_frame(IsoTpContext* ctx, byte* src, uint len);

/* Transmit a message using the provided send_frame callback.
   send_frame(user, src, len)
*/
uint isotp_transmit(IsoTpContext* ctx, byte* src, uint len, void (*send_frame)(void* user, byte* src, uint len), void* user);

/* Fetch received message into dst (maxBytes). Returns number of bytes copied or 0 if none. */
uint isotp_fetch_message(IsoTpContext* ctx, byte* dst, uint maxBytes);

#endif
