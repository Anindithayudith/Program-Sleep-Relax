#include "Fuzzy.h"

extern SemaphoreHandle_t actuatorMutex;

void initFirebase() {

  if (!wifiReady) return;
  if (firebaseReady) return;

  Serial.println("Initializing Firebase (LOGIN)...");

  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  config.token_status_callback = tokenStatusCallback;

  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  // Tunggu token valid
  unsigned long start = millis();
  while (!Firebase.ready() && millis() - start < 5000) {
    delay(100);
  }

  if (Firebase.ready()) {
    firebaseReady = true;
    Serial.println("Firebase LOGIN success");
  } else {
    firebaseReady = false;
    Serial.println("Firebase LOGIN failed");
  }
}


bool Firebase_Handle(const SensorData_t &d) {
  if (!wifiReady || !firebaseReady || !Firebase.ready()) {
    return false;
  }

  // ============================
  // 1. KIRIM DATA SENSOR
  // ============================
  static FirebaseJson jsSensor;
  jsSensor.clear();
  jsSensor.set("cahaya", d.Lux);
  jsSensor.set("kelembapan", d.Humi);
  jsSensor.set("suhu", d.Temp);

  Firebase.RTDB.setJSON(&fbdo, "sensor", &jsSensor);

  // ============================
  // 2. FUZZY
  // ============================
  g_fisInput[0] = d.Temp;
  g_fisInput[1] = d.Humi;
  g_fisInput[2] = d.Lux;

  fis_evaluate();

  static FirebaseJson jsFuzzy;
  jsFuzzy.clear();
  jsFuzzy.set("DiffStatus", getKategoriDiffuser(g_fisOutput[0]));
  jsFuzzy.set("LedStatus", getKategoriLampu(g_fisOutput[1]));
  jsFuzzy.set("MusicStatus", getKategoriMusik(g_fisOutput[2]));

  Firebase.RTDB.setJSON(&fbdo, "outFis", &jsFuzzy);

  // ============================
  // 3. AMBIL DATA RTDB
  // ============================
  if (!Firebase.RTDB.getJSON(&fbdo, "/")) {
    Serial.println("Fail get RTDB");
    return false;
  }

  FirebaseJson &root = fbdo.jsonObject();
  FirebaseJsonData res;

  if (xSemaphoreTake(actuatorMutex, pdMS_TO_TICKS(100))) {

    // USER
    if (root.get(res, "/user/isLogin"))
      SessionData.user = res.boolValue;

    if (root.get(res, "/user/name"))
      SessionData.name = res.stringValue;

    // CONTROL
    if (root.get(res, "/control/diffuserStatus"))
      sharedActuatorData.diffuserStatus = res.boolValue;

    if (root.get(res, "/control/ledStatus"))
      sharedActuatorData.ledStatus = res.boolValue;

    if (root.get(res, "/control/ledLevel"))
      sharedActuatorData.ledLevel = res.intValue;

    if (root.get(res, "/control/musicStatus"))
      sharedActuatorData.musicStatus = res.boolValue;

    if (root.get(res, "/control/musicVolume"))
      sharedActuatorData.musicVolume = res.intValue;

    if (root.get(res, "/control/musicOption"))
      sharedActuatorData.musicOption = res.stringValue;

    if (root.get(res, "/control/time"))
      sharedActuatorData.timeVal = res.stringValue;

    xSemaphoreGive(actuatorMutex);
  }

  return true;
}
