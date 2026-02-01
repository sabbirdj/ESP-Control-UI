/*
 * Hackheld Vega ESP-NOW Transmitter (ESP8266)
 * 6-button macro keypad transmitter
 *
 * Sends button presses to ESP32 receiver via ESP-NOW
 * Paired with ESP32 MAC: D4:8A:FC:CE:E8:A4
 */

#include <ESP8266WiFi.h>
#include <espnow.h>

// ============== MAC Addresses ==============
// ESP32 Receiver MAC (peer to send to)
uint8_t esp32MAC[] = {0xD4, 0x8A, 0xFC, 0xCE, 0xE8, 0xA4};

// ============== Button Configuration ==============
// Hackheld Vega button pinout (User Specified):
// Button 1 = Left (D0/GPIO16)
// Button 2 = Right (D7/GPIO13)
// Button 3 = Up (D5/GPIO14)
// Button 4 = Down (D6/GPIO12)
// Button 5 = A (D4/GPIO2)
// Button 6 = B (D3/GPIO0)
const int buttonPins[6] = {16, 13, 14, 12, 2, 0};
bool lastButtonState[6] = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};
unsigned long lastDebounceTime[6] = {0};
const unsigned long debounceDelay = 50;

// ============== Data Structure ==============
typedef struct {
  uint8_t buttonId; // 1-6
  uint8_t state;    // 0=released, 1=pressed
} ButtonData;

ButtonData buttonData;

// ============== Send Callback ==============
void onDataSent(uint8_t *macAddr, uint8_t status) {
  Serial.printf("Send status: %s\n", status == 0 ? "OK" : "FAIL");
}

// ============== Setup ==============
void setup() {
  Serial.begin(9600); // 9600 for compatibility with Leonardo
  // Serial1 removed to prevent conflict with Key A (GPIO 2)
  Serial.println("\n=== Hackheld Vega Transmitter ===");

  // Initialize button pins with internal pull-up
  for (int i = 0; i < 6; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
  }
  Serial.println("Buttons initialized");

  // Set WiFi mode for ESP-NOW
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  // Print own MAC address
  Serial.print("Vega MAC: ");
  Serial.println(WiFi.macAddress());

  // Initialize ESP-NOW
  if (esp_now_init() != 0) {
    Serial.println("ESP-NOW init failed!");
    return;
  }
  Serial.println("ESP-NOW initialized");

  // Set role as controller (sender)
  esp_now_set_self_role(ESP_NOW_ROLE_CONTROLLER);

  // Register send callback
  esp_now_register_send_cb(onDataSent);

  // Add ESP32 receiver as peer
  if (esp_now_add_peer(esp32MAC, ESP_NOW_ROLE_SLAVE, 0, NULL, 0) != 0) {
    Serial.println("Failed to add peer");
  } else {
    Serial.println("ESP32 peer added");
    Serial.printf("ESP32 MAC: %02X:%02X:%02X:%02X:%02X:%02X\n", esp32MAC[0],
                  esp32MAC[1], esp32MAC[2], esp32MAC[3], esp32MAC[4],
                  esp32MAC[5]);
  }

  Serial.println("Ready to transmit button presses...");
}

// ============== Main Loop ==============
void loop() {
  for (int i = 0; i < 6; i++) {
    bool currentState = digitalRead(buttonPins[i]);

    // Debounce check
    if (currentState != lastButtonState[i]) {
      if (millis() - lastDebounceTime[i] > debounceDelay) {
        lastDebounceTime[i] = millis();
        lastButtonState[i] = currentState;

        // Button state changed
        buttonData.buttonId = i + 1; // 1-6
        buttonData.state =
            (currentState == LOW) ? 1 : 0; // LOW = pressed (pull-up)

        // Send via ESP-NOW
        esp_now_send(esp32MAC, (uint8_t *)&buttonData, sizeof(buttonData));

        // Send via Serial1 (UART to Leonardo)
        // Send via Serial (UART to Leonardo)
        // Note: Leonardo ignores non-command strings
        Serial.printf("<BTN:%d:%d>", buttonData.buttonId, buttonData.state);

        Serial.printf("Button %d %s\n", buttonData.buttonId,
                      buttonData.state ? "PRESSED" : "RELEASED");
      }
    }
  }

  delay(5); // Small delay for stability
}
