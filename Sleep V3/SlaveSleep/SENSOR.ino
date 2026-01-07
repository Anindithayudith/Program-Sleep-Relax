//==========================Sensor=============================
unsigned long previousMillis = 0;
const long interval = 500; // Interval pembacaan LDR (dalam milidetik). Ganti sesuai kebutuhan.


const int MIN_RAW = 0; // Nilai mentah ADC minimum yang diharapkan (saat kondisi terang maksimal)
const int MAX_RAW = 1024; // Nilai mentah ADC maksimum yang diharapkan (saat kondisi gelap maksimal)

const int MIN_OUTPUT = 0;
const int MAX_OUTPUT = 255;

void readSensor() {
  //DHT22
  SensorData.Humi = ceil(dht.readHumidity());
  SensorData.Temp = ceil(dht.readTemperature());

  if (isnan(SensorData.Humi) || isnan(SensorData.Temp)) {
    SensorData.Humi = -1;
    SensorData.Temp = -1;
    return;
  }

  //LDR
  SensorData.Lux = ceil(map(analogRead(LDRPIN), MIN_RAW, MAX_RAW, MAX_OUTPUT, MIN_OUTPUT));
}
