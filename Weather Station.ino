// ============================================================
//  NODE 2 — AMBIENT WEATHER SENSOR NODE
//  Hardware : ESP32 + DHT11 (GPIO4) + Rain sensor (DO=15,AO=34)
//             + RGB LED (R=25,G=26,B=27) + OLED SSD1306 I2C
//  Role     : Publishes sensor data every 5 s to MQTT topics:
//               home/weather/temperature
//               home/weather/humidity
//               home/weather/rain_percent
//               home/weather/rain_status   (CLEAR / LIGHT RAIN / HEAVY RAIN)
//               home/weather/rain_digital  (0 or 1)
//  Broker   : LAPTOP (connected to Pi hotspot — IP usually 192.168.4.2)
//
//  ⚠️  IMPORTANT: Check your laptop's IP on the Pi hotspot network
//      Run on laptop:  ipconfig (Windows)  OR  ip a (Linux/Mac)
//      Look for the IP under the WiFi adapter connected to RaspberryPI_IDS
//      It will be something like 192.168.4.2 or 192.168.4.3
//      Set that IP below in MQTT_SERVER
// ============================================================

#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <PubSubClient.h>

// ================= WIFI — Pi Hotspot =================
const char* ssid     = "fyp";   // Pi hotspot SSID
const char* password = "12345678";        // Pi hotspot password

// ================= MQTT — Mosquitto on LAPTOP =================
const char* MQTT_SERVER = "192.168.137.1";    // ← YOUR LAPTOP'S IP on Pi hotspot
const int   MQTT_PORT   = 1883;
const char* MQTT_CLIENT = "ESP32_Weather_Node";

// ================= MQTT TOPICS (publish only) =================
const char* TOPIC_TEMP         = "home/weather/temperature";
const char* TOPIC_HUMIDITY     = "home/weather/humidity";
const char* TOPIC_RAIN_PERCENT = "home/weather/rain_percent";
const char* TOPIC_RAIN_STATUS  = "home/weather/rain_status";
const char* TOPIC_RAIN_DIGITAL = "home/weather/rain_digital";

// ================= OLED =================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ================= DHT =================
#define DHTPIN  4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ================= RGB =================
#define RED_PIN   25
#define GREEN_PIN 26
#define BLUE_PIN  27

// ================= RAIN SENSOR =================
#define RAIN_DO 15
#define RAIN_AO 34

#define DRY_VALUE 3500
#define WET_VALUE 1200

// ================= PUBLISH INTERVAL =================
#define PUBLISH_INTERVAL_MS 5000   // publish every 5 seconds

// ================= GLOBALS =================
float    temperature;
float    humidity;
int      rainAnalog;
int      rainPercent;
int      rainDigital;
String   rainStatus;

unsigned long lastPublish = 0;

// ================= OBJECTS =================
WiFiClient   espClient;
PubSubClient mqtt(espClient);

// ============================================================
//  RGB HELPER
// ============================================================
void setColor(bool r, bool g, bool b)
{
  digitalWrite(RED_PIN,   r);
  digitalWrite(GREEN_PIN, g);
  digitalWrite(BLUE_PIN,  b);
}

void startupEffect()
{
  setColor(HIGH, LOW,  LOW);  delay(250);
  setColor(LOW,  HIGH, LOW);  delay(250);
  setColor(LOW,  LOW,  HIGH); delay(250);
  setColor(HIGH, HIGH, HIGH); delay(250);
  setColor(LOW,  LOW,  LOW);
}

// ============================================================
//  READ ALL SENSORS
// ============================================================
void readSensors()
{
  temperature  = dht.readTemperature();
  humidity     = dht.readHumidity();
  rainAnalog   = analogRead(RAIN_AO);
  rainDigital  = digitalRead(RAIN_DO);
  rainPercent  = map(rainAnalog, DRY_VALUE, WET_VALUE, 0, 100);
  rainPercent  = constrain(rainPercent, 0, 100);

  if (rainPercent < 30)       rainStatus = "CLEAR";
  else if (rainPercent < 70)  rainStatus = "LIGHT RAIN";
  else                        rainStatus = "HEAVY RAIN";
}

