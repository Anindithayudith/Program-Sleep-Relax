#ifndef WIFI_MANAGEMENT_H
#define WIFI_MANAGEMENT_H

#include <Arduino.h>

// ================================
// WIFI LOGIC STATE
// ================================
enum WifiState {
  WIFI_CONNECTING,
  WIFI_AP_MODE,
  WIFI_NORMAL,
  WIFI_RESTART_PENDING,
  WIFI_BYPASS,
  WIFI_OFF_PENDING
};

// ================================
// WIFI UI STATE (UNTUK TaskUI)
// ================================
enum WifiUIState {
  UI_IDLE,
  UI_WIFI_CONNECTING,
  UI_WIFI_SUCCESS,
  UI_WIFI_FAILED,
  UI_AP_INSTRUCTION,
  UI_AP_QR
};

// ================================
// UI MODE
// ================================
enum UIMode {
  UI_MODE_SETUP,
  UI_MODE_NORMAL
};

// ================================
// WIFI CONFIG
// ================================
constexpr unsigned long WIFI_TIMEOUT = 10000;
extern volatile bool wifiReady;
extern volatile bool firebaseReady;
extern volatile bool offlineMode;

// =================================================
// STORED WIFI
// =================================================
extern String savedSSID;
extern String savedPASS;

// =================================================
// AP CONFIG
// =================================================
extern const char* AP_SSID;
extern const char* AP_PASS;

// ================================
// PUBLIC API
// ================================
void wifiManagementSetup();
void wifiManagementStartTask();
void clearWiFiCredentials();
WifiState wifiGetState();

#endif
