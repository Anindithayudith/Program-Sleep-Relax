#include <TFT_eSPI.h>
#include <Firebase_ESP_Client.h>
#include <NTPClient.h>
#include <RTClib.h>
#include <ArduinoJson.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

//=====Local Variabel========
#include "Icons.h"
#include "QRCodeTFT.h"
#include "Wifi_Management.h"

//======Global Variabel=======
volatile WifiUIState wifiUIState = UI_IDLE;
volatile UIMode uiMode = UI_MODE_SETUP;
volatile bool wifiReady = false;
volatile bool firebaseReady = false;
volatile bool offlineMode = false;

/* KONEKSI FIREBASE */
#define API_KEY "AIzaSyBdHSOyqV4kIR--WrsOdbAmx-4U2K3GJ30"
#define DATABASE_URL "https://insomniapp-d884c-default-rtdb.firebaseio.com/"
#define FIREBASE_PROJECT_ID "insomniapp-d884c"
#define USER_EMAIL "ESP32_Insom@gmail.com"
#define USER_PASSWORD "12345678"

/* Define Firebase Data object */
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

//Time
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 7 * 3600);
RTC_DS3231 rtc;

const char *monthNames[] = {
  "Jan", "Feb", "Mar", "Apr", "Mei", "Jun",
  "Jul", "Agu", "Sep", "Okt", "Nov", "Des"
};

//Slave Serial
#define RX 16
#define TX 17

//LED
#define LED_PIN 2

// ===== TFT & QR =====
TFT_eSPI tft = TFT_eSPI();
QRCodeTFT qr(tft);

// ====== RTOS objects ======
TaskHandle_t taskRWHandle = NULL;
TaskHandle_t taskUIHandle = NULL;
TaskHandle_t taskFirebaseSendHandle = NULL;

SemaphoreHandle_t sensorMutex;
SemaphoreHandle_t actuatorMutex;
QueueHandle_t firebaseQueue;


// ====== Shared Data Structures ======
typedef struct {
  int Temp;
  int Humi;
  int Lux;
} SensorData_t;

SensorData_t sharedSensorData;

typedef struct {
  bool diffuserStatus;
  bool ledStatus;
  int ledLevel;
  bool musicStatus;
  int musicVolume;
  String musicOption;
  String timeVal;
} ActuatorData_t;

ActuatorData_t sharedActuatorData;

typedef struct {
  String name;
  bool user;
} SessionData_t;

SessionData_t SessionData;

// global buffer
#define SERIAL2_BUF_LEN 256
char serial2Buf[SERIAL2_BUF_LEN];
size_t serial2Pos = 0;

// ====== Configs ======
const TickType_t RW_PERIOD_MS = pdMS_TO_TICKS(100);
const TickType_t UI_PERIOD_MS = pdMS_TO_TICKS(300);
const TickType_t FIREBASE_PERIOD_MS = pdMS_TO_TICKS(500);


// ====== Tasks ======

