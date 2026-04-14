#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

// =====================================================
// PIN CONFIGURATION
// =====================================================
const uint8_t STATE_PIN_COUNT = 10;
const uint8_t STATE_PINS[STATE_PIN_COUNT] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 12};
const uint8_t PULSE_PIN = 11;        // Dedicated pulse output
const uint8_t CLOCK_PIN = 13;        // Clock generator

const uint32_t DEFAULT_CLOCK_INTERVAL_MS = 500;
const uint16_t SERIAL_BUFFER_LENGTH = 64;
const uint16_t DEFAULT_PULSE_DURATION_US = 100;

// =====================================================
// STATE ARRAYS
// =====================================================
int pins[STATE_PIN_COUNT];
int state[STATE_PIN_COUNT];          // Persistent state: HIGH or LOW

// =====================================================
// SERIAL CONTROL
// =====================================================
char serialBuffer[SERIAL_BUFFER_LENGTH];
uint8_t serialIndex = 0;
bool serialOverflow = false;

// =====================================================
// CLOCK STATE (non-blocking)
// =====================================================
bool clockRunning = false;
bool clockStateHigh = false;
uint32_t clockIntervalMs = DEFAULT_CLOCK_INTERVAL_MS;
uint32_t lastClockTransitionMs = 0;

// =====================================================
// PULSE STATE (non-blocking)
// =====================================================
bool pulseActive = false;
uint32_t pulseStartMs = 0;
uint16_t pulseDurationMs = 0;


// =====================================================
// FUNCTION DECLARATIONS
// =====================================================
void initializePins();
void processSerial();
void handleCommand(char *line);
bool tryHandleSet(char *line);
bool tryHandleToggle(char *line);
bool tryHandleClockCommand(char *line);
bool tryHandlePulse(char *line);

void handleSetCommand(int index, int value);
void handleToggleCommand(int index);
void handleClockStart();
void handleClockStop();
void handleClockInterval(uint32_t intervalMs);
void handlePulseCommand();
void updateClock();
void updatePulse();
void updateOutputs();
void setStatePin(int index, int value);

bool isValidStateIndex(int index);
bool tryParseInt(const char *value, long &result);
int findStateIndexForPin(uint8_t pin);

void reportStateChange(int index);
void reportAllStates();
void reportClockState();
void reportClockRunning();
void reportPulseComplete();
void sendError(const __FlashStringHelper *message);
void sendDebugMessage(const __FlashStringHelper *message);


void setup() {
  Serial.begin(115200);
  delay(100);  // Give serial time to stabilize
  
  initializePins();
  
  sendDebugMessage(F("IC_TRAINER_INITIALIZED"));
  reportAllStates();
  reportClockState();
  reportClockRunning();
}

void loop() {
  processSerial();
  updateClock();
  updatePulse();
}

void initializePins() {
  // Initialize all 10 state pins
  for (uint8_t i = 0; i < STATE_PIN_COUNT; i++) {
    pins[i] = STATE_PINS[i];
    state[i] = HIGH;  // Default: all pins HIGH
    pinMode(pins[i], OUTPUT);
    digitalWrite(pins[i], HIGH);
  }

  // Initialize pulse pin (dedicated, single output)
  pinMode(PULSE_PIN, OUTPUT);
  digitalWrite(PULSE_PIN, HIGH);  // Idle state

  // Initialize clock pin
  pinMode(CLOCK_PIN, OUTPUT);
  digitalWrite(CLOCK_PIN, LOW);   // Start LOW
  
  // Reset pulse state
  pulseActive = false;
}

void processSerial() {
  while (Serial.available() > 0) {
    char incoming = static_cast<char>(Serial.read());

    if (incoming == '\r') {
      continue;
    }

    if (incoming == '\n') {
      if (!serialOverflow) {
        serialBuffer[serialIndex] = '\0';
      }

      if (!serialOverflow && serialIndex > 0) {
        handleCommand(serialBuffer);
      }

      serialIndex = 0;
      serialOverflow = false;
      continue;
    }

    if (serialOverflow) {
      continue;
    }

    if (serialIndex >= SERIAL_BUFFER_LENGTH - 1) {
      serialIndex = 0;
      serialOverflow = true;
      sendError(F("COMMAND_TOO_LONG"));
      continue;
    }

    serialBuffer[serialIndex++] = incoming;
  }
}

