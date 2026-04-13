# IC Trainer Kit

A production-oriented web-based IC trainer kit system built around an Arduino UNO or Nano and a browser dashboard using the Web Serial API. The project behaves like a compact digital electronics lab instrument for driving logic inputs, generating a stable clock, and injecting manual pulse edges into digital circuits such as flip-flops, counters, and basic logic trainers.

## Features

- Ten digital output channels labeled `D0-D9`, mapped to Arduino pins `2-10` and `12`
- Browser-based trainer console with DIP-switch style controls and live LED state indicators
- Non-blocking clock generator on pin `13` using `millis()` scheduling with drift-resistant timing
- Microsecond pulse generator for momentary negative-going pulses using `PULSE:<pin>:<duration_us>`
- Human-readable newline-terminated ASCII serial protocol over USB
- Real-time feedback from the Arduino after state changes
- Single-file frontend with no frameworks and no build step

## Project Structure

```text
ic-trainer-kit/
|-- arduino/
|   `-- trainer.ino
|-- web/
|   `-- index.html
|-- README.md
`-- .gitignore
```

## Hardware Setup

### Supported Boards

- Arduino UNO
- Arduino Nano

### Channel Mapping

| Logical Channel | Arduino Pin |
| --- | --- |
| D0 | 2 |
| D1 | 3 |
| D2 | 4 |
| D3 | 5 |
| D4 | 6 |
| D5 | 7 |
| D6 | 8 |
| D7 | 9 |
| D8 | 10 |
| D9 | 12 |
| Clock | 13 |

### Wiring Notes

1. Connect Arduino `GND` to the trainer breadboard ground.
2. Wire `D0-D9` to the IC inputs you want to control.
3. Wire Arduino pin `13` to the experiment clock input.
4. Power the logic circuit using the correct regulated supply for the IC family you are testing.
5. If you are working with sensitive ICs or shared buses, add appropriate protection such as series resistors or buffers.

The firmware defaults all trainer output channels to `HIGH` on startup. This matches the pulser behavior, which generates a temporary low-going pulse and returns the line to `HIGH`.

## Serial Protocol

All commands are ASCII and newline terminated.

### Input Control

- `SET:<index>:<0|1>` sets a channel directly
- `TOGGLE:<index>` toggles a channel state

Examples:

```text
SET:0:1
TOGGLE:4
```

### Clock Control

- `CLK:<interval_ms>` updates the clock interval
- `CLK_START` starts the clock on pin `13`
- `CLK_STOP` stops the clock and drives pin `13` low

Examples:

```text
CLK:500
CLK_START
CLK_STOP
```

### Pulse Control

- `PULSE:<pin>:<duration_us>` drives the selected trainer pin low, waits for the specified microsecond duration, then returns it high

Example:

```text
PULSE:12:200
```

### Feedback Messages

- `STATE:<index>:<value>` input channel state feedback
- `CLK_STATE:<0|1>` current clock pin level
- `CLK_RUNNING:<0|1>` clock running status
- `CLK_INTERVAL:<value>` active clock interval
- `ERR:<message>` command or range validation errors

## How To Run

### 1. Flash the Firmware

1. Open `arduino/trainer.ino` in the Arduino IDE.
2. Select your board type and COM port.
3. Upload the sketch to the Arduino.

### 2. Open the Web Dashboard

Because the app uses the Web Serial API, run it from a local web server rather than opening the file directly.

Example:

```bash
python -m http.server 8080
```

Then open:

```text
http://localhost:8080/web/
```

Use a Chromium-based browser such as Google Chrome or Microsoft Edge, click `Connect`, and choose the Arduino serial device.

## Typical Use Cases

- Manual data input for `7474`, `7473`, and similar flip-flops
- Edge generation for counters and sequencers
- Static logic level control for gates, multiplexers, and simple state machines
- Clock injection for timing experiments

## Future Improvements

- Readback support from monitored IC outputs
- Saved experiment presets and channel naming
- Configurable pulse polarity and width presets
- Waveform scripting for automated logic stimulus
- Browser logging and timing diagnostics

## Browser Support

The dashboard requires the Web Serial API, which is available in Chromium-based browsers. Safari and Firefox do not currently provide equivalent support for this application.
