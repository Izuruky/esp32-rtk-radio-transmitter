# Izuruky RTK control · I1

Scan for `Izuruky-RTK` with active scanning. Discover the service, subscribe to Event, then write `I1 ID` to Request.

| Endpoint | UUID | Operation |
| --- | --- | --- |
| Service | `49b57321-9e7d-48d0-b678-33fc44fdc744` | Discover |
| Request | `31927402-832f-4f00-82d9-439781c98d37` | Write with response |
| Event | `2837f116-245c-4085-87e8-44c55ec5e1e6` | Notify |

Each write carries one case-sensitive printable ASCII frame of 1–64 bytes. Use single spaces and no line terminator. The first token `I1` selects version 1. Keep writes within ATT MTU minus three bytes. An MTU of 67 accommodates every request. Events fit the default 20-byte payload.

Send one request at a time. Wait for the application event after each write. A GATT acknowledgment alone does not confirm execution.

| Request | Event | Effect |
| --- | --- | --- |
| `I1 ID` | `I1 RTK-TX SETUP` or `I1 RTK-TX BASE` | Report commanded route |
| `I1 ROUTE SETUP` | `I1 OK SETUP` | Drive both controls high |
| `I1 ROUTE BASE` | `I1 OK BASE` | Drive both controls low |
| `I1 SET <key> <value>` | `I1 OK SENT` | Write the key, one space, the value and CRLF to UART1 in SETUP |

## Experimental radio settings

All four commands await bench validation on the HX-DU2004D. The table describes what the ESP32 parser accepts. The firmware does not check frequency ranges or which radio link rates each protocol supports. `I1 OK SENT` confirms only that the ESP32 placed the bytes in the transmit FIFO. Keep auxiliary traffic idle during configuration. On `I1 ERR BUSY`, wait for pending traffic to clear before retrying.

| Key | Accepted value |
| --- | --- |
| `BAUD` | One or more digits |
| `TX`, `RX` | Digits with an optional decimal point between digits |
| `PRT` | Uppercase letters or digits, with hyphens and underscores allowed after the first character |

For example, `I1 SET BAUD 9600` sends `BAUD 9600\r\n`. The ESP32 UART stays at 115,200 baud. The parser checks syntax only. Confirm the appropriate values, units and command support for the connected module before writing.

After `I1 OK SENT`, wait two seconds for a sample plus one polling cycle. Bytes already queued before the write are skipped. `I1 QUIET` means no new bytes were observed. `I1 RX 00FF` shows two bytes in hexadecimal. `I1 RX+00010203040506` shows the first seven bytes of a longer response. Echoes and unrelated traffic may be included. Neither the sample nor the write count confirms that a setting was saved.

A route request cancels sampling. Wait for `I1 OK BASE` before disconnecting to resume the base feed. A disconnect leaves applied outputs unchanged and invalidates queued work. After a lost notification, check the route with `I1 ID` before retrying.

## Errors

| Event | Cause |
| --- | --- |
| `I1 ERR SIZE` | Empty or oversized frame delivered to the parser |
| `I1 ERR TEXT` | Byte outside printable ASCII |
| `I1 ERR VERSION` | Missing or unsupported version prefix |
| `I1 ERR COMMAND` | Unknown operation or route |
| `I1 ERR KEY` | Unsupported radio key |
| `I1 ERR VALUE` | Missing or malformed value |
| `I1 ERR ROUTE` | Radio write requested in BASE |
| `I1 ERR BUSY` | Request slot occupied, sampling active, auxiliary input pending or insufficient TX space for the complete command |
| `I1 ERR PINS` | Radio RX and TX are unassigned. No serial write occurred. |
| `I1 ERR UART` | Incomplete serial write, possibly partial delivery |
