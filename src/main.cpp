#include <Arduino.h>
#include <Wire.h>

// MAX30102 (SparkFun)
#include <MAX30105.h>
#include "heartRate.h"

// BLE (ESP32 Arduino)
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// -------------------------
// USER SETTINGS
// -------------------------
#define I2C_SDA 4
#define I2C_SCL 5

#define SAMPLE_RATE_HZ 100     // 50 or 100 recommended
#define BUFFER_SIZE 200        // 2 seconds @ 100Hz
#define BLE_NOTIFY_MS 300      // notify every 300ms

// -------------------------
// BLE UUIDs (CUSTOM)
// -------------------------
static const char *SERVICE_UUID        = "3b2c1e00-8c9e-4d9d-8c0b-5e9b2bbd0001";
static const char *CHAR_DATA_UUID      = "3b2c1e01-8c9e-4d9d-8c0b-5e9b2bbd0001";
static const char *CHAR_DEVICEID_UUID  = "3b2c1e02-8c9e-4d9d-8c0b-5e9b2bbd0001";

// -------------------------
// GLOBALS
// -------------------------
MAX30105 particleSensor;

BLECharacteristic *pDataChar;
BLECharacteristic *pDeviceIdChar;

bool deviceConnected = false;
uint8_t device_id = 1; // Change to 1/2/3 for your 3 armbands

// sample buffers
uint32_t irBuffer[BUFFER_SIZE];
uint32_t redBuffer[BUFFER_SIZE];
int bufIndex = 0;

// computed values
float hr_bpm = 0;
float spo2 = 0;
int qualityScore = 0;
bool validReading = false;

uint32_t lastNotify = 0;

// dummy battery
uint8_t battery_level = 95;

// -------------------------
// BLE CALLBACKS
// -------------------------
class MyServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *pServer) override {
    deviceConnected = true;
    Serial.println("[BLE] Client Connected");
  }
  void onDisconnect(BLEServer *pServer) override {
    deviceConnected = false;
    Serial.println("[BLE] Client Disconnected");
    BLEDevice::startAdvertising();
  }
};

// -------------------------
// HELPERS
// -------------------------
static float clampf(float x, float a, float b) {
  if (x < a) return a;
  if (x > b) return b;
  return x;
}

static int clampi(int x, int a, int b) {
  if (x < a) return a;
  if (x > b) return b;
  return x;
}

// Simple quality scoring based on IR level + AC signal strength
int computeQuality(uint32_t *ir, int n) {
  if (n < 20) return 0;

  // compute mean + min/max
  double mean = 0;
  uint32_t minv = 0xFFFFFFFF;
  uint32_t maxv = 0;

  for (int i = 0; i < n; i++) {
    mean += ir[i];
    if (ir[i] < minv) minv = ir[i];
    if (ir[i] > maxv) maxv = ir[i];
  }
  mean /= n;

  double ac = (double)maxv - (double)minv;

  // thresholds (tuneable)
  // mean IR indicates finger-on-sensor
  // AC indicates pulsation quality
  int score = 0;

  // Finger presence
  if (mean > 5000) score += 40;
  else if (mean > 2000) score += 20;
  else score += 0;

  // Signal pulsation strength
  if (ac > 2000) score += 60;
  else if (ac > 1000) score += 45;
  else if (ac > 400)  score += 25;
  else if (ac > 150)  score += 10;
  else score += 0;

  return clampi(score, 0, 100);
}

// very lightweight SpO2 estimation (ratio-of-ratios)
float estimateSpO2(uint32_t *red, uint32_t *ir, int n) {
  if (n < 20) return 0;

  double redMean = 0, irMean = 0;
  uint32_t redMin = 0xFFFFFFFF, redMax = 0;
  uint32_t irMin = 0xFFFFFFFF, irMax = 0;

  for (int i = 0; i < n; i++) {
    redMean += red[i];
    irMean  += ir[i];
    if (red[i] < redMin) redMin = red[i];
    if (red[i] > redMax) redMax = red[i];
    if (ir[i]  < irMin)  irMin = ir[i];
    if (ir[i]  > irMax)  irMax = ir[i];
  }

  redMean /= n;
  irMean  /= n;

  double redAC = (double)redMax - (double)redMin;
  double irAC  = (double)irMax  - (double)irMin;

  if (redMean < 1 || irMean < 1 || irAC < 1 || redAC < 1) return 0;

  // Ratio-of-ratios
  double R = (redAC / redMean) / (irAC / irMean);

  // Common wellness-grade linear approximation
  // SpO2 ≈ 110 - 25 * R
  double spo2_est = 110.0 - 25.0 * R;

  return (float)clampf((float)spo2_est, 70.0f, 100.0f);
}

// compute HR using SparkFun beat detection
float computeHR(uint32_t *ir, int n, float sampleRateHz) {
  // We will detect beats on the newest segment
  // take the last ~2 seconds
  static float bpm = 0;
  static uint32_t lastBeat = 0;

  for (int i = 0; i < n; i++) {
    long irValue = ir[i];

    if (checkForBeat(irValue) == true) {
      uint32_t now = millis();
      uint32_t delta = now - lastBeat;
      lastBeat = now;

      if (delta > 0) {
        float newBpm = 60.0f / ((float)delta / 1000.0f);

        // basic sanity gating
        if (newBpm > 40 && newBpm < 180) {
          // smoothing
          bpm = 0.85f * bpm + 0.15f * newBpm;
        }
      }
    }
  }

  return bpm;
}

