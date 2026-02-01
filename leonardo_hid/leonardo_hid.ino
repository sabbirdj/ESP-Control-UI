/*
 * Leonardo Beetle HID Controller
 * Uses HID-Project library for RawHID + Keyboard + Mouse + Consumer
 * Features: 4 Profiles, Multimedia, Volume, Scroll, Zoom
 */

#include <EEPROM.h>
#include <HID-Project.h>

// ============== Configuration ==============
#define NUM_BUTTONS 6
#define NUM_PROFILES 4
#define EEPROM_MAGIC 0xAF // Changed Magic for Final Clean Defaults
#define EEPROM_START 0

// ============== RawHID Commands ==============
#define CMD_SET_BTN 0x01
#define CMD_GET_BTN 0x02
#define CMD_GET_ALL 0x03
#define CMD_SAVE 0x04
#define CMD_TEST_KEY 0x05
#define CMD_PING 0x06
#define CMD_SWITCH_PROFILE                                                     \
  0x07 // Keep PC command support, but remove Action Type

// ============== Actions ==============
#define ACTION_NONE 0
#define ACTION_KEY 1
#define ACTION_COMBO 2
#define ACTION_TEXT 3
#define ACTION_MEDIA 4
#define ACTION_VOLUME 5
#define ACTION_SCROLL 6
#define ACTION_ZOOM 7
// ACTION_PROFILE Removed

// ============== Modifiers ==============
#define MOD_CTRL 0x01
#define MOD_SHIFT 0x02
#define MOD_ALT 0x04
#define MOD_GUI 0x08

// ============== Data Structures ==============
struct ButtonMapping {
  uint8_t actionType;
  uint8_t modifiers;
  uint16_t keyCode; // Changed to 16-bit to support full HID usages
  char text[32];
};

ButtonMapping profiles[NUM_PROFILES][NUM_BUTTONS];
uint8_t currentProfile = 0;

// ============== State Tracking for Continuous Actions ==============
// Track which buttons are currently "Held" and what action they are performing
struct ActiveState {
  bool isPressed;
  uint8_t actionType;
  int8_t scrollDir;             // 1 for Up/In, -1 for Down/Out
  unsigned long pressStartTime; // For 1s delay check
  unsigned long lastRepeatTime; // For turbo speed control
};
ActiveState activeButtons[NUM_BUTTONS];

// ============== RawHID Buffer ==============
uint8_t rawhidData[64];

// ============== UART Buffer ==============
char uartBuffer[64];
int uartIndex = 0;
bool uartInCommand = false;

// ============== Forward Declarations ==============
void initDefaults();
void loadFromEEPROM();
void saveToEEPROM();
void handleRawHID();
void handleUARTSerial();
void performContinuousActions();

// ============== Setup ==============
void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);

  Serial.begin(115200);
  Serial1.begin(9600);

  // Initialize HID interfaces
  Consumer.begin();
  Mouse.begin();
  RawHID.begin(rawhidData, sizeof(rawhidData));
  Keyboard.begin();

  loadFromEEPROM();

  // Initialize active states
  for (int i = 0; i < NUM_BUTTONS; i++) {
    activeButtons[i].isPressed = false;
    activeButtons[i].actionType = ACTION_NONE;
    activeButtons[i].scrollDir = 0;
    activeButtons[i].pressStartTime = 0;
    activeButtons[i].lastRepeatTime = 0;
  }

  // Blink Ready
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_BUILTIN, LOW);
    delay(100);
    digitalWrite(LED_BUILTIN, HIGH);
    delay(100);
  }
  digitalWrite(LED_BUILTIN, LOW);

  Serial.println(F("=== MacroPad HID v3.1 Ready ==="));
  Serial.print(F("Current Profile: "));
  Serial.println(currentProfile);
}

// ============== Main Loop ==============
void loop() {
  // Read ALL available HID packets
  while (RawHID.available()) {
    handleRawHID();
  }

  handleUARTSerial();
  performContinuousActions();

  // Heartbeat/Activity LED handled by actions
}

