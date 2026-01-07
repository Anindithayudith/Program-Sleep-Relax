//Library
#include <TaskScheduler.h>
#include "SoftwareSerial.h"
#include "DFRobotDFPlayerMini.h"
#include "DHT.h"

//DFplayer Mini
#define RX 10
#define TX 11
SoftwareSerial ss(RX, TX);
DFRobotDFPlayerMini DFPlayer;

//DHT22
#define DHTPIN 8
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

//LDR
#define LDRPIN A0

//Diffuser
#define DIFPOWERPIN 6
#define DIFAKTIFPIN 5
bool difAktif = false;

//LED
#define LEDPIN 3

// ====== Shared Data Structures ======
typedef struct {
  int Temp;
  int Humi;
  int Lux;
} SensorData_t;

SensorData_t SensorData;

typedef struct {
  bool diffuserStatus;
  bool ledStatus;
  int ledLevel;
  bool musicStatus;
  int musicVolume;
  String musicOption;
  String name;
  String timeVal;
  String user;
} ActuatorData_t;

ActuatorData_t actuatorData;

// ====== Inisial Task Config ======
void taskUART();
void taskRunAkuator();
Scheduler runner;
Task tUART(1000, TASK_FOREVER, &taskUART);
Task tRun(100, TASK_FOREVER, &taskRunAkuator);

// buffer UART
char rxBuf[200];
byte rxPos = 0;


// ====== Tasks ======

void taskUART() {
  // ---------------------------------------
  // 1) KIRIM SENSOR KE ESP32
  // ---------------------------------------
  readSensor();
  char outBuf[64];
  sprintf(outBuf, "SENSOR:T:%d,H:%d,L:%d\n", SensorData.Temp, SensorData.Humi, SensorData.Lux);
  Serial.print(outBuf);

  // ---------------------------------------
  // 2) TERIMA BALASAN DARI ESP32 (dengan timeout)
  // ---------------------------------------
  unsigned long start = millis();
  bool gotLine = false;
  rxPos = 0;

  while (millis() - start < 300) {  // timeout 300ms
    while (Serial.available()) {
      char c = Serial.read();
      if (c == '\r') continue;

      if (c == '\n') {
        rxBuf[rxPos] = '\0';
        gotLine = true;
        break;
      }

      if (rxPos < sizeof(rxBuf) - 1) {
        rxBuf[rxPos++] = c;
      }
    }
    if (gotLine) break;
  }

  if (!gotLine) {
    // timeout - ESP32 tidak membalas, tidak apa2
    return;
  }

  // ---------------------------------------
  // 3) PARSING DATA DARI ESP32
  // ---------------------------------------
  if (strncmp(rxBuf, "D:", 2) == 0) {

    int D, L, LL, M, MV;
    char MO[64];

    int ok = sscanf(rxBuf,
                    "D:%d,L:%d,LL:%d,M:%d,MV:%d,MO:%63s",
                    &D, &L, &LL, &M, &MV, MO);

    if (ok == 6) {
      actuatorData.diffuserStatus = D;
      actuatorData.ledStatus = L;
      actuatorData.ledLevel = LL;
      actuatorData.musicStatus = M;
      actuatorData.musicVolume = MV;

      String m = String(MO);
      m.replace("_", " ");
      actuatorData.musicOption = m;
    }
  }
}

void taskRunAkuator() {
  // ==== DIFFUSER ====
  static bool diffuserActive = false;
  static bool lastMusicStatus = false;
  static int lastMusicSelect = -1;
  static int lastVolume = -1;

  if (actuatorData.diffuserStatus) {
    if (!diffuserActive) {
      diffuserActive = true;

      digitalWrite(DIFPOWERPIN, HIGH);
      delay(100);

      // Tekan tombol dua kali untuk masuk ke mode jeda otomatis
      for (int i = 0; i < 2; i++) {
        digitalWrite(DIFAKTIFPIN, HIGH);
        delay(200);
        digitalWrite(DIFAKTIFPIN, LOW);
        delay(300);
      }
    }
  } else {
    if (diffuserActive) {
      diffuserActive = false;
      // Matikan diffuser sepenuhnya
      digitalWrite(DIFPOWERPIN, LOW);
      digitalWrite(DIFAKTIFPIN, LOW);
    }
  }

  // ==== LED ====
  if (actuatorData.ledStatus) {
    if (actuatorData.ledLevel == 2) {
      analogWrite(LEDPIN, 150);
    } else if (actuatorData.ledLevel == 1) {
      analogWrite(LEDPIN, 40);
    } else {
      analogWrite(LEDPIN, 10);
    }

  } else {
    analogWrite(LEDPIN, 0);
    digitalWrite(LEDPIN, LOW);
  }

  // ==== DFPLAYER ====
  //D:1,L:1,LL:0,M:1,MV:50,MO:Slow
  if (actuatorData.musicStatus) {

    // Pilih musik index
    int musicSelect = 1; // default
    if (actuatorData.musicOption == "Slow") musicSelect = 1;
    else if (actuatorData.musicOption == "Piano") musicSelect = 3;
    else if (actuatorData.musicOption == "Instrumental") musicSelect = 2;
    else if (actuatorData.musicOption == "Nature Sounds") musicSelect = 4;

    int volume = map(actuatorData.musicVolume, 0, 100, 0, 25);
    if (volume != lastVolume) {
      DFPlayer.volume(volume);
      lastVolume = volume;

      Serial.print("Set Volume = ");
      Serial.println(volume);
    }

    if (musicSelect != lastMusicSelect || !lastMusicStatus) {
      DFPlayer.loop(musicSelect);
      lastMusicSelect = musicSelect;

      Serial.print("Play Loop Track ");
      Serial.println(musicSelect);
    }

    lastMusicStatus = true;
  } else {
    if (lastMusicStatus) {
      DFPlayer.stop();
      Serial.println("Music STOP");
    }
    lastMusicStatus = false;
  }
}


void setup(void) {
  Serial.begin(9600);
  ss.begin(9600);

  if (DFPlayer.begin(ss)) {
    DFPlayer.setTimeOut(200);
    DFPlayer.volume(0);
    DFPlayer.stop();
    Serial.println("DFP OKE");
  }

  dht.begin();

  pinMode(LDRPIN, INPUT);
  pinMode(DIFPOWERPIN, OUTPUT);
  pinMode(DIFAKTIFPIN, OUTPUT);
  pinMode(LEDPIN, OUTPUT);

  analogWrite(LEDPIN, 0);
  digitalWrite(LEDPIN, LOW);

  difAktif = false;

  actuatorData.diffuserStatus = false;
  actuatorData.ledStatus = false;
  actuatorData.ledLevel = 0;
  actuatorData.musicStatus = false;
  actuatorData.musicVolume = 0;
  actuatorData.musicOption = "OFF";

  runner.addTask(tUART);
  tUART.enable();
  runner.addTask(tRun);
  tRun.enable();
}


void loop() {
  runner.execute();
}