void TaskRW(void *pvParameters) {

  TickType_t xLastWakeTime = xTaskGetTickCount();

  SensorData_t local;
  ActuatorData_t actLocal;
  char outBuf[384];

  for (;;) {

    // ==========================================================
    // 1. Ambil waktu akurat
    // ==========================================================
    time_t nowEpoch = getAccurateTime();
    time_t setEpoch = 0;

    if (xSemaphoreTake(actuatorMutex, pdMS_TO_TICKS(20))) {
      setEpoch = timeToEpoch(sharedActuatorData.timeVal);
      xSemaphoreGive(actuatorMutex);
    }

    if (setEpoch < nowEpoch) {
      setEpoch += 86400;
    }

    long diffMin = (setEpoch - nowEpoch) / 60;

    // ==========================================================
    // 2. Ambil SessionData
    // ==========================================================
    bool userLogin = false;
    if (xSemaphoreTake(actuatorMutex, pdMS_TO_TICKS(10))) {
      userLogin = SessionData.user;
      xSemaphoreGive(actuatorMutex);
    }

    bool shouldOff = false;

    if (!userLogin) shouldOff = true;
    if (nowEpoch >= setEpoch) shouldOff = true;
    if (diffMin > 480) shouldOff = true;

    // ==========================================================
    // 3. Ambil actuator data
    // ==========================================================
    if (shouldOff) {
      actLocal.diffuserStatus = 0;
      actLocal.ledStatus = 0;
      actLocal.ledLevel = 0;
      actLocal.musicStatus = 0;
      actLocal.musicVolume = 0;
      actLocal.musicOption = "OFF";
    } else {
      if (xSemaphoreTake(actuatorMutex, pdMS_TO_TICKS(20))) {
        actLocal = sharedActuatorData;
        xSemaphoreGive(actuatorMutex);
      }
    }

    // ==========================================================
    // 4. Serial RW ke Slave
    // ==========================================================
    while (Serial2.available()) {

      int c = Serial2.read();
      if (c < 0) break;
      if (c == '\r') continue;

      if (c == '\n' || serial2Pos >= SERIAL2_BUF_LEN - 1) {

        serial2Buf[serial2Pos] = '\0';

        if (strncmp(serial2Buf, "SENSOR:", 7) == 0) {

          int t = 0, h = 0, l = 0;

          if (sscanf(serial2Buf,
                     "SENSOR:T:%d,H:%d,L:%d",
                     &t, &h, &l)
              == 3) {

            local.Temp = t;
            local.Humi = h;
            local.Lux = l;

            snprintf(outBuf, sizeof(outBuf),
                     "D:%d,L:%d,LL:%d,M:%d,MV:%d,MO:%s\n",
                     actLocal.diffuserStatus,
                     actLocal.ledStatus,
                     actLocal.ledLevel,
                     actLocal.musicStatus,
                     actLocal.musicVolume,
                     actLocal.musicOption.c_str());

            Serial2.print(outBuf);

            if (xSemaphoreTake(sensorMutex, pdMS_TO_TICKS(50))) {
              sharedSensorData = local;
              xSemaphoreGive(sensorMutex);
            }

            xQueueOverwrite(firebaseQueue, &local);
          }
        }

        serial2Pos = 0;
      } else {
        serial2Buf[serial2Pos++] = (char)c;
      }
    }

    vTaskDelayUntil(&xLastWakeTime, RW_PERIOD_MS);
  }
}

void TaskUI(void *pvParameters) {

  TickType_t xLastWakeTime = xTaskGetTickCount();
  SensorData_t local;

  for (;;) {

    // =============================
    // MODE OFFLINE
    // =============================
    if (offlineMode) {

      // Tampilkan data dasar
      if (xSemaphoreTake(sensorMutex, pdMS_TO_TICKS(20))) {
        local = sharedSensorData;
        xSemaphoreGive(sensorMutex);
      }

      displaySensorData(local);
      displayClock();
      displayOfflineStatus();
    }

    // =============================
    // MODE SETUP WIFI
    // =============================
    else if (uiMode == UI_MODE_SETUP) {
      renderWifiSetupUI();
    }

    // =============================
    // MODE NORMAL
    // =============================
    else if (uiMode == UI_MODE_NORMAL) {

      if (xSemaphoreTake(sensorMutex, pdMS_TO_TICKS(20))) {
        local = sharedSensorData;
        xSemaphoreGive(sensorMutex);
      }

      displaySensorData(local);
      displaySession();
      displayClock();
      displayWifiStatus();
    }

    vTaskDelayUntil(&xLastWakeTime, UI_PERIOD_MS);
  }
}

void TaskRTDB(void *pvParameters) {

  TickType_t xLastWakeTime = xTaskGetTickCount();
  SensorData_t queuedData;

  for (;;) {

    if (!wifiReady || !firebaseReady || !Firebase.ready()) {
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }

    if (xQueueReceive(firebaseQueue, &queuedData, 0) == pdTRUE) {
      Firebase_Handle(queuedData);
    }

    vTaskDelayUntil(&xLastWakeTime, FIREBASE_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, RX, TX);
 
  //clearWiFiCredentials();

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);

  wifiManagementSetup();
  wifiManagementStartTask();

  TIME_BEGIN();

  // Initialize RTOS
  sensorMutex = xSemaphoreCreateMutex();
  actuatorMutex = xSemaphoreCreateMutex();
  firebaseQueue = xQueueCreate(1, sizeof(SensorData_t));

  xTaskCreatePinnedToCore(TaskRTDB, "TaskRTDB", 8192, NULL, 3, &taskFirebaseSendHandle, 1);
  xTaskCreatePinnedToCore(TaskRW, "TaskRW", 4096, NULL, 3, &taskRWHandle, 1);
  xTaskCreatePinnedToCore(TaskUI, "TaskUI", 8192, NULL, 4, &taskUIHandle, 1);

  Serial.println("All tasks created");
}

void loop() {
  vTaskDelay(portMAX_DELAY);
}
