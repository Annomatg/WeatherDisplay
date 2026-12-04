#pragma once

#include <Arduino.h>
#include <Adafruit_GFX.h>

namespace device {

constexpr int PANEL_WIDTH = 64;
constexpr int PANEL_HEIGHT = 16;

bool connectWifi(uint32_t timeoutMs = 20000);
bool ensureWifi();
void wifiOff();
void initBluetooth();
bool connectPanel();
void disconnectPanel();

bool writeRaw(const uint8_t* data, size_t len);
void resetAck();
int waitAck(uint32_t timeoutMs);
uint8_t lastAckType();

GFXcanvas16& canvas();
bool showCanvas();
}