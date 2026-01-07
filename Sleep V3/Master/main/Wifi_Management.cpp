#include "Wifi_Management.h"

#include <WiFi.h>
#include <Preferences.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>

// =================================================
// EXTERNAL GLOBAL STATE (DARI main.ino)
// =================================================
extern volatile WifiUIState wifiUIState;
extern volatile UIMode uiMode;

// =================================================
// STORED WIFI
// =================================================
String savedSSID;
String savedPASS;

// =================================================
// AP CONFIG
// =================================================
const char *AP_SSID = "DEVICE-SETUP";
const char *AP_PASS = "12345678";

// =================================================
// TIME CONFIG
// =================================================
static const unsigned long RESTART_DELAY = 3000;

// =================================================
// OBJECT
// =================================================
static AsyncWebServer server(80);
static Preferences prefs;

// =================================================
// WIFI STATE
// =================================================
static volatile WifiState wifiState = WIFI_CONNECTING;

// =================================================
// FLAGS
// =================================================
static bool apStarted = false;

// =================================================
// TIMER
// =================================================
static unsigned long wifiStartMillis = 0;
static unsigned long restartMillis = 0;

// =================================================
// START STA MODE
// =================================================
static void startSTA() {

  WiFi.disconnect(true, true);
  delay(100);  // aman (bukan vTaskDelay)

  WiFi.mode(WIFI_STA);
  WiFi.begin(savedSSID.c_str(), savedPASS.c_str());

  wifiStartMillis = millis();
  apStarted = false;

  wifiState = WIFI_CONNECTING;
  wifiUIState = UI_WIFI_CONNECTING;
  uiMode = UI_MODE_SETUP;
}