// ============== EEPROM Functions ==============
void initDefaults() {
  currentProfile = 0;
  for (int p = 0; p < NUM_PROFILES; p++) {
    for (int i = 0; i < NUM_BUTTONS; i++) {
      profiles[p][i].actionType = ACTION_NONE;
      profiles[p][i].modifiers = 0;
      profiles[p][i].keyCode = 0;
      memset(profiles[p][i].text, 0, 32);
    }
  }
}

void loadFromEEPROM() {
  int addr = EEPROM_START;
  if (EEPROM.read(addr++) != EEPROM_MAGIC) {
    initDefaults();
    return;
  }

  for (int p = 0; p < NUM_PROFILES; p++) {
    for (int i = 0; i < NUM_BUTTONS; i++) {
      EEPROM.get(addr, profiles[p][i]);
      addr += sizeof(ButtonMapping);
    }
  }
}

void saveToEEPROM() {
  int addr = EEPROM_START;
  EEPROM.write(addr++, EEPROM_MAGIC);

  for (int p = 0; p < NUM_PROFILES; p++) {
    for (int i = 0; i < NUM_BUTTONS; i++) {
      EEPROM.put(addr, profiles[p][i]);
      addr += sizeof(ButtonMapping);
    }
  }
}

// ============== Execution Logic ==============

void executeCombo(uint8_t modifiers, uint16_t keyCode) {
  if (modifiers & MOD_CTRL)
    Keyboard.press(KEY_LEFT_CTRL);
  if (modifiers & MOD_SHIFT)
    Keyboard.press(KEY_LEFT_SHIFT);
  if (modifiers & MOD_ALT)
    Keyboard.press(KEY_LEFT_ALT);
  if (modifiers & MOD_GUI)
    Keyboard.press(KEY_LEFT_GUI);

  if (keyCode != 0) {
    Keyboard.press(KeyboardKeycode(keyCode));
    delay(10);
    Keyboard.release(KeyboardKeycode(keyCode));
  }
  Keyboard.releaseAll();
}

void executeMedia(uint16_t key) { Consumer.write(ConsumerKeycode(key)); }

void executeVolume(uint16_t key) { Consumer.write(ConsumerKeycode(key)); }

// Called when a button is PRESSED
void onPress(int btnIdx) {
  if (btnIdx < 0 || btnIdx >= NUM_BUTTONS)
    return;

  ButtonMapping *btn = &profiles[currentProfile][btnIdx];
  ActiveState *state = &activeButtons[btnIdx];

  state->isPressed = true;
  state->actionType = btn->actionType;
  state->pressStartTime = millis(); // Record start time
  state->lastRepeatTime = millis();

  switch (btn->actionType) {
  case ACTION_KEY:
    // Immediate Single Click
    Keyboard.press(KeyboardKeycode(btn->keyCode));
    delay(5);
    Keyboard.release(KeyboardKeycode(btn->keyCode));
    break;
  case ACTION_COMBO:
    executeCombo(btn->modifiers, btn->keyCode);
    break;
  case ACTION_TEXT:
    Keyboard.print(btn->text);
    break;
  case ACTION_MEDIA:
    executeMedia(btn->keyCode);
    break;
  case ACTION_VOLUME:
    // For Single Press Volume Keys
    executeVolume(btn->keyCode);
    break;
  case ACTION_SCROLL:
    // Continuous Action: Set up state
    // keyCode: 0=Up, 1=Down
    state->scrollDir = (btn->keyCode == 0) ? 1 : -1;
    Mouse.move(0, 0, state->scrollDir); // Immediate first move
    break;
  case ACTION_ZOOM:
    // Continuous Action: Zoom is Ctrl + Scroll
    // keyCode: 0=In, 1=Out
    state->scrollDir = (btn->keyCode == 0) ? 1 : -1;
    Keyboard.press(KEY_LEFT_CTRL);
    Mouse.move(0, 0, state->scrollDir);
    // NOTE: We keep CTRL pressed in loop() while this action is active
    break;
  }
}

