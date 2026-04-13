#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

const uint8_t INPUT_COUNT = 10;
const uint8_t INPUT_PINS[INPUT_COUNT] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 12};
const uint8_t CLOCK_PIN = 13;
const uint32_t DEFAULT_CLOCK_INTERVAL_MS = 500;
const uint16_t SERIAL_BUFFER_LENGTH = 64;

int pins[INPUT_COUNT];
int state[INPUT_COUNT];

char serialBuffer[SERIAL_BUFFER_LENGTH];
uint8_t serialIndex = 0;
bool serialOverflow = false;

bool clockRunning = false;
bool clockStateHigh = false;
uint32_t clockIntervalMs = DEFAULT_CLOCK_INTERVAL_MS;
uint32_t lastClockTransitionMs = 0;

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
void handlePulseCommand(uint8_t pin, uint16_t durationUs);
void updateClock();
void setInputState(int index, int value, bool reportChange = true);
bool isValidInputIndex(int index);
bool tryParseInt(const char *value, long &result);
bool pinBelongsToTrainer(uint8_t pin);
int findIndexForPin(uint8_t pin);
void reportInputState(int index);
void reportAllInputStates();
void reportClockState();
void reportClockRunning();
void sendError(const __FlashStringHelper *message);

void setup() {
  Serial.begin(115200);
  initializePins();
  reportAllInputStates();
  reportClockState();
  reportClockRunning();
}

void loop() {
  processSerial();
  updateClock();
}

void initializePins() {
  for (uint8_t index = 0; index < INPUT_COUNT; index++) {
    pins[index] = INPUT_PINS[index];
    state[index] = HIGH;
    pinMode(pins[index], OUTPUT);
    digitalWrite(pins[index], HIGH);
  }

  pinMode(CLOCK_PIN, OUTPUT);
  digitalWrite(CLOCK_PIN, LOW);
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

  if (!isValidInputIndex(static_cast<int>(indexValue)) || (stateValue != 0 && stateValue != 1)) {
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
  if (!tryParseInt(line + 7, indexValue) || !isValidInputIndex(static_cast<int>(indexValue))) {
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
  if (strncmp(line, "PULSE:", 6) != 0) {
    return false;
  }

  char *pinText = line + 6;
  char *durationText = strchr(pinText, ':');
  if (durationText == nullptr) {
    sendError(F("BAD_PULSE_FORMAT"));
    return true;
  }

  *durationText = '\0';
  durationText++;

  long pinValue = -1;
  long durationValue = -1;
  if (!tryParseInt(pinText, pinValue) || !tryParseInt(durationText, durationValue)) {
    sendError(F("BAD_PULSE_VALUE"));
    return true;
  }

  if (pinValue < 0 || pinValue > 255 || durationValue < 1 || durationValue > 60000) {
    sendError(F("PULSE_OUT_OF_RANGE"));
    return true;
  }

  handlePulseCommand(static_cast<uint8_t>(pinValue), static_cast<uint16_t>(durationValue));
  return true;
}

void handleSetCommand(int index, int value) {
  setInputState(index, value);
}

void handleToggleCommand(int index) {
  int nextValue = state[index] == HIGH ? LOW : HIGH;
  setInputState(index, nextValue);
}

void handleClockStart() {
  clockStateHigh = false;
  digitalWrite(CLOCK_PIN, LOW);
  clockRunning = true;
  lastClockTransitionMs = millis();
  reportClockState();
  reportClockRunning();
}

void handleClockStop() {
  clockRunning = false;
  clockStateHigh = false;
  digitalWrite(CLOCK_PIN, LOW);
  reportClockState();
  reportClockRunning();
}

void handleClockInterval(uint32_t intervalMs) {
  clockIntervalMs = intervalMs;
  lastClockTransitionMs = millis();
  Serial.print(F("CLK_INTERVAL:"));
  Serial.println(clockIntervalMs);
}

void handlePulseCommand(uint8_t pin, uint16_t durationUs) {
  if (!pinBelongsToTrainer(pin)) {
    sendError(F("INVALID_PULSE_PIN"));
    return;
  }

  if (pin == CLOCK_PIN && clockRunning) {
    sendError(F("CLOCK_RUNNING"));
    return;
  }

  digitalWrite(pin, LOW);

  int inputIndex = findIndexForPin(pin);
  if (inputIndex >= 0) {
    state[inputIndex] = LOW;
    reportInputState(inputIndex);
  } else if (pin == CLOCK_PIN) {
    clockStateHigh = false;
    reportClockState();
  }

  delayMicroseconds(durationUs);

  digitalWrite(pin, HIGH);

  if (inputIndex >= 0) {
    state[inputIndex] = HIGH;
    reportInputState(inputIndex);
  } else if (pin == CLOCK_PIN) {
    clockStateHigh = true;
    reportClockState();
  }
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

void setInputState(int index, int value, bool reportChange) {
  if (!isValidInputIndex(index)) {
    return;
  }

  state[index] = value == 0 ? LOW : HIGH;
  digitalWrite(pins[index], state[index]);

  if (reportChange) {
    reportInputState(index);
  }
}

bool isValidInputIndex(int index) {
  return index >= 0 && index < INPUT_COUNT;
}

bool tryParseInt(const char *value, long &result) {
  if (value == nullptr || *value == '\0') {
    return false;
  }

  char *endPtr = nullptr;
  result = strtol(value, &endPtr, 10);
  return endPtr != value && *endPtr == '\0';
}

bool pinBelongsToTrainer(uint8_t pin) {
  if (pin == CLOCK_PIN) {
    return true;
  }

  for (uint8_t index = 0; index < INPUT_COUNT; index++) {
    if (INPUT_PINS[index] == pin) {
      return true;
    }
  }

  return false;
}

int findIndexForPin(uint8_t pin) {
  for (uint8_t index = 0; index < INPUT_COUNT; index++) {
    if (pins[index] == pin) {
      return index;
    }
  }

  return -1;
}

void reportInputState(int index) {
  Serial.print(F("STATE:"));
  Serial.print(index);
  Serial.print(':');
  Serial.println(state[index] == HIGH ? 1 : 0);
}

void reportAllInputStates() {
  for (uint8_t index = 0; index < INPUT_COUNT; index++) {
    reportInputState(index);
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

void sendError(const __FlashStringHelper *message) {
  Serial.print(F("ERR:"));
  Serial.println(message);
}
