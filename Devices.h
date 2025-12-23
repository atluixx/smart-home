#pragma once
#include <Arduino.h>

namespace Devices {
// WiFi AP
constexpr const char* SSID = "ESP32-CASA";
constexpr const char* PASS = "12345678";

// FAN
constexpr uint8_t FAN_EN = 19;
constexpr uint8_t FAN_PWM = 18;

// BUTTONS (INPUT_PULLUP)
constexpr uint8_t BTN_LED = 16;  // button 1
constexpr uint8_t BTN_FAN = 27;  // button 2

// NEOPIXEL
constexpr uint8_t NEO_PIN = 26;
constexpr uint16_t NEO_COUNT = 4;

// SERVOS
constexpr uint8_t SERVO_DOOR = 13;
constexpr uint8_t SERVO_WINDOW = 5;

// SENSORS
constexpr uint8_t GAS_PIN = 23;  // digital, LOW = alarm (typical)
constexpr uint8_t PIR_PIN = 14;
constexpr uint8_t PIR_LED = 12;
constexpr uint8_t DHT_PIN = 17;
constexpr uint8_t RAIN_PIN = 34;  // analog

// BUZZER
constexpr uint8_t BUZZER = 25;

// LCD
constexpr uint8_t LCD_ADDR = 0x27;

// RFID (I2C)
constexpr uint8_t RFID_ADDR = 0x28;
constexpr byte UID_OK[4] = { 143, 49, 1, 16 };

// Thresholds / timings
constexpr int RAIN_WET_THRESHOLD = 1500;  // tune!
constexpr uint32_t DOOR_AUTO_MS = 6000;   // auto close after open
}