void handleCommand(char *line) {
  if (line == nullptr || line[0] == '\0') {
    return;
  }

  if (tryHandleSet(line)) {
    return;
  }

  if (tryHandleToggle(line)) {
    return;
  }

  if (tryHandleClockCommand(line)) {
    return;
  }

  if (tryHandlePulse(line)) {
    return;
  }

  sendError(F("UNKNOWN_COMMAND"));
}

bool tryHandleSet(char *line) {
  if (strncmp(line, "SET:", 4) != 0) {
    return false;
  }

  char *indexText = line + 4;
  char *valueText = strchr(indexText, ':');
  if (valueText == nullptr) {
    sendError(F("BAD_SET_FORMAT"));
    return true;
  }

  *valueText = '\0';
  valueText++;

  long indexValue = -1;
  long stateValue = -1;
  if (!tryParseInt(indexText, indexValue) || !tryParseInt(valueText, stateValue)) {
    sendError(F("BAD_SET_VALUE"));
    return true;
  }

  if (!isValidStateIndex(static_cast<int>(indexValue)) || (stateValue != 0 && stateValue != 1)) {
    sendError(F("SET_OUT_OF_RANGE"));
    return true;
  }

  handleSetCommand(static_cast<int>(indexValue), static_cast<int>(stateValue));
  return true;
}

bool tryHandleToggle(char *line) {
  if (strncmp(line, "TOGGLE:", 7) != 0) {
    return false;
  }

  long indexValue = -1;
  if (!tryParseInt(line + 7, indexValue) || !isValidStateIndex(static_cast<int>(indexValue))) {
    sendError(F("BAD_TOGGLE_VALUE"));
    return true;
  }

  handleToggleCommand(static_cast<int>(indexValue));
  return true;
}

bool tryHandleClockCommand(char *line) {
  if (strcmp(line, "CLK_START") == 0) {
    handleClockStart();
    return true;
  }

  if (strcmp(line, "CLK_STOP") == 0) {
    handleClockStop();
    return true;
  }

  if (strncmp(line, "CLK:", 4) != 0) {
    return false;
  }

  long intervalValue = 0;
  if (!tryParseInt(line + 4, intervalValue) || intervalValue < 1) {
    sendError(F("BAD_CLOCK_INTERVAL"));
    return true;
  }

  handleClockInterval(static_cast<uint32_t>(intervalValue));
  return true;
}

bool tryHandlePulse(char *line) {
  if (strcmp(line, "PULSE") != 0) {
    return false;
  }

  handlePulseCommand();
  return true;
}

void handleSetCommand(int index, int value) {
  if (!isValidStateIndex(index)) {
    return;
  }
  
  int newValue = (value == 0) ? LOW : HIGH;
  
  // Only report if state actually changed
  if (state[index] != newValue) {
    sendDebugMessage(F("SET_COMMAND"));
    setStatePin(index, newValue);
    reportStateChange(index);
  }
}

void handleToggleCommand(int index) {
  if (!isValidStateIndex(index)) {
    return;
  }
  
  int nextValue = (state[index] == HIGH) ? LOW : HIGH;
  
  sendDebugMessage(F("TOGGLE_COMMAND"));
  setStatePin(index, nextValue);
  reportStateChange(index);
}

void handleClockStart() {
  if (clockRunning) {
    return;  // Already running
  }
  
  clockStateHigh = false;
  digitalWrite(CLOCK_PIN, LOW);
  clockRunning = true;
  lastClockTransitionMs = millis();
  
  sendDebugMessage(F("CLOCK_STARTED"));
  reportClockState();
  reportClockRunning();
}

