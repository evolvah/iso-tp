#include <stdlib.h>
#include <stdio.h>
#include <assert.h>

#include "IsoTpBuffer.h"
#include "CanBusSenderFramePrinter.h"

// A simple bi-directional link used by tests to forward frames from a sender
// to a target IsoTpBuffer, and optionally inject a Flow Control (FC) frame
// back to the original sender when a First Frame is observed.
class TestLink : public CanBusSender {
public:
    IsoTpBuffer& targetRx;    // where frames are delivered
    IsoTpBuffer& peerTx;      // where FC frames are sent back
    bool injectFc;
    uint  bs;
    uint  stmin;

    TestLink(IsoTpBuffer& targetRx_, IsoTpBuffer& peerTx_, bool injectFc_ = false, uint bs_ = 0, uint stmin_ = 0)
    : targetRx(targetRx_), peerTx(peerTx_), injectFc(injectFc_), bs(bs_), stmin(stmin_) {}

    virtual void SendFrame(byte* src, uint len) {
        // deliver to the receiver side
        targetRx.ProcessRxFrame(src, len);

        // if it's a First Frame and injection is enabled, craft and send a Flow Control
        uint frameType = src[0] >> 4;
        if (injectFc && frameType == 1) {
            byte fc[8];
            for (int i = 0; i < 8; ++i) fc[i] = 0;
            fc[0] = 0x30 | 0x0; // Flow Control, status = CTS (0)
            fc[1] = (byte)(bs & 0xff);
            fc[2] = (byte)(stmin & 0xff);
            peerTx.ProcessRxFrame(fc, 8);
        }
    }
};

// Reuse existing forwarder which simply forwards to a single buffer (loopback)
#include "CanBusSenderFrameForwarder.h"

void test_single_frame() {
    IsoTpBuffer tx;
    IsoTpBuffer rx;
    CanBusSenderFrameForwarder forwarder(rx);

    byte data[7];
    for (uint i = 0; i < 7; ++i) data[i] = (byte)(i + 1);

    int rc = tx.TransmitMessage(data, 7, forwarder);
    assert(rc == 0);

    byte out[64];
    uint got = rx.FetchMessage(out, 64);
    assert(got == 7);
    for (uint i = 0; i < got; ++i) assert(out[i] == data[i]);
    printf("test_single_frame passed\n");
}

void test_multi_frame_no_fc() {
    IsoTpBuffer tx;
    IsoTpBuffer rx;
    CanBusSenderFrameForwarder forwarder(rx);

    const uint N = 20;
    byte* data = new byte[N];
    for (uint i = 0; i < N; ++i) data[i] = (byte)(i & 0xff);

    int rc = tx.TransmitMessage(data, N, forwarder);
    assert(rc == 0);

    byte out[512];
    uint got = rx.FetchMessage(out, 512);
    assert(got == N);
    for (uint i = 0; i < got; ++i) assert(out[i] == data[i]);
    delete [] data;
    printf("test_multi_frame_no_fc passed\n");
}

void test_multi_frame_with_fc() {
    IsoTpBuffer tx;
    IsoTpBuffer rx;

    // Link that forwards tx->rx and injects FC back to tx when it sees FF
    TestLink link(rx, tx, true, 2, 10); // BS=2, STmin=10ms

    const uint N = 30;
    byte* data = new byte[N];
    for (uint i = 0; i < N; ++i) data[i] = (byte)((i + 5) & 0xff);

    int rc = tx.TransmitMessage(data, N, link);
    assert(rc == 0);

    byte out[512];
    uint got = rx.FetchMessage(out, 512);
    assert(got == N);
    for (uint i = 0; i < got; ++i) assert(out[i] == data[i]);
    delete [] data;
    printf("test_multi_frame_with_fc passed\n");
}

int main() {
    test_single_frame();
    test_multi_frame_no_fc();
    test_multi_frame_with_fc();
    printf("All unit tests passed.\n");
    return 0;
}
