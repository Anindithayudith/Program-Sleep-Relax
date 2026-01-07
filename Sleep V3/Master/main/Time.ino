bool rtcReady = false;

void TIME_BEGIN() {
  if (rtc.begin() && !rtc.lostPower()) {
    rtcReady = true;   // <--- FIX WAJIB
    Serial.println("RTC OK.");
    return;
  }

  // Kalau RTC gagal → fallback NTP
  Serial.println("RTC not found/power lost → syncing via NTP...");
  timeClient.begin();
  timeClient.update();

  // Jika RTC terdeteksi, perbarui dengan NTP
  if (rtc.begin()) {
    rtc.adjust(DateTime(timeClient.getEpochTime()));
    rtcReady = true;
    Serial.println("RTC synced.");
  }

  DateTime now = timeClient.getEpochTime();
  Serial.printf("Current RTC time: %02d:%02d:%02d %02d/%02d/%04d\n",
                now.hour(), now.minute(), now.second(),
                now.day(), now.month(), now.year());
}

time_t getAccurateTime() {
  if (rtcReady) {
    return rtc.now().unixtime();
  } else {

    // fallback ke NTP
    timeClient.update();
    return timeClient.getEpochTime();
  }
}

String getTime() {
  time_t now = getAccurateTime();
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);

  char buf[9];
  strftime(buf, sizeof(buf), "%H:%M:%S", &timeinfo);
  return String(buf);
}

String getTimeHM() {
  time_t now = getAccurateTime();
  struct tm info;
  localtime_r(&now, &info);

  char buf[6];
  strftime(buf, sizeof(buf), "%H:%M", &info);
  return String(buf);
}

String getDate() {
  time_t now = getAccurateTime();
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);

  int day = timeinfo.tm_mday;
  int month = timeinfo.tm_mon;
  int year = timeinfo.tm_year + 1900;

  String dateStr = String(day) + " " + monthNames[month] + " " + String(year);
  return dateStr;
}

time_t timeToEpoch(const String &hhmm) {
  int HH = hhmm.substring(0, 2).toInt();
  int MM = hhmm.substring(3, 5).toInt();

  time_t nowEpoch = getAccurateTime();

  struct tm info;
  localtime_r(&nowEpoch, &info);

  struct tm target = info;
  target.tm_hour = HH;
  target.tm_min = MM;
  target.tm_sec = 0;

  return mktime(&target);
}
