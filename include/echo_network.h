#pragma once

#include <Arduino.h>

// Wi-Fi AP + Web UI + Wi-Fi scan + BLE scan.
// This module does not transmit disruptive RF/BLE traffic.
void bootMark(const char* stage);  // определена в main.cpp
void echoNetworkBegin();
void echoNetworkLoop();

String echoNetworkApSsid();
String echoNetworkApPassword();
String echoNetworkApIp();
