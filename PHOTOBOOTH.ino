// Photobooth Relay Control via Push Button (with feedback LED + serial debug)
// - Short single press  -> activate relay for singlePressTime (30s)
// - Short double press  -> activate relay for doublePressTime (60s)
// - Long press (5s)     -> toggle permanent mode (hold 5s to enter, hold again 5s to exit)
// - Feedback LED shows relay/permanent mode state (built-in LED on pin 13)
// - Serial debug prints events and timings (115200 baud)

const int buttonPin = 2;     // Push button pin (INPUT_PULLUP, active LOW)
const int relayPin  = 8;     // Relay control pin
const int ledPin    = 13;    // Feedback LED pin (on many boards this is the built-in LED)

// Timing settings (milliseconds)
const unsigned long singlePressTime   = 30000UL;   // 30 seconds
const unsigned long doublePressTime   = 60000UL;   // 60 seconds
const unsigned long longPressTime     = 5000UL;    // 5 seconds hold to toggle permanent mode
const unsigned long doubleClickGap    = 300UL;     // Max delay between clicks for double-click
const unsigned long debounceTime      = 50UL;      // Simple debounce

// Internal variables
bool relayState = false;         // true == relay energized
bool permanentMode = false;      // if true, relay stays on until toggled off by long press

unsigned long relayStart = 0;    // millis() when non-permanent relay was activated
unsigned long relayDuration = 0; // how long to keep the relay on (ms)

unsigned long pressStartTime = 0;
unsigned long lastPressTime = 0; // time of the last released press (for double-click detection)
unsigned long lastBounceTime = 0; // for debounce

bool buttonStateDebounced = false;        // debounced current physical button state (true == pressed)
bool waitingForSecondPress = false;

void setup() {
  pinMode(buttonPin, INPUT_PULLUP);  // Active LOW
  pinMode(relayPin, OUTPUT);
  pinMode(ledPin, OUTPUT);

  digitalWrite(relayPin, LOW);       // Relay initially off
  digitalWrite(ledPin, LOW);         // LED off

  Serial.begin(115200);
  delay(10);
  Serial.println(F("Photobooth relay controller starting"));
  printStatus();
}

void loop() {
  unsigned long now = millis();

  // Read raw button (active LOW)
  bool rawPressed = digitalRead(buttonPin) == LOW;

  // Debounce the button
  if (rawPressed != buttonStateDebounced) {
    if (now - lastBounceTime >= debounceTime) {
      // Accept new stable state
      buttonStateDebounced = rawPressed;
      lastBounceTime = now;

      if (buttonStateDebounced) {
        // Button was just pressed
        pressStartTime = now;
        Serial.println(F("Button pressed"));
      } else {
        // Button was just released
        unsigned long pressDuration = now - pressStartTime;
        Serial.print(F("Button released, duration (ms): "));
        Serial.println(pressDuration);
        handleButtonRelease(pressDuration);
      }
    }
  }

  // Handle double-click timeout → treat waiting single click as single press
  if (waitingForSecondPress && (now - lastPressTime >= doubleClickGap)) {
    Serial.println(F("Double-click gap expired — treating as single press"));
    activateRelay(singlePressTime);
    waitingForSecondPress = false;
  }

  // Timer check for non-permanent modes: turn off relay when its duration elapsed
  if (!permanentMode && relayState) {
    if (now - relayStart >= relayDuration) {
      relayState = false;
      digitalWrite(relayPin, LOW);
      updateLed();
      Serial.println(F("Timed relay expired — relay turned OFF"));
      printStatus();
    }
  }
}

// Handle logic on button release
void handleButtonRelease(unsigned long pressDuration) {
  unsigned long now = millis();

  // If we are in permanent mode, a long press exits permanent mode
  if (permanentMode) {
    if (pressDuration >= longPressTime) {
      // Exit permanent mode
      permanentMode = false;
      relayState = false;
      digitalWrite(relayPin, LOW);
      updateLed();
      Serial.println(F("Exited PERMANENT mode (long press) — relay OFF"));
      printStatus();
    } else {
      Serial.println(F("In PERMANENT mode — short press ignored"));
    }
    return;
  }

  // Not in permanent mode:
  // Long press enters permanent mode
  if (pressDuration >= longPressTime) {
    permanentMode = true;
    relayState = true;
    digitalWrite(relayPin, HIGH);
    updateLed();
    Serial.println(F("Entered PERMANENT mode (long press) — relay ON"));
    printStatus();
    return;
  }

  // Short press: handle single vs double click
  if (!waitingForSecondPress) {
    waitingForSecondPress = true;
    lastPressTime = now;
    Serial.println(F("Single short press detected — waiting for double press"));
  } else {
    // Second press detected within doubleClickGap → double press action
    Serial.println(F("Double press detected"));
    activateRelay(doublePressTime);
    waitingForSecondPress = false;
  }
}

// Activate relay for a given duration (milliseconds) in non-permanent mode
void activateRelay(unsigned long duration) {
  relayState = true;
  digitalWrite(relayPin, HIGH);
  relayStart = millis();
  relayDuration = duration;
  updateLed();

  Serial.print(F("Activated relay for (ms): "));
  Serial.println(duration);
  printStatus();
}

// Update feedback LED: if permanent mode → LED ON; else follow relay state
void updateLed() {
  if (permanentMode) {
    digitalWrite(ledPin, HIGH); // solid ON to show permanent mode
  } else {
    digitalWrite(ledPin, relayState ? HIGH : LOW);
  }
}

// Print current status to Serial for debugging
void printStatus() {
  Serial.print(F("Status: relayState="));
  Serial.print(relayState ? "ON" : "OFF");
  Serial.print(F("  permanentMode="));
  Serial.print(permanentMode ? "YES" : "NO");
  if (!permanentMode && relayState) {
    unsigned long now = millis();
    unsigned long remaining = (relayStart + relayDuration > now) ? (relayStart + relayDuration - now) : 0;
    Serial.print(F("  remaining_ms="));
    Serial.print(remaining);
  }
  Serial.println();
}