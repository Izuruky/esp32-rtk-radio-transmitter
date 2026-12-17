#include "../firmware/RadioTransmitter/Protocol.h"

using namespace protocol;

constexpr bool rejected(Text frame, Text reason) {
    const auto result = decide(frame, true, false);
    return result.action == Action::Reject && result.line.empty() && result.response == reason;
}

static_assert(decide("I1 ID", true, false).response == "I1 RTK-TX SETUP");
static_assert(decide("I1 ID", false, false).response == "I1 RTK-TX BASE");
static_assert(decide("I1 ROUTE SETUP", false, false).action == Action::Setup);
static_assert(decide("I1 ROUTE BASE", true, true).action == Action::Base);
static_assert(decide("I1 SET BAUD 9600", false, false).response == "I1 ERR ROUTE");
static_assert(decide("I1 SET BAUD 9600", true, true).response == "I1 ERR BUSY");

constexpr bool routes(Text frame, Text expected) {
    const auto result = decide(frame, true, false);
    return result.action == Action::Write && result.line == expected && result.response == "I1 OK SENT";
}

static_assert(routes("I1 SET BAUD 9600", "BAUD 9600"));
static_assert(routes("I1 SET TX 123.45", "TX 123.45"));
static_assert(routes("I1 SET RX 123", "RX 123"));
static_assert(routes("I1 SET PRT TEST_1", "PRT TEST_1"));
static_assert(rejected("", "I1 ERR SIZE"));
static_assert(rejected("I2 ID", "I1 ERR VERSION"));
static_assert(rejected("I1 ROUTE", "I1 ERR COMMAND"));
static_assert(rejected("I1 SET POWER 1", "I1 ERR KEY"));
static_assert(rejected("I1 SET BAUD", "I1 ERR VALUE"));
static_assert(rejected("I1 SET BAUD -1", "I1 ERR VALUE"));
static_assert(rejected("I1 SET RX 1..0", "I1 ERR VALUE"));
static_assert(rejected("I1 SET TX .5", "I1 ERR VALUE"));
static_assert(rejected("I1 SET TX 3.", "I1 ERR VALUE"));
static_assert(rejected("I1 SET PRT X Y", "I1 ERR VALUE"));
static_assert(rejected("I1 SET PRT A;B", "I1 ERR VALUE"));
static_assert(rejected("I1 SET TX 1\r\nRX 2", "I1 ERR TEXT"));
static_assert(rejected(Text("I1 ID\0", 6), "I1 ERR TEXT"));
static_assert(rejected("I1 ID\xff", "I1 ERR TEXT"));

constexpr bool boundaries() {
    char frame[65] = "I1 SET PRT ";
    for (size_t i = 11; i < sizeof(frame); ++i) frame[i] = 'A';
    return decide({frame, 64}, true, false).action == Action::Write
        && rejected({frame, 65}, "I1 ERR SIZE");
}

constexpr bool observations() {
    Sample sample;
    sample.begin(0xfffffff0, 1);
    sample.observe(0xff);
    if (!sample.poll(1983).empty() || sample.poll(1984) != "I1 QUIET") return false;
    sample.begin(0, 0);
    sample.observe(0xab);
    if (sample.poll(2000) != "I1 RX AB" || !sample.poll(2001).empty()) return false;
    sample.begin(0, 0);
    for (int i = 0; i < 8; ++i) sample.observe(i);
    return sample.poll(2000) == "I1 RX+00010203040506";
}

static_assert(boundaries());
static_assert(observations());
