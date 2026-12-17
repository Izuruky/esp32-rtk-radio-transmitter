#pragma once

#include <stddef.h>
#include <stdint.h>

namespace bridge {
constexpr size_t rxBytes = 4096;
constexpr size_t chunk = 128;

class Pipe {
    uint8_t data[chunk]{};
    size_t offset = 0;
    size_t length = 0;

    template<class Write>
    constexpr void flush(Write& write) {
        const int sent = write(data + offset, length - offset);
        if (sent > 0) offset += sent;
    }

public:
    constexpr bool pending() const { return offset < length; }

    template<class Read, class Write>
    constexpr void pump(Read read, Write write) {
        // Finish a short write before taking more input. Limit each turn to one new block.
        if (pending()) {
            flush(write);
            if (pending()) return;
        }
        offset = 0;
        length = read(data, chunk);
        if (length) flush(write);
    }
};
}
