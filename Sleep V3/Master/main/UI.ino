// --- Variabel untuk koordinat dan ukuran ---
#define ICON_Y 10
#define TEXT_Y 18

// Posisi untuk Ikon dan Teks Suhu
#define TEMP_ICON_X 20
#define TEMP_TEXT_X 30

// Posisi untuk Ikon dan Teks Kelembaban
#define HUMIDITY_ICON_X 85
#define HUMIDITY_TEXT_X 110

// Posisi untuk Ikon dan Teks Cahaya
#define LIGHT_ICON_X 175
#define LIGHT_TEXT_X 205

// Posisi Ikon WiFi (di kanan atas)
#define WIFI_ICON_X 280
#define WIFI_ICON_Y 10

bool wifistatus = false;
bool showIcon = false;
bool initial = true;
static bool apUiDrawn = false;
static bool qrUiDrawn = false;
int lastHumi = 0;
int lastTemp = 0;
int lastLux = 0;
byte omm = 99;
byte odd = 99;

void drawCentreString(String text, int y) {
  int xPos = (tft.width() - tft.textWidth(text)) / 2;
  tft.drawString(text, xPos, y);
}

void displaySensorData(const SensorData_t &d) {
  // ----- TAMPILKAN IKON -----
  if (!showIcon) {
    tft.fillScreen(TFT_BLACK);
    vTaskDelay(10);
    tft.pushImage(TEMP_ICON_X, ICON_Y, TEMP_WIDTH, TEMP_HEIGHT, iconTemp);
    tft.pushImage(HUMIDITY_ICON_X, ICON_Y, HUMIDITY_WIDTH, HUMIDITY_HEIGHT, iconHumidity);
    tft.pushImage(LIGHT_ICON_X, ICON_Y, LIGHT_WIDTH, LIGHT_HEIGHT, iconLight);
    showIcon = true;
  }

  // ----- TAMPILKAN DATA SENSOR -----
  tft.setFreeFont(&FreeSans9pt7b);
  tft.setTextColor(TFT_WHITE);

  String tempStr = String(constrain(d.Temp, 0, 100)) + "C";
  String humiStr = String(constrain(d.Humi, 0, 100)) + "%";
  String luxStr = String(constrain(d.Lux, 0, 300)) + " Lux";

  //Clear Data sensor LCD TFT
  if (lastTemp != d.Temp) {
    int widthT = tft.textWidth(tempStr) + 15;
    tft.fillRect(TEMP_TEXT_X, TEXT_Y, widthT, 30, TFT_BLACK);  //Temp
    lastTemp = d.Temp;
  }

  if (lastHumi != d.Humi) {
    int widthH = tft.textWidth(humiStr) + 15;
    tft.fillRect(HUMIDITY_TEXT_X, TEXT_Y, widthH, 30, TFT_BLACK);  //Humi
    lastHumi = d.Humi;
  }

  if (lastLux != d.Lux) {
    int widthL = tft.textWidth(luxStr) + 15;
    tft.fillRect(LIGHT_TEXT_X, TEXT_Y, widthL, 30, TFT_BLACK);  //Lux
    lastLux = d.Lux;
  }

  //Write Data sensor LCD TFT
  tft.drawString(tempStr, TEMP_TEXT_X, TEXT_Y);
  tft.drawString(humiStr, HUMIDITY_TEXT_X, TEXT_Y);
  tft.drawString(luxStr, LIGHT_TEXT_X, TEXT_Y);
}

void displaySession() {
  int color = SessionData.user ? TFT_GREEN : TFT_RED;
  tft.fillCircle(300, 154, 6, color);
}