// BLE packet format (compact binary):
// [0]   device_id (uint8)
// [1]   flags (bit0 valid)
// [2-3] HR x10 (uint16)
// [4-5] SpO2 x10 (uint16)
// [6]   quality (uint8)
// [7]   battery (uint8)
void sendBlePacket() {
  uint8_t payload[8];

  uint16_t hr10   = (uint16_t)clampi((int)(hr_bpm * 10.0f), 0, 2000);
  uint16_t spo210 = (uint16_t)clampi((int)(spo2 * 10.0f),   0, 1000);

  payload[0] = device_id;
  payload[1] = validReading ? 0x01 : 0x00;
  payload[2] = (uint8_t)(hr10 & 0xFF);
  payload[3] = (uint8_t)((hr10 >> 8) & 0xFF);
  payload[4] = (uint8_t)(spo210 & 0xFF);
  payload[5] = (uint8_t)((spo210 >> 8) & 0xFF);
  payload[6] = (uint8_t)qualityScore;
  payload[7] = battery_level;

  pDataChar->setValue(payload, sizeof(payload));
  pDataChar->notify();
}

// -------------------------
// SETUP
// -------------------------
void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("\n=== ESP32-C3 MAX30102 BLE Armband ===");

  // I2C init
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);

  // MAX30102 init
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("[MAX30102] Not found. Check wiring!");
    while (1) delay(1000);
  }

  Serial.println("[MAX30102] Found sensor");

  // configure sensor
  byte ledBrightness = 0x2F;   // 0x00 - 0xFF
  byte sampleAverage = 4;      // 1,2,4,8,16,32
  byte ledMode = 2;            // 2 = RED+IR
  int sampleRate = SAMPLE_RATE_HZ; // 50 or 100
  int pulseWidth = 411;        // 69,118,215,411
  int adcRange = 4096;         // 2048,4096,8192,16384

  particleSensor.setup(
    ledBrightness,
    sampleAverage,
    ledMode,
    sampleRate,
    pulseWidth,
    adcRange
  );

  particleSensor.setPulseAmplitudeRed(0x2F);
  particleSensor.setPulseAmplitudeIR(0x2F);
  particleSensor.setPulseAmplitudeGreen(0); // MAX30102 no green needed

  particleSensor.clearFIFO();

  Serial.println("[MAX30102] Config OK");

  // BLE init
  BLEDevice::init("Armband_MAX30102");

  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(SERVICE_UUID);

  // device_id readable
  pDeviceIdChar = pService->createCharacteristic(
    CHAR_DEVICEID_UUID,
    BLECharacteristic::PROPERTY_READ
  );
  pDeviceIdChar->setValue(&device_id, 1);

  // notify characteristic
  pDataChar = pService->createCharacteristic(
    CHAR_DATA_UUID,
    BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ
  );
  pDataChar->addDescriptor(new BLE2902());

  pService->start();

  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->start();

  Serial.println("[BLE] Advertising started");

  // init buffer
  memset(irBuffer, 0, sizeof(irBuffer));
  memset(redBuffer, 0, sizeof(redBuffer));
}

// -------------------------
// LOOP
// -------------------------
void loop() {
  // FIFO read
  uint32_t ir = particleSensor.getIR();
  uint32_t red = particleSensor.getRed();

  // store into circular buffer
  irBuffer[bufIndex] = ir;
  redBuffer[bufIndex] = red;
  bufIndex++;
  if (bufIndex >= BUFFER_SIZE) bufIndex = 0;

  // Build a linear “recent window” array (for processing)
  static uint32_t irWindow[BUFFER_SIZE];
  static uint32_t redWindow[BUFFER_SIZE];

  int idx = bufIndex;
  for (int i = 0; i < BUFFER_SIZE; i++) {
    irWindow[i] = irBuffer[idx];
    redWindow[i] = redBuffer[idx];
    idx++;
    if (idx >= BUFFER_SIZE) idx = 0;
  }

  // compute quality
  qualityScore = computeQuality(irWindow, BUFFER_SIZE);

  // validity gating
  validReading = (qualityScore >= 60);

  // compute HR & SpO2 only if valid
  if (validReading) {
    hr_bpm = computeHR(irWindow, BUFFER_SIZE, SAMPLE_RATE_HZ);
    spo2 = estimateSpO2(redWindow, irWindow, BUFFER_SIZE);
  } else {
    hr_bpm = 0;
    spo2 = 0;
  }

  // serial debug
  static uint32_t lastPrint = 0;
  if (millis() - lastPrint > 500) {
    lastPrint = millis();

    Serial.print("IR=");
    Serial.print(ir);
    Serial.print(" RED=");
    Serial.print(red);

    Serial.print(" | Q=");
    Serial.print(qualityScore);

    if (validReading) {
      Serial.print(" | HR=");
      Serial.print(hr_bpm, 1);
      Serial.print(" bpm");

      Serial.print(" | SpO2=");
      Serial.print(spo2, 1);
      Serial.print("%");
    } else {
      Serial.print(" | HR=-- | SpO2=--");
    }

    Serial.println();
  }

  // BLE notify
  if (deviceConnected && (millis() - lastNotify > BLE_NOTIFY_MS)) {
    lastNotify = millis();
    sendBlePacket();
  }

  // approximate pacing
  delay(1000 / SAMPLE_RATE_HZ);
}