void handleClockStop() {
  if (!clockRunning) {
    return;  // Already stopped
  }
  
  clockRunning = false;
  clockStateHigh = false;
  digitalWrite(CLOCK_PIN, LOW);
  
  sendDebugMessage(F("CLOCK_STOPPED"));
  reportClockState();
  reportClockRunning();
}

void handleClockInterval(uint32_t intervalMs) {
  clockIntervalMs = intervalMs;
  lastClockTransitionMs = millis();
  
  Serial.print(F("CLK_INTERVAL:"));
  Serial.println(clockIntervalMs);
}

void handlePulseCommand() {
  if (pulseActive) {
    sendError(F("PULSE_ALREADY_ACTIVE"));
    return;
  }

  // Start a non-blocking pulse
  pulseActive = true;
  pulseDurationMs = DEFAULT_PULSE_DURATION_US / 1000;  // Convert to ms
  pulseStartMs = millis();
  
  // Immediately set pulse pin LOW
  digitalWrite(PULSE_PIN, LOW);
  
  sendDebugMessage(F("PULSE_STARTED"));
}

void updateClock() {
  if (!clockRunning) {
    return;
  }

  uint32_t now = millis();
  while (static_cast<uint32_t>(now - lastClockTransitionMs) >= clockIntervalMs) {
    lastClockTransitionMs += clockIntervalMs;
    clockStateHigh = !clockStateHigh;
    digitalWrite(CLOCK_PIN, clockStateHigh ? HIGH : LOW);
    reportClockState();
  }
}

void updatePulse() {
  if (!pulseActive) {
    return;
  }

  uint32_t now = millis();
  uint32_t elapsed = now - pulseStartMs;

  // Pulse duration has elapsed, return to HIGH
  if (elapsed >= pulseDurationMs) {
    pulseActive = false;
    digitalWrite(PULSE_PIN, HIGH);
    sendDebugMessage(F("PULSE_COMPLETE"));
    reportPulseComplete();
  }
}

void updateOutputs() {
  // Ensure all output pins reflect their stored state
  // This is called implicitly by setStatePin, but could be called
  // as a safety check if needed
  for (uint8_t i = 0; i < STATE_PIN_COUNT; i++) {
    digitalWrite(pins[i], state[i]);
  }
}

void setStatePin(int index, int value) {
  if (!isValidStateIndex(index)) {
    return;
  }

  state[index] = (value == 0) ? LOW : HIGH;
  digitalWrite(pins[index], state[index]);
}

bool isValidStateIndex(int index) {
  return index >= 0 && index < STATE_PIN_COUNT;
}

bool tryParseInt(const char *value, long &result) {
  if (value == nullptr || *value == '\0') {
    return false;
  }

  char *endPtr = nullptr;
  result = strtol(value, &endPtr, 10);
  return endPtr != value && *endPtr == '\0';
}

int findStateIndexForPin(uint8_t pin) {
  for (uint8_t i = 0; i < STATE_PIN_COUNT; i++) {
    if (pins[i] == pin) {
      return i;
    }
  }
  return -1;
}

void reportStateChange(int index) {
  Serial.print(F("STATE:"));
  Serial.print(index);
  Serial.print(':');
  Serial.println(state[index] == HIGH ? 1 : 0);
}

void reportAllStates() {
  for (uint8_t i = 0; i < STATE_PIN_COUNT; i++) {
    reportStateChange(i);
  }
}

void reportClockState() {
  Serial.print(F("CLK_STATE:"));
  Serial.println(clockStateHigh ? 1 : 0);
}

void reportClockRunning() {
  Serial.print(F("CLK_RUNNING:"));
  Serial.println(clockRunning ? 1 : 0);
}

void reportPulseComplete() {
  Serial.println(F("PULSE_DONE"));
}

void sendError(const __FlashStringHelper *message) {
  Serial.print(F("ERR:"));
  Serial.println(message);
}

void sendDebugMessage(const __FlashStringHelper *message) {
  Serial.print(F("DEBUG:"));
  Serial.println(message);
}
