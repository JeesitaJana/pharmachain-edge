
#include <SPI.h>
#include <SD.h>
#include <DHT.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#define DHT_PIN       4
#define DHT_TYPE      DHT11
#define TILT_PIN      27
#define DOOR_PIN      26
#define GREEN_LED     32
#define RED_LED       25

#define SD_CS         5
#define SD_SCK        18
#define SD_MISO       19
#define SD_MOSI       23

static const char* BLE_DEVICE_NAME = "ESP32_ColdChain";
static const char* BLE_SERVICE_UUID = "12345678-1234-1234-1234-1234567890ab";
static const char* BLE_CHARACTERISTIC_UUID = "abcdefab-1234-1234-1234-abcdefabcdef";

const float TEMP_MIN = 22.0;
const float TEMP_MAX = 31.0;
const float HUM_MIN = 30.0;
const float HUM_MAX = 70.0;

const unsigned long SAMPLE_INTERVAL = 5000;
const unsigned long SUMMARY_INTERVAL = 20000;
const unsigned long DOOR_DEBOUNCE = 100;
const unsigned long TILT_CONFIRM_TIME = 2000;
const unsigned long BLE_ROUTINE_INTERVAL = 2000;
const uint32_t SD_SPI_HZ = 1000000;

DHT dht(DHT_PIN, DHT_TYPE);   // creates a DHT sensor object
BLEServer* bleServer = nullptr;   // stores a reference to the BLE server
BLECharacteristic* bleCharacteristic = nullptr;  // exchange information with the Android application
volatile bool bleConnected = false;
bool sdAvailable = false;

// first we are taking like everything is normal
bool doorOpen = false;
bool tiltActive = false;
bool climateWarning = false;
bool sensorFault = false;

// door debounce mechanism
int lastDoorRaw = HIGH;   // Stores the most recent raw
int stableDoorRaw = HIGH;   // Stores the last accepted stable reading
unsigned long doorChangeTime = 0;
bool tiltCandidate = false;   // tilt switch has started showing an active state
unsigned long tiltCandidateSince = 0;  // when that active state started

unsigned long lastSampleTime = 0;
unsigned long lastSummaryTime = 0;
unsigned long lastBleRoutineTime = 0;

float temperature = NAN, humidity = NAN;
float tempMin = 999.0, tempMax = -999.0, tempSum = 0.0;   // starting values chosen so that the first real temperature reading can replace them.
float humMin = 999.0, humMax = -999.0, humSum = 0.0;
int sampleCount = 0;

String timeLabel() { return String(millis() / 1000) + "s"; }
String doorText() { return doorOpen ? "OPEN" : "CLOSED"; }
String tiltText() { return tiltActive ? "MOVEMENT" : "NORMAL"; }
String safetyText() {
  return (doorOpen || tiltActive || climateWarning || sensorFault) ? "WARNING" : "SAFE";
}

bool appendCsv(const char* path, const String& row) {
  if (!sdAvailable) return false;
  File f = SD.open(path, FILE_APPEND);
  if (!f) return false;
  f.println(row);
  f.flush();
  bool ok = !f.getWriteError();
  f.close();
  return ok;
}

void notifyBle(const String& payload) {
  if (!bleConnected || bleCharacteristic == nullptr) return;
  // Packets are intentionally kept short enough for the default BLE MTU.
  bleCharacteristic->setValue(payload.c_str());
  bleCharacteristic->notify();
}

void sendRoutineTelemetry() {
  String p = "TEMP=" + String(temperature, 1) +
    ";HUM=" + String(humidity, 1) +
    ";DOOR=" + doorText() +
    ";TILT=" + tiltText() +
    ";SAFETY=" + safetyText() +
    ";EVT=ROUTINE";
  notifyBle(p);
}

void sendAlert(const String& message) {
  Serial.println("[ALERT] " + message);
  String row = timeLabel() + "," + message + "," + String(temperature, 1) +
               "," + String(humidity, 1) + "," + doorText() + "," + tiltText();
  appendCsv("/EVENTS.CSV", row);

  // Keep alert packet concise; current sensor state is included for the app.
  String p = "TEMP=" + String(temperature, 1) +
    ";HUM=" + String(humidity, 1) +
    ";DOOR=" + doorText() +
    ";TILT=" + tiltText() +
    ";SAFETY=" + safetyText() +
    ";EVT=ALERT";
  notifyBle(p);
}

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* server) override {
    bleConnected = true;
    Serial.println("[BLE] Android connected.");
  }
  void onDisconnect(BLEServer* server) override {
    bleConnected = false;
    Serial.println("[BLE] Android disconnected.");
    BLEDevice::startAdvertising();
  }
};

class CharacteristicCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* characteristic) override {
    std::string raw = characteristic->getValue();
    String command(raw.c_str());
    command.trim();
    if (command == "GET_STATUS") {
      if (!isnan(temperature) && !isnan(humidity)) sendRoutineTelemetry();
    } else if (command == "PING") {
      notifyBle("PONG");
    }
  }
};

void initializeBLE() {
  BLEDevice::init(BLE_DEVICE_NAME);
  BLEDevice::setMTU(185);
  bleServer = BLEDevice::createServer();
  bleServer->setCallbacks(new ServerCallbacks());

  BLEService* service = bleServer->createService(BLE_SERVICE_UUID);
  bleCharacteristic = service->createCharacteristic(
    BLE_CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_READ |
    BLECharacteristic::PROPERTY_NOTIFY |
    BLECharacteristic::PROPERTY_WRITE
  );
  bleCharacteristic->addDescriptor(new BLE2902());
  bleCharacteristic->setCallbacks(new CharacteristicCallbacks());
  bleCharacteristic->setValue(
    "TEMP=NA;HUM=NA;DOOR=CLOSED;TILT=NORMAL;SAFETY=UNKNOWN;EVT=ROUTINE"
  );
  service->start();

  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(BLE_SERVICE_UUID);
  advertising->setScanResponse(true);
  advertising->start();
  Serial.println("[BLE] Advertising as ESP32_ColdChain.");
}

void readClimate() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    if (!sensorFault) {
      sensorFault = true;
      sendAlert("DHT11 SENSOR ERROR");
    }
    Serial.println("[DHT] Reading failed.");
    return;
  }

  if (sensorFault) {
    sensorFault = false;
    sendAlert("DHT11 SENSOR RECOVERED");
  }

  temperature = t;
  humidity = h;
  Serial.printf("[DHT] %.1f C | %.1f %%\n", temperature, humidity);

  tempMin = min(tempMin, temperature);
  tempMax = max(tempMax, temperature);
  tempSum += temperature;
  humMin = min(humMin, humidity);
  humMax = max(humMax, humidity);
  humSum += humidity;
  sampleCount++;

  bool warning = temperature < TEMP_MIN || temperature > TEMP_MAX ||
                 humidity < HUM_MIN || humidity > HUM_MAX;
  if (warning && !climateWarning) {
    climateWarning = true;
    sendAlert("TEMPERATURE OR HUMIDITY OUTSIDE CONFIGURED LIMITS");
  } else if (!warning && climateWarning) {
    climateWarning = false;
    sendAlert("TEMPERATURE AND HUMIDITY BACK WITHIN CONFIGURED LIMITS");
  }

  String row = timeLabel() + "," + String(temperature, 1) + "," +
    String(humidity, 1) + "," + doorText() + "," + tiltText() + "," + safetyText();
  appendCsv("/COLDCHAIN.CSV", row);
}

void checkDoor() {
  int reading = digitalRead(DOOR_PIN);
  if (reading != lastDoorRaw) {
    lastDoorRaw = reading;
    doorChangeTime = millis();
  }
  if (millis() - doorChangeTime >= DOOR_DEBOUNCE && reading != stableDoorRaw) {
    stableDoorRaw = reading;
    doorOpen = (reading == HIGH);
    sendAlert(doorOpen ? "COLD CHAIN BOX OPENED" : "COLD CHAIN BOX CLOSED");
  }
}

void checkTilt() {
  int reading = digitalRead(TILT_PIN); // INPUT_PULLUP: LOW means active
  if (reading == LOW) {
    if (!tiltCandidate) {
      tiltCandidate = true;
      tiltCandidateSince = millis();
      Serial.println("[TILT] Activity detected; confirming...");
    }
    if (!tiltActive && millis() - tiltCandidateSince >= TILT_CONFIRM_TIME) {
      tiltActive = true;
      sendAlert("CONFIRMED TILT / MOVEMENT DETECTED");
    }
  } else {
    tiltCandidate = false;
    if (tiltActive) {
      tiltActive = false;
      sendAlert("TILT SWITCH RETURNED TO NORMAL");
    }
  }
}

