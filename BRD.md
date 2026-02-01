**BUSINESS REQUIREMENTS DOCUMENT**

**Wireless Programmable Macro Keypad**

*ESP-NOW + WebHID with Multimedia & Volume Control*

  --------------------- -------------------------------------------------
  **Version**           3.0 - Added Multimedia Controls

  **Date**              February 1, 2026
  --------------------- -------------------------------------------------

1\. Executive Summary

This document outlines a wireless programmable macro keypad system using
the Hackheld Vega (ESP8266) with 6 buttons, ESP32 WROOM-32 as a wireless
gateway, and Leonardo Beetle for USB HID emulation. The system supports
keyboard commands, multimedia controls (play, pause, next, previous),
and volume control (volume up/down, mute, volume scroll) via WebHID
configuration.

2\. System Architecture Overview

2.1 Component Summary

  ----------------------- ----------------------- -----------------------
  **Component**           **Device**              **Primary Function**

  Handheld Controller     Hackheld Vega (ESP8266) 6 buttons, config
                                                  storage, wireless
                                                  transmitter

  Wireless Gateway        ESP32 WROOM-32 v1       ESP-NOW relay, no
                                                  storage

  USB HID Interface       Leonardo Beetle         Multi-HID: Keyboard +
                                                  Consumer Control +
                                                  WebHID
  ----------------------- ----------------------- -----------------------

2.2 Data Flow Diagrams

Configuration Flow

Browser (WebHID) → Leonardo → ESP32 (UART) → Hackheld Vega (ESP-NOW) →
Storage

Button Press Flow

Hackheld Vega → ESP32 (ESP-NOW) → Leonardo (UART) → PC (USB Multi-HID)

2.3 Key Design Principles

-   Hackheld Vega stores ALL configuration data (ESP32 stores nothing)

-   ESP32 acts purely as a bidirectional relay/gateway

-   Leonardo provides composite USB device with THREE HID interfaces

-   Support for keyboard keys, multimedia controls, and volume
    adjustment

-   No WiFi infrastructure or internet connection required

3\. Functional Requirements

3.1 HID Interface Types

FR-HID-01: Composite USB Device

Leonardo Beetle shall implement a composite USB device with three
interfaces:

-   Interface 0: HID Keyboard (standard keyboard keys and modifiers)

-   Interface 1: HID Consumer Control (multimedia and volume controls)

-   Interface 2: Raw HID (WebHID configuration interface)

3.2 Supported Control Types

FR-CTRL-01: Keyboard Controls

-   Standard alphanumeric keys (A-Z, 0-9)

-   Modifier keys (Ctrl, Alt, Shift, Win/Cmd)

-   Function keys (F1-F12)

-   Special keys (Esc, Tab, Enter, Backspace, Delete, etc.)

-   Navigation keys (Arrow keys, Home, End, Page Up/Down)

-   Key combinations (e.g., Ctrl+C, Alt+Tab, Win+D)

FR-CTRL-02: Multimedia Controls

-   Play/Pause

-   Next Track

-   Previous Track

-   Stop

-   Fast Forward

-   Rewind

-   Scan Next Track

-   Scan Previous Track

FR-CTRL-03: Volume Controls

-   Volume Up (single press)

-   Volume Down (single press)

-   Volume Mute/Unmute toggle

-   Volume Scroll (continuous adjustment via button hold)

FR-CTRL-04: Volume Scroll Behavior

-   Button hold detection: If button held \>500ms, activate scroll mode

-   Continuous volume adjustment while button is held

-   Adjustable scroll speed (configurable steps per second)

-   Visual/audio feedback on scroll activation (optional)

3.3 Configuration System (WebHID)

-   Web app connects to Leonardo via WebHID API (Chrome/Edge)

-   User assigns any control type to each button (keyboard, multimedia,
    volume)

-   Support for button press modes: Single press, Long press, Double
    press

-   Configuration transmitted: Browser → Leonardo → ESP32 → Hackheld
    Vega

-   Hackheld Vega stores config in EEPROM/SPIFFS

-   Configuration persists across power cycles

-   Support for import/export as JSON files

3.4 Button Execution System

-   User presses button on Hackheld Vega

-   Hackheld Vega detects press type (short/long/double)

-   Hackheld Vega retrieves mapping from stored config

-   Command sent via ESP-NOW to ESP32 with control type flag

-   ESP32 forwards to Leonardo via UART with control type

-   Leonardo executes via appropriate USB HID interface

4\. Technical Specifications

4.1 USB HID Descriptor Configuration

HID Report Descriptor Structure

**Interface 0 - HID Keyboard:**

-   Usage Page: Generic Desktop (0x01)

-   Usage: Keyboard (0x06)

-   Report Size: 8 bytes (standard boot keyboard)

**Interface 1 - HID Consumer Control:**

-   Usage Page: Consumer (0x0C)

-   Usage: Consumer Control (0x01)

-   Report Size: 2 bytes

-   Supports: Play/Pause, Volume Up/Down, Mute, Track Next/Previous