void displayClock() {
  timeClient.update();
  String currentTime = getTime();
  String currentDate = getDate();

  //Parsing time
  int HH = currentTime.substring(0, 2).toInt();
  int MM = currentTime.substring(3, 5).toInt();
  int SS = currentTime.substring(6, 8).toInt();
  int DAY = currentDate.substring(0, 2).toInt();

  // Format HH:MM
  char timeStr[6];
  sprintf(timeStr, "%02d %02d", HH, MM);

  tft.setFreeFont(&dseg7_classic_latin_700_normal32pt7b);

  // Blinking titik dua (perhitungan detik)
  int xcolonPos = tft.textWidth(":");
  if (SS % 2) {
    tft.setTextColor(0x39C4);
  } else {
    tft.setTextColor(TFT_WHITE);
  }
  tft.drawString(":", (tft.width() - xcolonPos) / 2, 60);

  // Jam
  if (omm != MM) {
    String bg = "88:88";
    int textWidth = tft.textWidth(bg);
    int x = (tft.width() - textWidth) / 2;
    int y = 60;

    // Clear BG + Jam
    tft.fillRect(x, y, textWidth, 72, TFT_BLACK);

    // Jam BG
    tft.setTextColor(0x39C4);
    tft.drawString(bg, x, y);

    // Draw Jam
    tft.setTextColor(TFT_WHITE);
    tft.drawString(timeStr, x, y);

    omm = MM;
  }

  // View tanggal
  if (odd != DAY) {
    tft.setFreeFont(&FreeSans9pt7b);
    int textWidth = tft.textWidth(currentDate);
    int x = (tft.width() - textWidth) / 2;
    int y = 138;

    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(currentDate, x, y);

    odd = DAY;
  }
}


void displayWifiStatus() {
  static bool lastConnected = false;
  bool currentStatus = (WiFi.status() == WL_CONNECTED);

  // Hanya update jika status berubah atau ingin membuat efek berkedip
  if (currentStatus != lastConnected || !currentStatus) {
    // Bersihkan area ikon WiFi
    tft.fillRect(WIFI_ICON_X, WIFI_ICON_Y, ICONWIFICON_WIDTH, ICONWIFICON_HEIGHT, TFT_BLACK);

    if (currentStatus) {
      if (!firebaseReady) initFirebase();
      tft.pushImage(WIFI_ICON_X, WIFI_ICON_Y, ICONWIFICON_WIDTH, ICONWIFICON_HEIGHT, iconWifiCon);
    } else {
      if ((millis() / 500) % 2 == 0) {
        tft.pushImage(WIFI_ICON_X, WIFI_ICON_Y, ICONWIFIDIS_WIDTH, ICONWIFIDIS_HEIGHT, iconWifiDis);
      }
    }
  }

  lastConnected = currentStatus;
}

static void showAPInstruction() {

  static bool apUiDrawn = false;
  if (apUiDrawn) return;
  apUiDrawn = true;

  tft.fillScreen(TFT_BLACK);

  int w = tft.width();   // 172
  int h = tft.height();  // 320

  // =============================
  // HEADER
  // =============================
  tft.setFreeFont(&FreeSansBold9pt7b);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);

  String title = "WIFI SETUP MODE";
  int tx = (w - tft.textWidth(title)) / 2;
  tft.drawString(title, tx, 18);

  tft.setFreeFont(&FreeSans9pt7b);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);

  String subtitle = "Connect to configure WiFi";
  int sx = (w - tft.textWidth(subtitle)) / 2;
  tft.drawString(subtitle, sx, 38);

  // =============================
  // SSID BLOCK
  // =============================
  int blockY = 70;

  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  String ssidLabel = "SSID";
  tft.drawString(ssidLabel, (w - tft.textWidth(ssidLabel)) / 2, blockY);

  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(AP_SSID,
                 (w - tft.textWidth(AP_SSID)) / 2,
                 blockY + 20);

  // divider
  tft.drawFastHLine(20, blockY + 40, w - 40, TFT_DARKGREY);

  // =============================
  // PASSWORD BLOCK
  // =============================
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  String passLabel = "PASSWORD";
  tft.drawString(passLabel,
                 (w - tft.textWidth(passLabel)) / 2,
                 blockY + 54);

  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(AP_PASS,
                 (w - tft.textWidth(AP_PASS)) / 2,
                 blockY + 74);

  tft.drawFastHLine(20, blockY + 96, w - 40, TFT_DARKGREY);
}