// =================================================
// START AP MODE + WEB UI
// =================================================
static void startAP() {

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);

  server.end();

  // =================================================
  // ROOT PAGE (WiFi SETUP + SCAN)
  // =================================================
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *r) {
    int n = WiFi.scanNetworks(false, true);

    String page = R"rawliteral(
    <!DOCTYPE html>
    <html>
    <head>
      <title>ESP32 WiFi Setup</title>
      <meta name="viewport" content="width=device-width, initial-scale=1">
      <style>
        body {
          background:#0f172a;
          color:#e5e7eb;
          font-family:Arial,sans-serif;
          display:flex;
          justify-content:center;
          align-items:center;
          height:100vh;
          margin:0;
        }
        .card {
          background:#1e293b;
          padding:20px;
          border-radius:12px;
          width:100%;
          max-width:360px;
          box-shadow:0 10px 25px rgba(0,0,0,.4);
        }
        h2 { text-align:center; margin-bottom:5px; }
        p  { text-align:center; font-size:14px; color:#94a3b8; }
        label { font-size:14px; }
        select, input {
          width:100%;
          padding:10px;
          margin-top:6px;
          margin-bottom:14px;
          border-radius:8px;
          border:none;
          font-size:14px;
        }
        button {
          width:100%;
          padding:12px;
          border:none;
          border-radius:8px;
          background:#38bdf8;
          color:#020617;
          font-size:16px;
          font-weight:bold;
          cursor:pointer;
        }
        button:hover { background:#0ea5e9; }
        .offline-btn {
          margin-top:14px;
          background:#ef4444;
          color:#fff;
        }
        .offline-btn:hover { background:#dc2626; }
      </style>
    </head>
    <body>
      <div class="card">
        <h2>ESP32 WiFi Setup</h2>
        <p>Configure your network</p>

        <form action="/connect" method="POST">
          <label>WiFi Network</label>
          <select name="ssid">
    )rawliteral";

    if (n <= 0) {
      page += "<option value=\"\">No WiFi Found</option>";
    } else {
      for (int i = 0; i < n; i++) {
        page += "<option value=\"";
        page += WiFi.SSID(i);
        page += "\">";
        page += WiFi.SSID(i);
        page += " (";
        page += String(WiFi.RSSI(i));
        page += " dBm)</option>";
      }
    }

    page += R"rawliteral(
          </select>

          <label>Password</label>
          <input type="password" name="pass" placeholder="WiFi password">

          <button type="submit">Save & Connect</button>
        </form>

        <form action="/bypass" method="GET">
          <button type="submit" class="offline-btn">
            WITHOUT WIFI (Offline Mode)
          </button>
        </form>
      </div>
    </body>
    </html>
    )rawliteral";

    r->send(200, "text/html", page);
  });

  // =================================================
  // SAVE WIFI SUCCESS PAGE
  // =================================================
  server.on("/connect", HTTP_POST, [](AsyncWebServerRequest *r) {
    prefs.putString("ssid", r->getParam("ssid", true)->value());
    prefs.putString("pass", r->getParam("pass", true)->value());

    restartMillis = millis();
    wifiState = WIFI_RESTART_PENDING;

    String page = R"rawliteral(
    <!DOCTYPE html>
    <html>
    <head>
      <title>WiFi Saved</title>
      <meta name="viewport" content="width=device-width, initial-scale=1">
      <style>
        body {
          background:#020617;
          color:#e5e7eb;
          font-family:Arial,sans-serif;
          display:flex;
          justify-content:center;
          align-items:center;
          height:100vh;
          margin:0;
        }
        .card {
          background:#1e293b;
          padding:24px;
          border-radius:12px;
          width:100%;
          max-width:360px;
          text-align:center;
          box-shadow:0 10px 25px rgba(0,0,0,.5);
        }
        h2 { color:#38bdf8; }
        p  { font-size:14px; color:#94a3b8; margin-top:8px; }
        .close {
          margin-top:16px;
          font-size:13px;
          color:#22c55e;
        }
      </style>
    </head>
    <body>
      <div class="card">
        <h2>WiFi Saved</h2>
        <p>Device is restarting and connecting to WiFi.</p>
        <p>This may take a few seconds.</p>
        <div class="close">
          Please close this page
        </div>
      </div>
    </body>
    </html>
    )rawliteral";

    r->send(200, "text/html", page);
  });


  // =================================================
  // CONFIRM OFFLINE PAGE
  // =================================================
  server.on("/bypass", HTTP_GET, [](AsyncWebServerRequest *r) {
    String page = R"rawliteral(
    <!DOCTYPE html>
    <html>
    <head>
      <title>Confirm Offline Mode</title>
      <meta name="viewport" content="width=device-width, initial-scale=1">
      <style>
        body {
          background:#0f172a;
          color:#e5e7eb;
          font-family:Arial,sans-serif;
          display:flex;
          justify-content:center;
          align-items:center;
          height:100vh;
          margin:0;
        }
        .card {
          background:#1e293b;
          padding:20px;
          border-radius:12px;
          width:100%;
          max-width:360px;
          text-align:center;
          box-shadow:0 10px 25px rgba(0,0,0,.4);
        }
        h2 { margin-bottom:10px; }
        p  { font-size:14px; color:#94a3b8; }
        .warn {
          color:#f87171;
          font-size:14px;
          margin:12px 0;
        }
        button {
          width:100%;
          padding:12px;
          margin-top:10px;
          border:none;
          border-radius:8px;
          font-size:15px;
          font-weight:bold;
          cursor:pointer;
        }
        .yes {
          background:#ef4444;
          color:#fff;
        }
        .no {
          background:#334155;
          color:#e5e7eb;
        }
      </style>
    </head>
    <body>
      <div class="card">
        <h2>Are you sure?</h2>
        <p class="warn">
          Device will go offline.<br>
          WiFi and internet access will be disabled.
        </p>

        <form action="/bypass_confirm" method="GET">
          <button class="yes">YES, GO OFFLINE</button>
        </form>

        <form action="/" method="GET">
          <button class="no">CANCEL</button>
        </form>
      </div>
    </body>
    </html>
    )rawliteral";

    r->send(200, "text/html", page);
  });


  // =================================================
  // OFFLINE SUCCESS PAGE
  // =================================================
  server.on("/bypass_confirm", HTTP_GET, [](AsyncWebServerRequest *r) {
    // hanya set state (AMAN)
    wifiReady = false;
    firebaseReady = false;
    offlineMode = true;

    wifiState = WIFI_OFF_PENDING;
    wifiUIState = UI_IDLE;

    String page = R"rawliteral(
    <!DOCTYPE html>
    <html>
    <head>
      <title>Offline Mode</title>
      <meta name="viewport" content="width=device-width, initial-scale=1">
      <style>
        body {
          background:#020617;
          color:#e5e7eb;
          font-family:Arial,sans-serif;
          display:flex;
          justify-content:center;
          align-items:center;
          height:100vh;
          margin:0;
        }
        .card {
          background:#1e293b;
          padding:24px;
          border-radius:12px;
          width:100%;
          max-width:360px;
          text-align:center;
          box-shadow:0 10px 25px rgba(0,0,0,.5);
        }
        h2 { color:#f87171; }
        p  { font-size:14px; color:#94a3b8; margin-top:8px; }
        .close {
          margin-top:16px;
          font-size:13px;
          color:#38bdf8;
        }
      </style>
    </head>
    <body>
      <div class="card">
        <h2>Offline Mode Enabled</h2>
        <p>Device will go offline now.</p>
        <p>WiFi and internet connection are disabled.</p>
        <div class="close">
          Please close this page
        </div>
      </div>
    </body>
    </html>
    )rawliteral";

    r->send(200, "text/html", page);
  });


  server.begin();

  wifiState = WIFI_AP_MODE;
  wifiUIState = UI_AP_INSTRUCTION;
  uiMode = UI_MODE_SETUP;
}

// =================================================
// TASK WIFI (LOGIC ONLY)
// =================================================
static void TaskWiFi(void *pv) {

  for (;;) {

    switch (wifiState) {

      // =============================
      // WIFI CONNECTING
      // =============================
      case WIFI_CONNECTING:
        {

          if (WiFi.status() == WL_CONNECTED) {

            wifiReady = true;
            firebaseReady = false;  // Firebase init nanti

            wifiState = WIFI_NORMAL;
            wifiUIState = UI_WIFI_SUCCESS;
            uiMode = UI_MODE_NORMAL;
            apStarted = false;

          } else if (!apStarted && (millis() - wifiStartMillis > WIFI_TIMEOUT)) {

            apStarted = true;
            wifiUIState = UI_WIFI_FAILED;
            startAP();
          }
          break;
        }

      // =============================
      // WIFI AP MODE
      // =============================
      case WIFI_AP_MODE:
        {

          wifiReady = false;
          firebaseReady = false;

          uint8_t c = WiFi.softAPgetStationNum();
          wifiUIState = (c == 0) ? UI_AP_INSTRUCTION : UI_AP_QR;
          break;
        }

      // =============================
      // RESTART PENDING
      // =============================
      case WIFI_RESTART_PENDING:
        {

          if (millis() - restartMillis > RESTART_DELAY) {
            ESP.restart();
          }
          break;
        }

        // =============================
        // WIFI OFF
        // =============================
      case WIFI_OFF_PENDING:
        {
          server.end();
          WiFi.disconnect(true, true);
          WiFi.mode(WIFI_OFF);

          wifiState = WIFI_BYPASS;
          break;
        }

      // =============================
      // OFFLINE / WITHOUT WIFI
      // =============================
      case WIFI_BYPASS:
        {
          wifiReady = false;
          firebaseReady = false;
          offlineMode = true;
          break;
        }

      default:
        break;
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// =================================================
// PUBLIC API
// =================================================
void wifiManagementSetup() {

  prefs.begin("wifi", false);
  savedSSID = prefs.getString("ssid", "");
  savedPASS = prefs.getString("pass", "");

  if (savedSSID.length() > 0) startSTA();
  else startAP();
}

void wifiManagementStartTask() {
  xTaskCreatePinnedToCore(
    TaskWiFi,
    "TaskWiFi",
    4096,
    NULL,
    3,
    NULL,
    0);
}

void clearWiFiCredentials() {
  Serial.println("[RESET] Clearing WiFi credentials...");
  prefs.begin("wifi", false);
  prefs.clear();
  prefs.end();
}

WifiState wifiGetState() {
  return wifiState;
}
