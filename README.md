# RTK Radio Transmitter

ESP32 firmware for configuring a Harxon HX-DU2004D over Bluetooth Low Energy. In BASE, the relay connects the RTK base directly to the radio. The ESP32 does not parse or buffer RTCM corrections.

**Experimental radio commands.** `BAUD`, `TX`, `RX` and `PRT` await bench validation on the HX-DU2004D. The firmware checks message syntax only. A successful UART write does not confirm that the radio accepted or saved a setting.

## Build

Use **Arduino-ESP32 4.0.0** and its bundled BLE library. Open [RadioTransmitter.ino](firmware/RadioTransmitter/RadioTransmitter.ino), select **DOIT ESP32 DEVKIT V1** and choose **Verify**. From the project root, the equivalent CLI command is

```sh
arduino-cli compile --fqbn esp32:esp32:esp32doit-devkit-v1 firmware/RadioTransmitter
```

## Operation

The controller starts in SETUP with both outputs high after BLE initialization. Set `board::startInSetup` to `false` for a BASE startup after confirming the board wiring. Connect to `Izuruky-RTK`, subscribe to events and send `I1 ID`. To route corrections, send `I1 ROUTE BASE` and wait for `I1 OK BASE`. Disconnecting leaves the applied route unchanged.

See the [I1 protocol](firmware/RadioTransmitter/BLE.md) for radio settings, responses and error handling. BLE writes require no pairing. Use a controlled environment.

## Wiring

Edit [TransmitterConfig.h](firmware/RadioTransmitter/TransmitterConfig.h) to match the board.

| Function | Default GPIO |
| --- | --- |
| Radio UART1 | Unassigned |
| Auxiliary UART2 | Unassigned |
| Radio mode | 25 |
| Relay drive | 27 |
| Activity LED | 2 |

Both UART pin pairs ship empty pending PCB layout. Set `radio` and `auxiliary` to their respective {RX, TX} GPIO pairs. Check the ESP32 pin capabilities and board reservations first. Without a radio pair, BLE identification and routing remain available, but radio writes return `I1 ERR PINS`. The auxiliary bridge requires both pairs.

Both ports use 115,200 baud, 8N1. Configure the radio and auxiliary device to match before connecting. Changing the ESP32 UART rate does not reconfigure the radio. Keep the auxiliary input idle during configuration. The LED lights for about 250 ms after an accepted request.

## Serial bridge

Each data port has a 4,096-byte RX buffer and a 32-byte receive threshold. At 115,200 baud, 8N1, each input can receive 11,520 bytes per second. A 50 ms pause adds 576 bytes per port.

The loop checks BLE and services both directions before yielding for 1 ms. Each direction reads at most 128 new bytes per pass. If the destination FIFO fills, the bridge retries the remaining bytes in order on later passes. There is no hardware flow control. Prolonged stalls, startup traffic or a sustained rate mismatch can still overflow the buffers.

## Diagnostics

Uncomment `#define RTK_DEBUG` in TransmitterConfig.h and rebuild to log connections, MTU changes, route selections, accepted requests, events and raw radio replies at 115,200 baud. Leave it disabled for normal use. Diagnostic output is best effort. When the console FIFO fills, messages or raw bytes can be truncated or skipped. Use a separate capture for byte counts.

## Verification

Run the documentation checks with Node.js 24 and the compile-time protocol and bridge tests with a C++20 compiler.

```sh
node --test tests/contract.test.mjs
g++ -std=c++20 -fsyntax-only tests/protocol.cpp tests/bridge.cpp
```

The bridge tests simulate simultaneous streams, bursts, service delays and short writes. Both the unassigned and diagnostic configurations compiled for the target board. Radio responses, relay behavior and BLE operation still need bench verification. See [development notes](docs/sources.md).