void showAPQRInstruction() {

  static bool qrUiDrawn = false;
  if (qrUiDrawn) return;
  qrUiDrawn = true;

  tft.fillScreen(TFT_BLACK);

  int w = tft.width();    // 320
  int h = tft.height();   // 172

  // =============================
  // HEADER
  // =============================
  tft.setFreeFont(&FreeSansBold9pt7b);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);

  String title = "WIFI SETUP";
  tft.drawString(
    title,
    (w - tft.textWidth(title)) / 2,
    10
  );

  // =============================
  // QR CODE (LEFT)
  // =============================
  String url = "http://" + WiFi.softAPIP().toString();

  const int qrScale = 4;                 
  const int qrSizePx = 35 * qrScale;     

  int qrX = 20;
  int qrY = 50;                          

  qr.drawAt(qrX, qrY, url.c_str(), qrScale);

  // =============================
  // INSTRUCTION (RIGHT)
  // =============================
  int textX = qrX + qrSizePx + 10;       
  int textW = w - textX - 14;
  int textY = qrY + 12;

  tft.setFreeFont(&FreeSans9pt7b);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);

  // Line 1
  String l1 = "Scan QR code";
  tft.drawString(l1, textX, textY);

  // Line 2
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  String l2 = "or open browser";
  tft.drawString(l2, textX, textY + 22);

  // Line 3 (IP)
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  String ip = "192.168.4.1";
  tft.drawString(ip, textX, textY + 46);
}

void renderWifiSetupUI() {

  static WifiUIState lastState = UI_IDLE;
  static unsigned long stateEnterMillis = 0;
  static unsigned long lastTick = 0;
  static int countdown = WIFI_TIMEOUT / 1000;

  const int w = tft.width();    
  const int h = tft.height();   

  // =============================
  // STATE CHANGE DETECTION
  // =============================
  if (wifiUIState != lastState) {

    apUiDrawn = false;
    qrUiDrawn = false;

    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setFreeFont(&FreeSans9pt7b);

    stateEnterMillis = millis();

    // Hitung posisi icon CENTER
    int iconX = (w - ICONWIFISETUP_WIDTH) / 2;
    int iconY = -40;   

    switch (wifiUIState) {

      // =============================
      case UI_WIFI_CONNECTING:
        tft.pushImage(
          iconX,
          iconY,
          ICONWIFISETUP_WIDTH,
          ICONWIFISETUP_HEIGHT,
          iconWifiSetup
        );

        drawCentreString("Connecting to", 120);
        drawCentreString(savedSSID, 140);

        countdown = WIFI_TIMEOUT / 1000;
        lastTick = millis();
        break;

      // =============================
      case UI_WIFI_SUCCESS:
        tft.pushImage(
          iconX,
          iconY,
          ICONWIFISETUP_WIDTH,
          ICONWIFISETUP_HEIGHT,
          iconWifiSetup
        );

        drawCentreString("Connection Successful!", 120);
        drawCentreString(
          "IP: " + WiFi.localIP().toString(),
          140
        );
        vTaskDelay(300);
        break;

      // =============================
      case UI_WIFI_FAILED:
        tft.pushImage(
          iconX,
          iconY,
          ICONWIFISETUP_WIDTH,
          ICONWIFISETUP_HEIGHT,
          iconWifiSetDis
        );

        drawCentreString("Connection Failed", 120);
        vTaskDelay(300);
        break;

      // =============================
      case UI_AP_INSTRUCTION:
        showAPInstruction();
        break;

      // =============================
      case UI_AP_QR:
        showAPQRInstruction();
        break;

      default:
        break;
    }

    lastState = wifiUIState;
  }

  // =============================
  // COUNTDOWN (CONNECTING)
  // =============================
  if (wifiUIState == UI_WIFI_CONNECTING) {
    if (millis() - lastTick >= 1000) {
      lastTick = millis();
      countdown--;

      tft.fillRect(w - 48, 4, 44, 18, TFT_BLACK);
      tft.drawString(String(countdown), w - 36, 6);
    }
  }

  // =============================
  // HOLD TIME (SUCCESS / FAILED)
  // =============================
  if (wifiUIState == UI_WIFI_SUCCESS || wifiUIState == UI_WIFI_FAILED) {
    if (millis() - stateEnterMillis < 2000) {
      return;  // tahan tampilan minimal 2 detik
    }
  }
}

void displayOfflineStatus() {

  static bool shown = false;
  if (shown) return;

  tft.setFreeFont(&FreeSans9pt7b);
  tft.setTextColor(TFT_RED, TFT_BLACK);

  String txt = "OFFLINE";
  int w = tft.textWidth(txt);
  int x = tft.width() - w - 6;
  int y = tft.height() - 20;

  tft.fillRect(x - 4, y - 14, w + 8, 18, TFT_BLACK);
  tft.drawString(txt, x, y);

  shown = true;
}
