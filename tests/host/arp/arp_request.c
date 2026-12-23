/* Host regression. Build from the repository root with GCC or MinGW-w64.
 * gcc -std=c99 -O2 -fwhole-program -fno-strict-aliasing -I. tests/host/arp/arp_request.c -o arp_request_test
 * Run ./arp_request_test on Linux or .\arp_request_test.exe on Windows.
 * Exit status zero means all checks passed.
 * One translation unit lets GCC discard the unrelated TNKernel dependencies.
 */
#include <assert.h>
#include "tnnet/tn_arp.c"

#ifdef NDEBUG
#error The test requires assertions
#endif

void bcopy(const void *src, void *dst, int length)
{
    memmove(dst, src, length);
}

void bzero(void *dst, int length)
{
    memset(dst, 0, length);
}

static TN_NET stack;
static TN_NETIF iface;
static TN_MBUF packet;
static unsigned char frame[128];
static int writes;
static int exhausted;

TN_MBUF *mb_get(TN_NET *net, int type, int wait, int tx)
{
    assert(net == &stack && type == MB_MID1 && wait == MB_NOWAIT && tx);
    packet.m_data = frame;
    return exhausted ? NULL : &packet;
}

static int capture(TN_NET *net, TN_NETIF *ni, TN_MBUF *mb)
{
    static const unsigned char broadcast[6] = {255, 255, 255, 255, 255, 255};
    static const unsigned char header[] = {8, 6, 0, 1, 8, 0, 6, 4, 0, 1};
    static const unsigned char addresses[] = {
        192, 0, 2, 1, 0, 0, 0, 0, 0, 0, 192, 0, 2, 2
    };
    assert(net == &stack && ni == &iface && mb == &packet);
    assert(mb->m_data == frame && mb->m_len == 42 && mb->m_tlen == 42);
    assert(memcmp(frame, broadcast, sizeof broadcast) == 0);
    assert(memcmp(frame + 6, ni->hw_addr, 6) == 0);
    assert(memcmp(frame + 12, header, sizeof header) == 0);
    assert(memcmp(frame + 22, ni->hw_addr, 6) == 0);
    assert(memcmp(frame + 28, addresses, sizeof addresses) == 0);
    ++writes;
    return 0;
}

int main(void)
{
    static const unsigned char macs[][6] = {
        {0x02, 0x11, 0x22, 0x33, 0x44, 0x55},
        {0x06, 0xab, 0xcd, 0xef, 0x00, 0x01}
    };
    iface.drv_wr = capture;
    iface.ip_addr.s__addr = htonl(0xc0000201u);
    memset(frame, 0xa5, sizeof frame);
    for (int i = 0; i < 2; ++i) {
        /* Reuse the same buffer after changing the interface address. */
        memcpy(iface.hw_addr, macs[i], sizeof iface.hw_addr);
        arp_request(&stack, &iface, htonl(0xc0000202u));
        assert(writes == i + 1);
    }
    exhausted = 1;
    arp_request(&stack, &iface, htonl(0xc0000202u));
    assert(writes == 2);
    return 0;
}