void emitSummary() {
  if (sampleCount == 0) {
    Serial.println("[SUMMARY] No valid samples.");
    return;
  }
  float avgT = tempSum / sampleCount;
  float avgH = humSum / sampleCount;

  Serial.println("\nCOLD CHAIN 20-SECOND SUMMARY");
  Serial.printf("Temperature minimum: %.1f C\n", tempMin);
  Serial.printf("Temperature maximum: %.1f C\n", tempMax);
  Serial.printf("Temperature average: %.1f C\n", avgT);
  Serial.printf("Humidity minimum: %.1f %%\n", humMin);
  Serial.printf("Humidity maximum: %.1f %%\n", humMax);
  Serial.printf("Humidity average: %.1f %%\n", avgH);
  Serial.printf("Valid readings: %d\n", sampleCount);
  Serial.println("Time: " + timeLabel());

  String csv = timeLabel() + "," + String(tempMin, 1) + "," +
    String(tempMax, 1) + "," + String(avgT, 1) + "," +
    String(humMin, 1) + "," + String(humMax, 1) + "," +
    String(avgH, 1) + "," + String(sampleCount);
  appendCsv("/SUMMARIES.CSV", csv);

  // Summary fields are sent in one compact BLE notification.
  String p = "TEMP=" + String(temperature, 1) +
    ";HUM=" + String(humidity, 1) +
    ";DOOR=" + doorText() +
    ";TILT=" + tiltText() +
    ";SAFETY=" + safetyText() +
    ";EVT=SUMMARY" +
    ";TMIN=" + String(tempMin, 1) +
    ";TMAX=" + String(tempMax, 1) +
    ";TAVG=" + String(avgT, 1) +
    ";HMIN=" + String(humMin, 1) +
    ";HMAX=" + String(humMax, 1) +
    ";HAVG=" + String(avgH, 1) +
    ";SAMPLES=" + String(sampleCount);
  notifyBle(p);

  tempMin = 999.0; tempMax = -999.0; tempSum = 0.0;
  humMin = 999.0; humMax = -999.0; humSum = 0.0;
  sampleCount = 0;
}

void updateLEDs() {
  bool warning = doorOpen || tiltActive || climateWarning || sensorFault;
  digitalWrite(RED_LED, warning ? HIGH : LOW);
  digitalWrite(GREEN_LED, warning ? LOW : HIGH);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nMEDICAL COLD CHAIN MONITOR - BLE ONLY");

  pinMode(TILT_PIN, INPUT_PULLUP);
  pinMode(DOOR_PIN, INPUT_PULLUP);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, HIGH);

  dht.begin();

  Serial.println("[SD] Initializing at 1 MHz...");
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  sdAvailable = SD.begin(SD_CS, SPI, SD_SPI_HZ);
  Serial.println(sdAvailable ? "[SD] Ready." : "[SD] Initialization failed.");

  stableDoorRaw = digitalRead(DOOR_PIN);
  lastDoorRaw = stableDoorRaw;
  doorOpen = (stableDoorRaw == HIGH);
  doorChangeTime = millis();

  tiltCandidate = (digitalRead(TILT_PIN) == LOW);
  tiltCandidateSince = millis();
  tiltActive = false;

  if (sdAvailable) {
    if (!SD.exists("/COLDCHAIN.CSV")) appendCsv("/COLDCHAIN.CSV", "elapsed,temp_c,humidity_pct,door,tilt,safety");
    if (!SD.exists("/EVENTS.CSV")) appendCsv("/EVENTS.CSV", "elapsed,event,temp_c,humidity_pct,door,tilt");
    if (!SD.exists("/SUMMARIES.CSV")) appendCsv("/SUMMARIES.CSV", "elapsed,temp_min,temp_max,temp_avg,hum_min,hum_max,hum_avg,samples");
  }

  initializeBLE();

  lastSampleTime = millis();
  lastSummaryTime = millis();
  lastBleRoutineTime = millis();

  if (doorOpen) sendAlert("BOX IS OPEN AT STARTUP");
  Serial.println("[SYSTEM] Bluetooth-only monitoring started.");
  updateLEDs();
}

void loop() {
  unsigned long now = millis();

  if (now - lastSampleTime >= SAMPLE_INTERVAL) {
    lastSampleTime = now;
    readClimate();
  }

  checkDoor();
  checkTilt();
  updateLEDs();

  if (now - lastSummaryTime >= SUMMARY_INTERVAL) {
    lastSummaryTime = now;
    emitSummary();
  }

  if (now - lastBleRoutineTime >= BLE_ROUTINE_INTERVAL) {
    lastBleRoutineTime = now;
    if (!isnan(temperature) && !isnan(humidity)) sendRoutineTelemetry();
  }

  delay(10);
}
