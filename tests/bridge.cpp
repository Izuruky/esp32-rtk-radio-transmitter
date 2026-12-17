#include "../firmware/RadioTransmitter/SerialBridge.h"

// One millisecond per step at 115200 8N1, including fractional byte carry.
constexpr int wire(int ms) { return ms * 11520 / 1000; }

struct Link {
    bridge::Pipe pipe;
    int seed;
    int received = 0;
    int read = 0;
    int sent = 0;
    int fifo = 0;
    int shortWrites = 0;
    bool valid = true;

    constexpr explicit Link(int salt) : seed(salt) {}

    constexpr uint8_t pattern(int index) const {
        return uint8_t(index * 73 + (index >> 8) * 19 + seed);
    }

    constexpr void tick(int arriving, int drain) {
        received += arriving;
        if (received - read > int(bridge::rxBytes)) valid = false;
        fifo = drain > fifo ? 0 : fifo - drain;
    }

    constexpr void service(bool tail = false) {
        pipe.pump([&](uint8_t* data, size_t limit) {
            int available = received - read;
            if (!tail) available -= available % 32;
            const int n = available > int(limit) ? int(limit) : available;
            for (int i = 0; i < n; ++i) data[i] = pattern(read++);
            return size_t(n);
        }, [&](const uint8_t* data, size_t size) {
            const int room = 128 - fifo;
            const int n = room < int(size) ? room : int(size);
            if (n < int(size)) ++shortWrites;
            for (int i = 0; i < n; ++i) {
                if (data[i] != pattern(sent++)) valid = false;
            }
            fifo += n;
            return n;
        });
    }

    constexpr bool complete(int expected) const {
        return valid && received == expected && read == expected && sent == expected
            && !fifo && !pipe.pending();
    }
};

constexpr bool duplex(bool stalls) {
    Link radio(17), aux(211);
    int beforeStall = 0;
    for (int ms = 0; ms < 1300; ++ms) {
        const int rate = wire(ms + 1) - wire(ms);
        const int incoming = ms < 1000 ? rate : 0;
        radio.tick(incoming, stalls && ms >= 300 && ms < 450 ? 0 : rate);
        aux.tick(incoming, stalls && ms >= 600 && ms < 670 ? 0 : rate);
        if (stalls && ms >= 100 && ms < 150) continue;
        radio.service(ms >= 1000);
        aux.service(ms >= 1000);
        if (ms == 299) beforeStall = aux.sent;
        if (stalls && ms == 449 && aux.sent - beforeStall < wire(150) - 32) return false;
    }
    return radio.complete(11520) && aux.complete(11520)
        && (!stalls || (radio.shortWrites && aux.shortWrites));
}

constexpr bool bursts() {
    Link radio(0), aux(91);
    for (int ms = 0; ms < 800; ++ms) {
        const bool burst = ms % 200 == 0;
        const int rate = wire(ms + 1) - wire(ms);
        radio.tick(burst ? 576 : 0, rate);
        aux.tick(burst ? 1728 : 0, rate);
        radio.service(true);
        aux.service(true);
    }
    return radio.complete(2304) && aux.complete(6912);
}

static_assert(wire(50) == 576);
static_assert(duplex(false), "full duplex");
static_assert(duplex(true), "partial writes and independent stalls");
static_assert(bursts(), "simultaneous bursts");
