#include <Arduino.h>
#include <BLE.h>
#include <atomic>
#include <driver/uart.h>
#include "SerialBridge.h"
#include "Protocol.h"
#include "TransmitterConfig.h"

#ifdef RTK_DEBUG
void trace(const char* format, ...) {
    char message[112];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    if (n > 0) uart_tx_chars(UART_NUM_0, message, min(size_t(n), sizeof(message) - 1));
}
#define TRACE(...) trace(__VA_ARGS__)
#else
#define TRACE(...) ((void)0)
#endif

namespace {
using protocol::Action;
using protocol::Text;

struct Request {
    uint32_t session;
    uint16_t peer;
    size_t length;
    char bytes[protocol::maxFrame];
};

BLECharacteristic events;
QueueHandle_t inbox;
std::atomic<uint32_t> session{0};
protocol::Sample sample;
bridge::Pipe toRadio;
bridge::Pipe fromRadio;
uint32_t sampleSession;
uint16_t samplePeer;
bool setupRoute;
bool ledOn;
uint32_t ledStart;

void selectRoute(bool setup) {
    sample.active = false;
    setupRoute = setup;
    const uint8_t level = setup ? HIGH : LOW;
    digitalWrite(board::mode, level);
    digitalWrite(board::relay, level);
    TRACE("Route %s\n", setup ? "SETUP" : "BASE");
}

void emitEvent(uint16_t peer, Text text) {
    if (text.empty()) return;
    TRACE("BLE event %.*s\n", int(text.size()), text.data());
    if (!events.notify(peer, reinterpret_cast<const uint8_t*>(text.data()), text.size())) {
        TRACE("Notification failed\n");
    }
}

void receive(BLECharacteristic& input, const BLEConnInfo& client) {
    Request request{};
    request.session = session.load();
    request.peer = client.getHandle();
    const uint8_t* bytes = input.getValue(&request.length);
    if (!bytes || request.length > sizeof(request.bytes)) {
        request.length = 0;
    } else {
        memcpy(request.bytes, bytes, request.length);
    }
    if (xQueueSend(inbox, &request, 0) != pdTRUE) {
        emitEvent(request.peer, "I1 ERR BUSY");
    }
}

void dispatch(const Request& request) {
    if (request.session != session.load()) return;
    const auto decision = protocol::decide({request.bytes, request.length}, setupRoute, sample.active);
    if (decision.action != Action::Reject) {
        TRACE("BLE request %.*s\n", int(request.length), request.bytes);
    }
    Text response = decision.response;
    if (decision.action == Action::Base || decision.action == Action::Setup) {
        selectRoute(decision.action == Action::Setup);
    } else if (decision.action == Action::Write && !board::radio.enabled()) {
        emitEvent(request.peer, "I1 ERR PINS");
        return;
    } else if (decision.action == Action::Write) {
        const auto line = decision.line;
        const int size = int(line.size()) + 2;
        if (toRadio.pending() || (board::auxiliary.enabled() && Serial2.available() > 0)
            || Serial1.availableForWrite() < size) {
            emitEvent(request.peer, "I1 ERR BUSY");
            return;
        }
        char command[protocol::maxFrame + 2];
        memcpy(command, line.data(), line.size());
        memcpy(command + line.size(), "\r\n", 2);
        const int queued = Serial1.available();
        if (uart_tx_chars(UART_NUM_1, command, size) != size) {
            response = "I1 ERR UART";
        } else {
            sampleSession = request.session;
            samplePeer = request.peer;
            sample.begin(millis(), queued > 0 ? queued : 0);
        }
    }
    if (decision.action != Action::Reject) {
        digitalWrite(board::led, HIGH);
        ledOn = true;
        ledStart = millis();
    }
    if (request.session == session.load()) emitEvent(request.peer, response);
}

bool advertise() {
    inbox = xQueueCreate(1, sizeof(Request));
    if (!inbox || !BLE.setMTU(250)) return false;
    auto server = BLE.createServer();
    if (!server) return false;
    server.advertiseOnDisconnect(true);
#ifdef RTK_DEBUG
    server.onConnect([](BLEServer&, const BLEConnInfo& client) {
        TRACE("Connected %u\n", client.getHandle());
    });
    server.onMtuChanged([](BLEServer&, const BLEConnInfo&, uint16_t mtu) {
        TRACE("MTU %u\n", mtu);
    });
#endif
    server.onDisconnect([](BLEServer&, const BLEConnInfo&, uint8_t reason) {
        ++session;
        TRACE("Disconnected %u\n", reason);
    });
    const BLEUUID id(gatt::service);
    auto service = server.createService(id);
    if (!service) return false;
    auto input = service.createCharacteristic(BLEUUID(gatt::request), BLEProperty::Write, BLEPermission::WriteOpen);
    events = service.createCharacteristic(BLEUUID(gatt::event), BLEProperty::Notify, BLEPermission::None);
    if (!input || !events) return false;
    input.onWrite(receive);
    if (!server.start()) return false;
    auto beacon = BLE.getAdvertising();
    beacon.addServiceUUID(id);
    beacon.setName(gatt::name);
    beacon.setScanResponse(true);
    return static_cast<bool>(beacon.start());
}

void startPort(HardwareSerial& port, board::SerialPins pins) {
    port.setRxBufferSize(bridge::rxBytes);
    port.setTxBufferSize(0);  // uart_tx_chars writes directly to the hardware FIFO.
    port.begin(board::baud, SERIAL_8N1, pins.rx, pins.tx);
    port.setRxFIFOFull(32);
}

void servicePorts() {
    fromRadio.pump([](uint8_t* bytes, size_t limit) {
        const size_t count = Serial1.read(bytes, limit);
        if (sample.active) {
            for (size_t i = 0; i < count; ++i) sample.observe(bytes[i]);
        }
#ifdef RTK_DEBUG
        if (count) uart_tx_chars(UART_NUM_0, reinterpret_cast<const char*>(bytes), count);
#endif
        return count;
    }, [](const uint8_t* bytes, size_t count) {
        if constexpr (!board::auxiliary.enabled()) return int(count);
        return uart_tx_chars(UART_NUM_2, reinterpret_cast<const char*>(bytes), count);
    });

    if constexpr (board::auxiliary.enabled()) {
        toRadio.pump([](uint8_t* bytes, size_t limit) {
            return Serial2.read(bytes, limit);
        }, [](const uint8_t* bytes, size_t count) {
            return uart_tx_chars(UART_NUM_1, reinterpret_cast<const char*>(bytes), count);
        });
    }
}
}

void setup() {
    for (auto pin : {board::led, board::mode, board::relay}) pinMode(pin, OUTPUT);
#ifdef RTK_DEBUG
    Serial.setTxBufferSize(0);
    Serial.begin(board::baud);
#endif
    delay(100);
    if constexpr (board::radio.enabled()) {
        startPort(Serial1, board::radio);
    }
    if constexpr (board::radio.enabled() && board::auxiliary.enabled()) {
        startPort(Serial2, board::auxiliary);
    }
    const auto ready = BLE.begin(gatt::name);
    digitalWrite(board::led, LOW);
    selectRoute(board::startInSetup);
    if (!ready || !advertise()) TRACE("BLE unavailable\n");
}

void loop() {
    if (ledOn && millis() - ledStart >= 250) {
        digitalWrite(board::led, LOW);
        ledOn = false;
    }
    if (sample.active) {
        if (sampleSession != session.load()) sample.active = false;
        else emitEvent(samplePeer, sample.poll(millis()));
    }
    Request request;
    if (inbox && xQueueReceive(inbox, &request, 0) == pdTRUE) dispatch(request);
    if constexpr (board::radio.enabled()) servicePorts();
    delay(1);
}
