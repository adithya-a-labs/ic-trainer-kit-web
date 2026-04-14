# IC Trainer Kit - Command Reference

## Pin Assignments

| Component | Pin(s) | Type | Role |
|-----------|--------|------|------|
| State Outputs | 2, 3, 4, 5, 6, 7, 8, 9, 10, 12 | OUTPUT | Persistent logic (HIGH/LOW) |
| Pulse | 11 | OUTPUT | Temporary pulse signal |
| Clock | 13 | OUTPUT | Clock oscillation |

## Command Protocol

All commands are sent via Serial (115200 baud), line-terminated with `\n`.

### State Commands (Pins 2-10, 12)

#### SET
Set pin to specific state.
```
SET:<index>:<value>
```
- `index`: 0-9 (maps to pins 2-10, 12)
- `value`: 0 (LOW) or 1 (HIGH)

**Examples**:
```
SET:0:1     → Pin 2 = HIGH
SET:5:0     → Pin 7 = LOW
```

**Response**:
```
DEBUG:SET_COMMAND
STATE:0:1
```

#### TOGGLE
Flip pin state (HIGH→LOW, LOW→HIGH).
```
TOGGLE:<index>
```
- `index`: 0-9

**Examples**:
```
TOGGLE:3    → Pin 5 toggles
TOGGLE:9    → Pin 12 toggles
```

**Response**:
```
DEBUG:TOGGLE_COMMAND
STATE:3:0
```

### Clock Commands (Pin 13)

#### CLK_START
Enable clock oscillation. Starts at LOW, alternates at specified interval.
```
CLK_START
```

**Response**:
```
DEBUG:CLOCK_STARTED
CLK_STATE:0
CLK_RUNNING:1
```

#### CLK_STOP
Disable clock. Pin returns to LOW.
```
CLK_STOP
```

**Response**:
```
DEBUG:CLOCK_STOPPED
CLK_STATE:0
CLK_RUNNING:0
```

#### CLK:<interval_ms>
Set clock interval (in milliseconds). Does not start clock.
```
CLK:500
```

**Response**:
```
CLK_INTERVAL:500
```

### Pulse Command (Pin 11)

#### PULSE
Generate 100µs LOW pulse, then return to HIGH. Non-blocking.
```
PULSE
```

**Response** (immediate):
```
DEBUG:PULSE_STARTED
```

**Response** (after ~100µs):
```
DEBUG:PULSE_COMPLETE
PULSE_DONE
```

**Note**: Pulse doesn't affect stored state. Pin 12 output is NOT affected.

## Initialization Response

On startup, the system sends:
```
DEBUG:IC_TRAINER_INITIALIZED
STATE:0:1
STATE:1:1
STATE:2:1
...
STATE:9:1
CLK_STATE:0
CLK_RUNNING:0
```

All pins are initialized HIGH by default.

## Error Messages

| Error | Cause | Solution |
|-------|-------|----------|
| `ERR:BAD_SET_FORMAT` | Missing colon in SET command | Use `SET:<index>:<value>` |
| `ERR:BAD_SET_VALUE` | Invalid index or value | index: 0-9, value: 0 or 1 |
| `ERR:SET_OUT_OF_RANGE` | Index out of bounds | Use index 0-9 |
| `ERR:BAD_TOGGLE_VALUE` | Invalid index | Use index 0-9 |
| `ERR:BAD_CLOCK_INTERVAL` | Invalid interval | Use positive integer |
| `ERR:PULSE_ALREADY_ACTIVE` | Can't start pulse while one is running | Wait for `PULSE_DONE` |
| `ERR:COMMAND_TOO_LONG` | Command exceeds 64 characters | Shorten command |
| `ERR:UNKNOWN_COMMAND` | Command not recognized | Check syntax |

## State Synchronization

After any state change, verify with:
```
SET:0:1
→ STATE:0:1    // Confirms pin 2 is HIGH
```

To query all states at once:
```
// Send nothing, but track incoming STATE messages on startup
// Or implement a GET_STATES command on the host side
```

## Pin-to-Index Mapping

| Index | Pin |
|-------|-----|
| 0 | 2 |
| 1 | 3 |
| 2 | 4 |
| 3 | 5 |
| 4 | 6 |
| 5 | 7 |
| 6 | 8 |
| 7 | 9 |
| 8 | 10 |
| 9 | 12 |

## Timing Guarantees

- **SET/TOGGLE**: Instant (< 1ms)
- **Clock Interval**: ±5ms (depends on loop latency)
- **Pulse Duration**: 100µs ±10µs
- **Serial Response**: < 10ms

## Debug Output

When enabled, debug messages help diagnose issues:
```
DEBUG:SET_COMMAND        → State change via SET
DEBUG:TOGGLE_COMMAND     → State change via TOGGLE
DEBUG:CLOCK_STARTED      → Clock enabled
DEBUG:CLOCK_STOPPED      → Clock disabled
DEBUG:PULSE_STARTED      → Pulse initiated
DEBUG:PULSE_COMPLETE     → Pulse finished
```

## Example Session

```
→ SET:0:1
← DEBUG:SET_COMMAND
← STATE:0:1

→ TOGGLE:0
← DEBUG:TOGGLE_COMMAND
← STATE:0:0

→ CLK_START
← DEBUG:CLOCK_STARTED
← CLK_STATE:0
← CLK_RUNNING:1

→ PULSE
← DEBUG:PULSE_STARTED
← DEBUG:PULSE_COMPLETE
← PULSE_DONE

→ CLK:250
← CLK_INTERVAL:250

→ CLK_STOP
← DEBUG:CLOCK_STOPPED
← CLK_STATE:0
← CLK_RUNNING:0
```

## Hardware Requirements

- Arduino Uno or similar (ATmega328P)
- Pins 2-13 available
- USB or Serial connection at 115200 baud
- ~2.5KB RAM (small arrays)
- ~4KB Flash (compact code)
