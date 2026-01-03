#define BLYNK_TEMPLATE_ID "TMPL2Wn62ijKV"
#define BLYNK_TEMPLATE_NAME "Auto Plant Watering"
#define BLYNK_AUTH_TOKEN "eLfSu4rCJkhSWVDtXLXeb6QbIOqD600x"
#define BLYNK_PRINT Serial0

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

char auth[] = BLYNK_AUTH_TOKEN;
char ssid[] = "#"; // Change based on your internet
char pass[] = "#"; // Change based on your internet

#define SENSOR_PIN 4
#define RELAY_PIN 12

const unsigned long MAX_PUMP_RUN_MS = 2UL * 60UL * 1000UL;  // 2 minutes
bool pumpIsOn = false;
unsigned long pumpOnStartMs = 0;

bool autoMode = true;  // V2: 0 = Auto, 1 = Manual

BlynkTimer timer;
int sensorValue = 0;
int moisturePercent = 0;

// Moving average for stability
int readMoistureFiltered() {
  const int N = 20;
  long sum = 0;
  for (int i = 0; i < N; i++) {
    sum += analogRead(SENSOR_PIN);
    delay(3);
  }
  return sum / N;
}

void setPump(bool on) {
  pumpIsOn = on;
  if (on) {
    digitalWrite(RELAY_PIN, HIGH);   // Pump ON
    pumpOnStartMs = millis();
  } else {
    digitalWrite(RELAY_PIN, LOW);    // Pump OFF
  }
}

void checkPumpSafety() {
  if (pumpIsOn) {
    unsigned long now = millis();
    if (now - pumpOnStartMs >= MAX_PUMP_RUN_MS) {
      setPump(false);
      Serial0.println("Pump safety: max run time reached, turning OFF");
      // Optional Blynk logEvent here
    }
  }
}

void sendSensorData() {
  sensorValue = readMoistureFiltered();
  moisturePercent = map(sensorValue, 2995, 1130, 0, 100);
  moisturePercent = constrain(moisturePercent, 0, 100);

  Serial0.print("Raw ADC: ");
  Serial0.print(sensorValue);
  Serial0.print(" | Moisture: ");
  Serial0.print(moisturePercent);
  Serial0.print("% | Mode: ");
  Serial0.print(autoMode ? "AUTO" : "MANUAL");
  Serial0.print(" | Pump: ");
  Serial0.println(pumpIsOn ? "ON" : "OFF");

  // Auto mode control
  if (autoMode) {
    if (moisturePercent < 40 && !pumpIsOn) {
      setPump(true);
    } else if (moisturePercent >= 40 && pumpIsOn) {
      setPump(false);
    }
  }

  if (Blynk.connected()) {
    Blynk.virtualWrite(V0, moisturePercent);  // gauge
    Blynk.virtualWrite(V10, sensorValue);     // raw
    Blynk.virtualWrite(V3, moisturePercent);  // history
  }

  checkPumpSafety();
}

// V1: momentary button, only active in MANUAL mode
BLYNK_WRITE(V1) {
  int pinValue = param.asInt();   // 1 while pressed, 0 when released

  if (!autoMode) {
    if (pinValue == 1) {
      setPump(true);
      Serial0.println("Manual Pump ON (button pressed)");
    } else {
      setPump(false);
      Serial0.println("Manual Pump OFF (button released)");
    }
  } else {
    // In Auto, ignore button and keep UI in sync
    Blynk.virtualWrite(V1, 0);
  }
}

// V2: mode selector (0 = Auto, 1 = Manual)
BLYNK_WRITE(V2) {
  int mode = param.asInt();
  autoMode = (mode == 0);
  Serial0.println(autoMode ? "Mode set to AUTO" : "Mode set to MANUAL");

  if (autoMode) {
    // Ensure button looks released and let auto logic handle pump
    Blynk.virtualWrite(V1, 0);
  } else {
    // Manual mode starts with pump OFF
    setPump(false);
    Blynk.virtualWrite(V1, 0);
  }
}

void setup() {
  Serial0.begin(115200);
  delay(3000);
  Serial0.println("Booting...");

  pinMode(RELAY_PIN, OUTPUT);
  setPump(false);

  Serial0.print("Connecting to WiFi: ");
  Serial0.println(ssid);
  WiFi.begin(ssid, pass);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial0.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial0.println("\nWiFi OK");
    Serial0.print("IP: ");
    Serial0.println(WiFi.localIP());
    Serial0.println("Configuring Blynk...");
    Blynk.config(auth);
    Blynk.connect();
  } else {
    Serial0.println("\nWiFi FAILED, offline");
  }

  timer.setInterval(2000L, sendSensorData);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
  }
  timer.run();
  checkPumpSafety();
}
