#pragma once

#include <stdint.h>

namespace board {
struct SerialPins {
    int8_t rx = -1;
    int8_t tx = -1;

    constexpr bool enabled() const { return rx >= 0 && tx >= 0; }
    constexpr bool valid() const {
        return (rx == -1 && tx == -1) || (enabled() && rx != tx && rx <= 39 && tx <= 33);
    }
};

// Assign {RX, TX} after PCB layout. Empty pairs keep the port disabled.
constexpr SerialPins radio{};
constexpr SerialPins auxiliary{};
static_assert(radio.valid() && auxiliary.valid(), "Check UART pin pairs");
constexpr uint8_t mode = 25;
constexpr uint8_t relay = 27;
constexpr uint8_t led = 2;
constexpr uint32_t baud = 115200;
constexpr bool startInSetup = true;

constexpr bool distinctPins() {
    const int pins[] = {radio.rx, radio.tx, auxiliary.rx, auxiliary.tx, mode, relay, led};
    for (int i = 0; i < 7; ++i) {
        if (pins[i] < 0) continue;
        for (int j = 0; j < i; ++j) {
            if (pins[i] == pins[j]) return false;
        }
    }
    return true;
}
static_assert(distinctPins(), "GPIO assigned twice");

// #define RTK_DEBUG
}

namespace gatt {
constexpr char name[] = "Izuruky-RTK";
constexpr char service[] = "49b57321-9e7d-48d0-b678-33fc44fdc744";
constexpr char request[] = "31927402-832f-4f00-82d9-439781c98d37";
constexpr char event[] = "2837f116-245c-4085-87e8-44c55ec5e1e6";
}
