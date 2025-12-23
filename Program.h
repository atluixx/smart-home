#pragma once
#include <WiFi.h>
#include <Wire.h>
#include <ESP32Servo.h>
#include <LiquidCrystal_I2C.h>
#include <dht11.h>
#include "MFRC522_I2C.h"
#include <BuzzerESP32.h>

class Program {
public:
  static void begin();
  static void loop();
};