// Called when a button is RELEASED
void onRelease(int btnIdx) {
  if (btnIdx < 0 || btnIdx >= NUM_BUTTONS)
    return;

  ActiveState *state = &activeButtons[btnIdx];

  // Clean up Continuous Actions
  if (state->actionType == ACTION_ZOOM) {
    Keyboard.release(KEY_LEFT_CTRL);
  }

  state->isPressed = false;
  state->actionType = ACTION_NONE;
}

// Run in loop() to handle holding buttons
// Run in loop() to handle holding buttons
void performContinuousActions() {
  unsigned long now = millis();
  static unsigned long lastUpdate = 0;

  for (int i = 0; i < NUM_BUTTONS; i++) {
    if (activeButtons[i].isPressed) {
      // Common check: Must hold for > 1 second to enter Turbo/Continuous mode
      if (now - activeButtons[i].pressStartTime > 1000) {

        // Use lastRepeatTime for per-button rate control
        unsigned long repeatInterval = 100; // Default 100ms

        // Faster repeat for Scroll/Zoom/Volume
        if (activeButtons[i].actionType == ACTION_SCROLL ||
            activeButtons[i].actionType == ACTION_ZOOM ||
            activeButtons[i].actionType == ACTION_VOLUME) {
          repeatInterval = 50;
        }

        if (now - activeButtons[i].lastRepeatTime > repeatInterval) {

          if (activeButtons[i].actionType == ACTION_SCROLL) {
            Mouse.move(0, 0, activeButtons[i].scrollDir);
          } else if (activeButtons[i].actionType == ACTION_ZOOM) {
            Keyboard.press(KEY_LEFT_CTRL); // Ensure modifiers held
            Mouse.move(0, 0, activeButtons[i].scrollDir);
          } else if (activeButtons[i].actionType == ACTION_VOLUME) {
            executeVolume(profiles[currentProfile][i].keyCode);
          } else if (activeButtons[i].actionType == ACTION_KEY) {
            Keyboard.press(
                KeyboardKeycode(profiles[currentProfile][i].keyCode));
            delay(5);
            Keyboard.release(
                KeyboardKeycode(profiles[currentProfile][i].keyCode));
          }

          activeButtons[i].lastRepeatTime = now;
        }
      }
    }
  }
}

