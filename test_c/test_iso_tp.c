#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "../src_c/iso_tp.h"

/* send callback that forwards frames to a receiver context, optionally inject FC back */
typedef struct {
    IsoTpContext* target; /* receiver */
    IsoTpContext* peer;   /* original sender context to receive FC */
    int inject_fc;
    uint bs;
    uint stmin;
} Forwarder;

void forward_send(void* user, byte* src, uint len) {
    Forwarder* f = (Forwarder*)user;
    /* deliver to target */
    isotp_process_rx_frame(f->target, src, len);

    uint frameType = src[0] >> 4;
    if (f->inject_fc && frameType == 1) {
        byte fc[8];
        memset(fc, 0, 8);
        fc[0] = 0x30 | 0x0; /* FC CTS */
        fc[1] = (byte)(f->bs & 0xff);
        fc[2] = (byte)(f->stmin & 0xff);
        /* send FC back to peer (synchronous) */
        isotp_process_rx_frame(f->peer, fc, 8);
    }
}

void test_single_frame() {
    IsoTpContext tx, rx;
    isotp_init(&tx);
    isotp_init(&rx);

    Forwarder fw = { .target = &rx, .peer = &tx, .inject_fc = 0 };

    byte data[7];
    for (uint i = 0; i < 7; ++i) data[i] = (byte)(i + 1);

    int rc = isotp_transmit(&tx, data, 7, forward_send, &fw);
    assert(rc == 0);

    byte out[64];
    uint got = isotp_fetch_message(&rx, out, 64);
    assert(got == 7);
    for (uint i = 0; i < got; ++i) assert(out[i] == data[i]);
    printf("C test_single_frame passed\n");
}

void test_multi_frame_no_fc() {
    IsoTpContext tx, rx;
    isotp_init(&tx);
    isotp_init(&rx);

    Forwarder fw = { .target = &rx, .peer = &tx, .inject_fc = 0 };

    const uint N = 20;
    byte* data = malloc(N);
    for (uint i = 0; i < N; ++i) data[i] = (byte)(i & 0xff);

    int rc = isotp_transmit(&tx, data, N, forward_send, &fw);
    assert(rc == 0);

    byte out[512];
    uint got = isotp_fetch_message(&rx, out, 512);
    assert(got == N);
    for (uint i = 0; i < got; ++i) assert(out[i] == data[i]);
    free(data);
    printf("C test_multi_frame_no_fc passed\n");
}

void test_multi_frame_with_fc() {
    IsoTpContext tx, rx;
    isotp_init(&tx);
    isotp_init(&rx);

    Forwarder fw = { .target = &rx, .peer = &tx, .inject_fc = 1, .bs = 2, .stmin = 1 };

    const uint N = 30;
    byte* data = malloc(N);
    for (uint i = 0; i < N; ++i) data[i] = (byte)((i + 5) & 0xff);

    int rc = isotp_transmit(&tx, data, N, forward_send, &fw);
    assert(rc == 0);

    byte out[512];
    uint got = isotp_fetch_message(&rx, out, 512);
    assert(got == N);
    for (uint i = 0; i < got; ++i) assert(out[i] == data[i]);
    free(data);
    printf("C test_multi_frame_with_fc passed\n");
}

int main() {
    test_single_frame();
    test_multi_frame_no_fc();
    test_multi_frame_with_fc();
    printf("All C unit tests passed.\n");
    return 0;
}