**Interface 2 - Raw HID:**

-   Usage Page: Vendor Defined (0xFF00)

-   Report Size: 64 bytes

-   Used for WebHID configuration

4.2 Communication Protocols

  ----------------- -----------------------------------------------------
  **Protocol**      **Details**

  **ESP-NOW**       Bidirectional wireless between Hackheld Vega and
                    ESP32. 2.4GHz, 250-byte payload, \<50ms latency

  **UART**          Serial between Leonardo and ESP32. 9600 baud, 8N1,
                    bidirectional with control type flags

  **WebHID**        Browser to Leonardo. Chrome/Edge only. 64-byte HID
                    reports for configuration

  **USB HID**       Leonardo to PC. Composite device: Interface 0
                    (Keyboard) + Interface 1 (Consumer) + Interface 2
                    (Raw HID)
  ----------------- -----------------------------------------------------

4.3 UART Command Protocol

**Command Format:** \<TYPE:ACTION:PARAM\>

**Keyboard Commands:**

-   \<KEY:0x41\> - Press \'A\' key

-   \<COMBO:CTRL+C\> - Press Ctrl+C

-   \<MACRO:text\> - Type text string

**Multimedia Commands:**

-   \<MEDIA:PLAY\> - Play/Pause

-   \<MEDIA:NEXT\> - Next track

-   \<MEDIA:PREV\> - Previous track

-   \<MEDIA:STOP\> - Stop playback

**Volume Commands:**

-   \<VOL:UP\> - Volume up (single step)

-   \<VOL:DOWN\> - Volume down (single step)

-   \<VOL:MUTE\> - Toggle mute

-   \<VOL:SCROLL_UP:duration\> - Continuous volume up

-   \<VOL:SCROLL_DOWN:duration\> - Continuous volume down

5\. Use Cases

5.1 Media Player Control

**Configuration:**

-   Button 1: Play/Pause

-   Button 2: Next Track

-   Button 3: Previous Track

-   Button 4: Volume Up

-   Button 5: Volume Down (short press) / Volume Scroll Down (long
    press)

-   Button 6: Mute Toggle

5.2 Streaming Setup

**Configuration:**

-   Button 1: Push-to-Talk (Ctrl+Shift+M)

-   Button 2: Mute Audio

-   Button 3: Volume Scroll (hold to adjust stream volume)

-   Button 4: Scene Switch (F1-F6)

-   Button 5: Start/Stop Recording

-   Button 6: Play/Pause Music

5.3 Productivity Workflow

**Configuration:**

-   Button 1: Copy (Ctrl+C)

-   Button 2: Paste (Ctrl+V)

-   Button 3: Undo (Ctrl+Z)

-   Button 4: Volume Control (scroll mode)

-   Button 5: Window Switcher (Alt+Tab)

-   Button 6: Mute for Video Calls

6\. Development Phases

1.  Phase 1: ESP-NOW communication (Hackheld Vega ↔ ESP32)

2.  Phase 2: UART relay with control type flags (ESP32 ↔ Leonardo)

3.  Phase 3: Leonardo composite USB HID (Keyboard + Consumer Control +
    Raw HID)

4.  Phase 4: Implement Consumer Control HID for multimedia/volume

5.  Phase 5: WebHID web application with multimedia control
    configuration

6.  Phase 6: Volume scroll detection and implementation on Hackheld Vega

7.  Phase 7: Configuration storage on Hackheld Vega

8.  Phase 8: Macro system implementation

9.  Phase 9: Testing and optimization

7\. Technical Challenges & Solutions

7.1 Composite USB Device Implementation

**Challenge:** Creating composite HID device with Keyboard, Consumer
Control, and Raw HID

**Solution:** Use Arduino HID Project library with custom descriptors,
or implement low-level USB descriptors

7.2 Volume Scroll Detection

**Challenge:** Detecting button hold vs press on ESP8266

**Solution:** Implement timer on button press. If \>500ms, send scroll
command. If released before 500ms, send single volume command

7.3 Consumer Control HID Reports

**Challenge:** Proper HID usage codes for multimedia controls

**Solution:** Use standard HID usage tables: Play/Pause (0xCD), Volume
Up (0xE9), Volume Down (0xEA), Mute (0xE2), Next Track (0xB5), Previous
Track (0xB6)

8\. Success Criteria

-   WebHID successfully configures keyboard, multimedia, and volume
    controls

-   All six buttons can be independently configured for any control type

-   Volume scroll works smoothly on button hold

-   Multimedia controls (play, pause, next, prev) function correctly

-   Configuration successfully stored on Hackheld Vega

-   End-to-end latency \< 100ms for all control types

-   Composite USB device recognized correctly on Windows, macOS, and
    Linux

-   No software installation or drivers required

9\. Arduino Libraries Required

-   HID-Project library (for Consumer Control implementation)

-   ESP-NOW library (for ESP8266 and ESP32)

-   EEPROM or LittleFS library (for config storage on ESP8266)

-   ArduinoJson (for configuration parsing)

*\-\-- End of Document \-\--*