import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';

const read = path => readFileSync(new URL('../' + path, import.meta.url), 'utf8');
const dir = 'firmware/RadioTransmitter/';
const config = read(dir + 'TransmitterConfig.h');
const sketch = read(dir + 'RadioTransmitter.ino');
const protocol = read(dir + 'Protocol.h');
const spec = read(dir + 'BLE.md');

test('the service and two endpoints match the published table', () => {
    const uuid = /[a-f0-9]{8}-(?:[a-f0-9]{4}-){3}[a-f0-9]{12}/g;
    const ids = config.match(uuid);
    assert.equal(ids.length, 3);
    assert.equal(new Set(ids).size, 3);
    assert.deepEqual(ids, spec.match(uuid));
    assert.match(sketch, /BLEUUID\(gatt::request\), BLEProperty::Write, BLEPermission::WriteOpen/);
    assert.match(sketch, /BLEUUID\(gatt::event\), BLEProperty::Notify, BLEPermission::None/);
    assert.ok(spec.includes(config.match(/name\[\] = "([^"]+)"/)[1]));
});

test('the client reference lists every fixed response and error', () => {
    const events = [...(protocol + sketch).matchAll(/"(I1 (?:OK|ERR|RTK-TX|QUIET)[^"]*)"/g)];
    assert.ok(events.length >= 15);
    for (const [, event] of events) assert.ok(spec.includes(event), event);
    assert.ok(spec.includes(protocol.match(/maxFrame = (\d+)/)[1] + ' bytes'));
});

test('route levels, startup order and serial assignments match the board', () => {
    assert.match(config, /SerialPins radio\{\};\s*constexpr SerialPins auxiliary\{\};/);
    assert.match(config, /startInSetup = true;/);
    assert.match(sketch, /if constexpr \(board::radio.enabled\(\)\) \{\s*startPort\(Serial1, board::radio\)/);
    assert.match(sketch, /if constexpr \(board::radio.enabled\(\) && board::auxiliary.enabled\(\)\) \{\s*startPort\(Serial2, board::auxiliary\)/);
    assert.match(sketch, /!board::radio.enabled\(\)\) \{\s*emitEvent\(request.peer, "I1 ERR PINS"\);\s*return;/);
    assert.match(config, /mode = 25;[\s\S]*relay = 27;[\s\S]*led = 2;[\s\S]*baud = 115200;/);
    assert.match(sketch, /BLE\.begin\(gatt::name\)[\s\S]*selectRoute\(board::startInSetup\)/);
    assert.match(sketch, /setup \? HIGH : LOW;[\s\S]*digitalWrite\(board::mode, level\);[\s\S]*digitalWrite\(board::relay, level\)/);
    assert.match(sketch, /advertiseOnDisconnect\(true\)/);
    assert.match(sketch, /port.begin\(board::baud, SERIAL_8N1, pins.rx, pins.tx\)/);
});

test('the loop services BLE and both UART directions without waiting for TX space', () => {
    const loop = sketch.slice(sketch.indexOf('void loop()'));
    assert.match(loop, /dispatch\(request\)[\s\S]*servicePorts\(\);\s*delay\(1\)/);
    assert.match(sketch, /setRxBufferSize\(bridge::rxBytes\)[\s\S]*setTxBufferSize\(0\)[\s\S]*port.begin/);
    assert.match(sketch, /fromRadio.pump[\s\S]*Serial1.read[\s\S]*uart_tx_chars\(UART_NUM_2/);
    assert.match(sketch, /toRadio.pump[\s\S]*Serial2.read[\s\S]*uart_tx_chars\(UART_NUM_1/);
    assert.match(sketch, /toRadio.pending\(\)[\s\S]*Serial1.availableForWrite\(\) < size[\s\S]*I1 ERR BUSY/);
    assert.doesNotMatch(sketch, /Serial[012]?\.(write|print)|delay\(50\)/);
});

test('serial diagnostics are opt-in', () => {
    assert.doesNotMatch(config, /^\s*#define RTK_DEBUG/m);
    assert.match(sketch, /#ifdef RTK_DEBUG\s*Serial.setTxBufferSize\(0\);\s*Serial.begin\(board::baud\)/);
    assert.match(sketch, /onDisconnect\([^]*?\+\+session;/);
    assert.doesNotMatch(sketch.split('server.onDisconnect(')[1].split('});')[0], /selectRoute|digitalWrite/);
});

test('local documentation links resolve', () => {
    for (const [base, doc] of [['', read('README.md')], [dir, spec], ['docs/', read('docs/sources.md')]]) {
        for (const [, path] of doc.matchAll(/\]\((?!https?:)([^)]+)\)/g)) assert.ok(read(base + path).length);
    }
});