// ============================================================
//  PUBLISH TO MQTT
// ============================================================
void publishData()
{
  char buf[16];

  dtostrf(temperature, 4, 1, buf);
  mqtt.publish(TOPIC_TEMP, buf);

  dtostrf(humidity, 4, 1, buf);
  mqtt.publish(TOPIC_HUMIDITY, buf);

  itoa(rainPercent, buf, 10);
  mqtt.publish(TOPIC_RAIN_PERCENT, buf);

  mqtt.publish(TOPIC_RAIN_STATUS, rainStatus.c_str());

  itoa(rainDigital, buf, 10);
  mqtt.publish(TOPIC_RAIN_DIGITAL, buf);

  Serial.println("[MQTT] Published sensor data");
}

// ============================================================
//  UPDATE OLED
// ============================================================
void updateOLED()
{
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);

  display.setCursor(0, 0);
  display.println("SMART WEATHER");
  display.drawLine(0, 10, 128, 10, WHITE);

  display.setCursor(0, 16);
  display.print("Temp : ");
  display.print(temperature);
  display.println(" C");

  display.setCursor(0, 28);
  display.print("Hum  : ");
  display.print(humidity);
  display.println(" %");

  display.setCursor(0, 40);
  display.print("Rain : ");
  display.print(rainPercent);
  display.println(" %");

  display.setCursor(0, 54);
  display.print(rainStatus);

  display.display();
}

// ============================================================
//  UPDATE RGB LED BASED ON RAIN
// ============================================================
void updateRGB()
{
  if      (rainPercent < 30) setColor(LOW,  HIGH, LOW);   // GREEN  — Clear
  else if (rainPercent < 70) setColor(LOW,  LOW,  HIGH);  // BLUE   — Light rain
  else                       setColor(HIGH, LOW,  LOW);   // RED    — Heavy rain
}

// ============================================================
//  CONNECT / RECONNECT MQTT
// ============================================================
void connectMQTT()
{
  while (!mqtt.connected()) {
    Serial.print("[MQTT] Connecting to broker...");

    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("MQTT Connecting...");
    display.display();

    if (mqtt.connect(MQTT_CLIENT)) {
      Serial.println(" Connected!");

      display.clearDisplay();
      display.setCursor(0, 0);
      display.println("MQTT OK");
      display.display();
      delay(1000);

    } else {
      Serial.print(" Failed. RC=");
      Serial.print(mqtt.state());
      Serial.println(" — retrying in 3s");

      display.clearDisplay();
      display.setCursor(0, 0);
      display.println("MQTT Failed");
      display.println("Retry in 3s...");
      display.display();
      delay(3000);
    }
  }
}

// ============================================================
//  SETUP
// ============================================================
void setup()
{
  Serial.begin(115200);

  // RGB
  pinMode(RED_PIN,   OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN,  OUTPUT);
  pinMode(RAIN_DO,   INPUT);

  dht.begin();

  // OLED
  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED FAILED");
    while (true);
  }

  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(12, 10);
  display.println("SMART");
  display.setCursor(5, 38);
  display.println("WEATHER");
  display.display();

  startupEffect();

  // WiFi — connect to Pi hotspot
  WiFi.begin(ssid, password);

  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Connecting WiFi...");
  display.display();

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n[WiFi] Connected → " + WiFi.localIP().toString());

  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("WiFi Connected");
  display.print(WiFi.localIP());
  display.display();

  setColor(LOW, HIGH, LOW);
  delay(2000);

  // MQTT
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  // Weather node only publishes — no callback needed
  connectMQTT();
}

// ============================================================
//  LOOP
// ============================================================
void loop()
{
  if (!mqtt.connected()) connectMQTT();
  mqtt.loop();

  readSensors();
  updateRGB();
  updateOLED();

  // Publish every PUBLISH_INTERVAL_MS milliseconds (non-blocking)
  unsigned long now = millis();
  if (now - lastPublish >= PUBLISH_INTERVAL_MS) {
    lastPublish = now;
    publishData();

    // Serial debug
    Serial.println("------------------------");
    Serial.print("Temp         : "); Serial.println(temperature);
    Serial.print("Humidity     : "); Serial.println(humidity);
    Serial.print("Rain Analog  : "); Serial.println(rainAnalog);
    Serial.print("Rain Percent : "); Serial.println(rainPercent);
    Serial.print("Rain Digital : "); Serial.println(rainDigital);
    Serial.print("Rain Status  : "); Serial.println(rainStatus);
  }
}
