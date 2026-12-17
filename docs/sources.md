# Development notes

The project implements the author's RTK base and relay requirements. AI assistance was used for firmware development, testing and documentation.

- [Arduino-ESP32](https://github.com/espressif/arduino-esp32) 4.0.0 provides the runtime, UART drivers and BLE server. The Arduino core header credits the Arduino Team under LGPL-2.1-or-later.
- The bridge uses the ESP-IDF UART driver supplied with the board package. `uart_tx_chars` reports the number of bytes accepted by the hardware FIFO. The driver TX ring buffer must remain disabled for this call.
- The bundled [BLE library](https://github.com/espressif/arduino-esp32/tree/master/libraries/BLE) credits Neil Kolban, Ryan Powell and lucasssvaz. Its BLE.h header credits Espressif Systems under Apache-2.0. The server and notification examples informed service setup. The stack manages the subscription descriptor.
- The [Harxon HX-DU2004D data sheet](https://www.orbitica.com/harxon/pdf-harxon/HX-DU2004D.pdf) lists air and serial data rates separately. It provides no serial command grammar or persistence procedure. The serial command names come from project integration records. Their exact interpretation and supported values require module verification. No vendor SDK, radio firmware or client application is included.

Dependencies retain their respective licenses. This source tree does not include a distribution license.