// ============== RawHID Handler ==============
void handleRawHID() {
  auto bytesAvailable = RawHID.available();
  if (bytesAvailable > 0) {
    digitalWrite(LED_BUILTIN, HIGH);
    RawHID.read();

    uint8_t cmd = rawhidData[0];
    uint8_t response[64] = {0};

    switch (cmd) {
    case CMD_PING:
      response[0] = CMD_PING;
      response[1] = 0x01;
      strcpy((char *)&response[2], "MacroPad v3.1");
      RawHID.write(response, sizeof(response));
      break;

    case CMD_SWITCH_PROFILE:
      // Direct Absolute Switch from PC
      if (rawhidData[1] < NUM_PROFILES) {
        currentProfile = rawhidData[1];
      }
      response[0] = CMD_SWITCH_PROFILE;
      response[1] = currentProfile;
      RawHID.write(response, sizeof(response));
      break;

    case CMD_SET_BTN: {
      uint8_t profileId = rawhidData[1];
      uint8_t btnId = rawhidData[2];

      if (profileId < NUM_PROFILES && btnId >= 1 && btnId <= NUM_BUTTONS) {
        int idx = btnId - 1;
        profiles[profileId][idx].actionType = rawhidData[3];
        profiles[profileId][idx].modifiers = rawhidData[4];
        // Read 16-bit KeyCode (Low Byte first, usually)
        profiles[profileId][idx].keyCode = rawhidData[5] | (rawhidData[6] << 8);

        // Text starts at index 7 now
        memcpy(profiles[profileId][idx].text, &rawhidData[7],
               30); // Reduced size by 1 byte
        profiles[profileId][idx].text[30] = '\0';

        response[0] = CMD_SET_BTN;
        response[1] = 0x01;
        response[2] = btnId;
      }
      RawHID.write(response, sizeof(response));
      break;
    }

    case CMD_GET_BTN: {
      uint8_t profileId = rawhidData[1];
      uint8_t btnId = rawhidData[2];

      if (profileId < NUM_PROFILES && btnId >= 1 && btnId <= NUM_BUTTONS) {
        int idx = btnId - 1;
        response[0] = CMD_GET_BTN;
        response[1] = 0x01;
        response[2] = btnId;
        response[3] = profiles[profileId][idx].actionType;
        response[4] = profiles[profileId][idx].modifiers;
        // Write 16-bit KeyCode
        response[5] = profiles[profileId][idx].keyCode & 0xFF;
        response[6] = (profiles[profileId][idx].keyCode >> 8) & 0xFF;

        memcpy(&response[7], profiles[profileId][idx].text, 31);
      }
      RawHID.write(response, sizeof(response));
      break;
    }

    case CMD_GET_ALL: {
      // Expects profileId in data[1]
      uint8_t profileId = rawhidData[1];
      if (profileId >= NUM_PROFILES)
        profileId = 0;

      for (int i = 0; i < NUM_BUTTONS; i++) {
        memset(response, 0, 64);
        response[0] = CMD_GET_ALL;
        response[1] = i + 1;
        response[2] = NUM_BUTTONS; // Total buttons

        response[3] = profiles[profileId][i].actionType;
        response[4] = profiles[profileId][i].modifiers;
        // Write 16-bit KeyCode
        response[5] = profiles[profileId][i].keyCode & 0xFF;
        response[6] = (profiles[profileId][i].keyCode >> 8) & 0xFF;

        memcpy(&response[7], profiles[profileId][i].text, 31);

        // Tack on Profile ID at the end for verification
        response[63] = profileId;

        RawHID.write(response, sizeof(response));
        delay(20);
      }
      break;
    }

    case CMD_SAVE:
      saveToEEPROM();
      response[0] = CMD_SAVE;
      response[1] = 0x01;
      RawHID.write(response, sizeof(response));
      break;

    case CMD_TEST_KEY:
      // Test only supports specific key/combo test, not Scroll/Zoom yet
      executeCombo(rawhidData[1], rawhidData[2]);
      response[0] = CMD_TEST_KEY;
      response[1] = 0x01;
      RawHID.write(response, sizeof(response));
      break;
    }
    memset(rawhidData, 0, sizeof(rawhidData));
    digitalWrite(LED_BUILTIN, LOW);
  }
}

// ============== UART Handler ==============
void handleUARTSerial() {
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c == '<') {
      uartInCommand = true;
      uartIndex = 0;
    } else if (c == '>') {
      uartInCommand = false;
      uartBuffer[uartIndex] = '\0';

      // Parse: BTN:ID:STATE
      if (strncmp(uartBuffer, "BTN:", 4) == 0) {
        int btnId = uartBuffer[4] - '0';
        int state = uartBuffer[6] - '0'; // 1=Press, 0=Release

        if (btnId >= 1 && btnId <= NUM_BUTTONS) {
          if (state == 1) {
            digitalWrite(LED_BUILTIN,
                         LOW); // Blink ON (Active Low or High depending on
                               // board, usually High for Leo)
            onPress(btnId - 1);
            delay(10);
            digitalWrite(LED_BUILTIN, HIGH);
          } else {
            onRelease(btnId - 1);
          }
        }
      }
      uartIndex = 0;
    } else if (uartInCommand && uartIndex < 63) {
      uartBuffer[uartIndex++] = c;
    }
  }
}
