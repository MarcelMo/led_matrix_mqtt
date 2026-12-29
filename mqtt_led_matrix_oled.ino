// ledmatrix.ino - MIT BLINK-FUNKTION
// ====================================================

#include "config.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>

// ===== GLOBALE OBJEKTE =====
Adafruit_SSD1306 display(128, 64, &Wire, -1);
Adafruit_NeoPixel pixels = Adafruit_NeoPixel(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
WiFiClient espClient;
PubSubClient client(espClient);
Preferences preferences;

// ===== ERWEITERTE LED DATEN =====
struct Led {
  bool state;           // An/Aus
  uint32_t color;       // Farbe
  bool changed;         // Für Auto-Save
  
  // Blink-Funktion
  bool blinkEnabled;    // Blinken an/aus
  bool pulse; // Softes Blinken
  float blinkFrequency; // Hz (z.B. 1.0 für 1x pro Sekunde)
  unsigned long blinkInterval; // Berechnetes Intervall in ms
  unsigned long lastBlinkTime; // Letzter Wechsel
  bool blinkState;      // Aktueller Blink-Zustand (an/aus im Blink-Rhythmus)
};
Led leds[NUM_LEDS];

// ===== GLOBALE VARIABLEN =====
unsigned long lastSaveTime = 0;
bool anyStateChanged = false;
unsigned long lastReconnectAttempt = 0;
const unsigned long RECONNECT_INTERVAL = 5000;
unsigned long lastBlinkUpdate = 0;
const unsigned long BLINK_UPDATE_INTERVAL = 10; // Alle 10ms prüfen für glattes Blinken

// ===== HILFSFUNKTIONEN =====
uint32_t hexStringToColor(String hex) {
  hex.replace("#", "");
  return strtoul(hex.c_str(), NULL, 16);
}

String colorToHexString(uint32_t color) {
  char hexBuffer[8];
  sprintf(hexBuffer, "#%06X", color);
  return String(hexBuffer);
}

// Berechne Blink-Intervall aus Frequenz
unsigned long frequencyToInterval(float hz) {
  if (hz <= 0) return 1000; // Default 1Hz bei 0 oder negativ
  return (unsigned long)(1000.0 / hz); // ms pro Zyklus
}

// ===== BLINK-LOGIK =====
void updateBlink() {
  unsigned long now = millis();
  
  for (int i = 0; i < NUM_LEDS; i++) {
    if (leds[i].blinkEnabled && leds[i].state) {
      if (leds[i].pulse) continue;
      if (now - leds[i].lastBlinkTime >= leds[i].blinkInterval / 2) {
        // Blinkzustand umschalten
        leds[i].blinkState = !leds[i].blinkState;
        leds[i].lastBlinkTime = now;
        leds[i].changed = true;
      }
    } else {
      // Blinken aus oder LED aus -> blinkState = true (zeigt volle Farbe)
      leds[i].blinkState = true;
    }
  }
}

void updateLEDs() {
  unsigned long now = millis();
  for (int i = 0; i < NUM_LEDS; i++) {
    if (leds[i].state) {
      if (leds[i].blinkEnabled && leds[i].pulse && leds[i].blinkInterval) {
        unsigned long elapsed = now - leds[i].lastBlinkTime;
        unsigned long phaseMs = elapsed % leds[i].blinkInterval;
        leds[i].lastBlinkTime = now - phaseMs;
        // Cosine fade between 15% and 100% of the original RGB values.
        float phase = float(phaseMs) / leds[i].blinkInterval;
        float level = 0.575f + 0.425f * cosf(2.0f * PI * phase);
        uint32_t color = leds[i].color;
        pixels.setPixelColor(i, lroundf(((color >> 16) & 255) * level),
                                lroundf(((color >> 8) & 255) * level),
                                lroundf((color & 255) * level));
      } else if (leds[i].blinkEnabled && !leds[i].blinkState) {
        // Blink-Zustand: AUS (im Blink-Rhythmus)
        pixels.setPixelColor(i, 0);
      } else {
        // Normal an oder Blink-Zustand: AN
        pixels.setPixelColor(i, leds[i].color);
      }
    } else {
      // LED komplett aus
      pixels.setPixelColor(i, 0);
    }
  }
  pixels.show();
  
  if (DEBUG && millis() % 1000 < 20) { // Nur alle ~1 Sekunde loggen
    static int counter = 0;
    if (counter++ % 10 == 0) { // Nur alle 10 Sekunden
      Serial.print("Blink update - LED0: ");
      Serial.print(leds[0].blinkEnabled ? "BLINK " : "NOBLINK ");
      Serial.print("state=");
      Serial.print(leds[0].blinkState ? "ON" : "OFF");
      Serial.print(" freq=");
      Serial.print(leds[0].blinkFrequency, 1);
      Serial.println("Hz");
    }
  }
}

// ===== FLASH SPEICHER =====
void saveLEDStates() {
  if (DEBUG) Serial.println("Saving LED states to flash...");
  
  preferences.begin("ledmatrix", false);
  
  preferences.putString("device_name", DEVICE_NAME);
  preferences.putString("location", DEVICE_LOCATION);
  
  // LED Daten speichern (inkl. Blink)
  for (int i = 0; i < NUM_LEDS; i++) {
    String keyState = "led" + String(i) + "_state";
    String keyColor = "led" + String(i) + "_color";
    String keyBlink = "led" + String(i) + "_blink";
    String keyPulse = "led" + String(i) + "_pulse";
    String keyFreq = "led" + String(i) + "_freq";
    
    preferences.putBool(keyState.c_str(), leds[i].state);
    preferences.putUInt(keyColor.c_str(), leds[i].color);
    preferences.putBool(keyBlink.c_str(), leds[i].blinkEnabled);
    preferences.putBool(keyPulse.c_str(), leds[i].pulse);
    preferences.putFloat(keyFreq.c_str(), leds[i].blinkFrequency);
    
    leds[i].changed = false;
  }
  
  preferences.putBool("initialized", true);
  preferences.putULong("last_save", millis());
  preferences.putUInt("save_count", preferences.getUInt("save_count", 0) + 1);
  
  preferences.end();
  
  anyStateChanged = false;
  
  if (DEBUG) Serial.println("States saved!");
}

void loadLEDStates() {
  if (DEBUG) Serial.println("Loading LED states from flash...");
  
  preferences.begin("ledmatrix", true);
  
  if (RESET_STATES_ON_STARTUP || !preferences.getBool("initialized", false)) {
    if (DEBUG) Serial.println("Using defaults");
    preferences.end();
    return;
  }
  
  String savedName = preferences.getString("device_name", "");
  if (savedName != DEVICE_NAME) {
    if (DEBUG) {
      Serial.print("Device name mismatch! Saved: ");
      Serial.println(savedName);
    }
    preferences.end();
    return;
  }
  
  for (int i = 0; i < NUM_LEDS; i++) {
    String keyState = "led" + String(i) + "_state";
    String keyColor = "led" + String(i) + "_color";
    String keyBlink = "led" + String(i) + "_blink";
    String keyPulse = "led" + String(i) + "_pulse";
    String keyFreq = "led" + String(i) + "_freq";
    
    leds[i].state = preferences.getBool(keyState.c_str(), false);
    leds[i].color = preferences.getUInt(keyColor.c_str(), 0xFFFFFF);
    leds[i].blinkEnabled = preferences.getBool(keyBlink.c_str(), DEFAULT_BLINK_ENABLED);
    leds[i].pulse = preferences.getBool(keyPulse.c_str(), false);
    leds[i].blinkFrequency = preferences.getFloat(keyFreq.c_str(), DEFAULT_BLINK_FREQUENCY_HZ);
    leds[i].blinkInterval = frequencyToInterval(leds[i].blinkFrequency);
    leds[i].blinkState = true; // Start mit an
    leds[i].lastBlinkTime = 0;
    leds[i].changed = false;
  }
  
  if (DEBUG) {
    int blinkingLEDs = 0;
    for (int i = 0; i < NUM_LEDS; i++) {
      if (leds[i].blinkEnabled) blinkingLEDs++;
    }
    Serial.print("Loaded ");
    Serial.print(blinkingLEDs);
    Serial.println(" blinking LEDs");
  }
  
  preferences.end();
  
  updateLEDs();
}

void checkAutoSave() {
  if (anyStateChanged) {
    if (SAVE_IMMEDIATELY) {
      saveLEDStates();
    } else if (millis() - lastSaveTime > SAVE_INTERVAL) {
      saveLEDStates();
      lastSaveTime = millis();
    }
  }
}

// ===== MQTT TOPIC FUNKTIONEN =====
String getMqtt0StateTopic(int ledIndex) {
  String ledNum = String(ledIndex + 1);
  if (ledNum.length() < 2) ledNum = "0" + ledNum;
  return "mqtt.0." + String(DEVICE_NAME) + ".led" + ledNum + ".state";
}

String getMqtt0ColorTopic(int ledIndex) {
  String ledNum = String(ledIndex + 1);
  if (ledNum.length() < 2) ledNum = "0" + ledNum;
  return "mqtt.0." + String(DEVICE_NAME) + ".led" + ledNum + ".color";
}

String getMqtt0BlinkTopic(int ledIndex) {
  String ledNum = String(ledIndex + 1);
  if (ledNum.length() < 2) ledNum = "0" + ledNum;
  return "mqtt.0." + String(DEVICE_NAME) + ".led" + ledNum + ".blink";
}

String getMqtt0PulseTopic(int ledIndex) {
  String ledNum = String(ledIndex + 1);
  if (ledNum.length() < 2) ledNum = "0" + ledNum;
  return "mqtt.0." + String(DEVICE_NAME) + ".led" + ledNum + ".pulse";
}
String getMqtt0FreqTopic(int ledIndex) {
  String ledNum = String(ledIndex + 1);
  if (ledNum.length() < 2) ledNum = "0" + ledNum;
  return "mqtt.0." + String(DEVICE_NAME) + ".led" + ledNum + ".freq";
}

// ===== MQTT CALLBACK =====
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  payload[length] = '\0';
  String topicStr = String(topic);
  String value = String((char*)payload);
  
  if (DEBUG) {
    Serial.print("MQTT: ");
    Serial.print(topicStr);
    Serial.print(" = ");
    Serial.println(value);
  }
  
  // Topic parsen
  String mqtt0Prefix = "mqtt.0." + String(DEVICE_NAME) + ".led";
  String simplePrefix = String(DEVICE_NAME) + "/led";
  
  int ledIndex = -1;
  String type = "";
  bool isMqtt0Format = false;
  
  if (topicStr.startsWith(mqtt0Prefix)) {
    isMqtt0Format = true;
    String rest = topicStr.substring(mqtt0Prefix.length());
    int dotPos = rest.indexOf('.');
    if (dotPos != -1) {
      String ledStr = rest.substring(0, dotPos);
      type = rest.substring(dotPos + 1);
      ledIndex = ledStr.toInt() - 1;
    }
  } else if (topicStr.startsWith(simplePrefix)) {
    String rest = topicStr.substring(simplePrefix.length());
    int slashPos = rest.indexOf('/');
    if (slashPos != -1) {
      String ledStr = rest.substring(0, slashPos);
      type = rest.substring(slashPos + 1);
      ledIndex = ledStr.toInt() - 1;
    }
  }
  
  if (ledIndex < 0 || ledIndex >= NUM_LEDS) return;
  
  bool changed = false;
  
  if (type == "state") {
    bool newState = (value == "1" || value == "true" || value == "on");
    if (leds[ledIndex].state != newState) {
      leds[ledIndex].state = newState;
      if (newState && leds[ledIndex].pulse) leds[ledIndex].lastBlinkTime = millis();
      leds[ledIndex].changed = true;
      anyStateChanged = true;
      changed = true;
    }
  } 
  else if (type == "color") {
    if (value.startsWith("#") && (value.length() == 7 || value.length() == 4)) {
      uint32_t newColor = hexStringToColor(value);
      if (leds[ledIndex].color != newColor) {
        leds[ledIndex].color = newColor;
        leds[ledIndex].changed = true;
        anyStateChanged = true;
        changed = true;
      }
    }
  }
  else if (type == "blink" || type == "pulse") {
    bool& setting = type == "pulse" ? leds[ledIndex].pulse : leds[ledIndex].blinkEnabled;
    bool newBlink = (value == "1" || value == "true" || value == "on");
    if (setting != newBlink) {
      setting = newBlink;
      leds[ledIndex].blinkState = true; // Reset auf an
      leds[ledIndex].lastBlinkTime = millis();
      leds[ledIndex].changed = true;
      anyStateChanged = true;
      changed = true;
      
      if (DEBUG) {
        Serial.print("LED ");
        Serial.print(ledIndex + 1);
        Serial.print(type == "pulse" ? " pulse: " : " blink: ");
        Serial.println(newBlink ? "ON" : "OFF");
      }
    }
  }
  else if (type == "freq") {
    float newFreq = value.toFloat();
    if (newFreq > 0 && newFreq <= 50.0) { // Max 50Hz (20ms Intervall)
      if (abs(leds[ledIndex].blinkFrequency - newFreq) > 0.01) {
        leds[ledIndex].blinkFrequency = newFreq;
        leds[ledIndex].blinkInterval = frequencyToInterval(newFreq);
        leds[ledIndex].blinkState = true; // Reset
        leds[ledIndex].lastBlinkTime = millis();
        leds[ledIndex].changed = true;
        anyStateChanged = true;
        changed = true;
        
        if (DEBUG) {
          Serial.print("LED ");
          Serial.print(ledIndex + 1);
          Serial.print(" frequency: ");
          Serial.print(newFreq, 1);
          Serial.println(" Hz");
        }
      }
    }
  }
  
  if (changed) {
    updateLEDs();
    
    // Bestätigung senden
    if (isMqtt0Format) {
      if (type == "state") {
        client.publish(getMqtt0StateTopic(ledIndex).c_str(), 
                       leds[ledIndex].state ? "true" : "false", 
                       true);
      }
      else if (type == "color") {
        client.publish(getMqtt0ColorTopic(ledIndex).c_str(), 
                       colorToHexString(leds[ledIndex].color).c_str(), 
                       true);
      }
      else if (type == "blink") {
        client.publish(getMqtt0BlinkTopic(ledIndex).c_str(), 
                       leds[ledIndex].blinkEnabled ? "true" : "false", 
                       true);
      }
      else if (type == "pulse") {
        client.publish(getMqtt0PulseTopic(ledIndex).c_str(),
                       leds[ledIndex].pulse ? "true" : "false",
                       true);
      }
      else if (type == "freq") {
        char freqStr[10];
        dtostrf(leds[ledIndex].blinkFrequency, 1, 1, freqStr);
        client.publish(getMqtt0FreqTopic(ledIndex).c_str(), freqStr, true);
      }
    }
    
    checkAutoSave();
  }
}

// ===== MQTT RECONNECT =====
void reconnectMQTT() {
  unsigned long now = millis();
  if (now - lastReconnectAttempt < RECONNECT_INTERVAL) {
    return;
  }
  lastReconnectAttempt = now;
  
  if (DEBUG) Serial.print("MQTT connecting... ");
  
  String clientId = String(MQTT_CLIENT_ID) + "-";
  clientId += String((uint32_t)ESP.getEfuseMac(), HEX);
  
  if (client.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD, 
                     (String(DEVICE_NAME) + "/status").c_str(), 0, true, "offline")) {
    if (DEBUG) Serial.println("connected!");
    
    // Topics subscriben (ALLE 5 Typen pro LED)
    for (int i = 0; i < NUM_LEDS; i++) {
      client.subscribe(getMqtt0StateTopic(i).c_str());
      client.subscribe(getMqtt0ColorTopic(i).c_str());
      client.subscribe(getMqtt0BlinkTopic(i).c_str());
      client.subscribe(getMqtt0PulseTopic(i).c_str());
      client.subscribe(getMqtt0FreqTopic(i).c_str());
    }
    
    // Aktuelle States publishen
    delay(100);
    for (int i = 0; i < NUM_LEDS; i++) {
      client.publish(getMqtt0StateTopic(i).c_str(), 
                     leds[i].state ? "true" : "false", 
                     true);
      client.publish(getMqtt0ColorTopic(i).c_str(), 
                     colorToHexString(leds[i].color).c_str(), 
                     true);
      client.publish(getMqtt0BlinkTopic(i).c_str(), 
                     leds[i].blinkEnabled ? "true" : "false", 
                     true);
      
      client.publish(getMqtt0PulseTopic(i).c_str(),
                     leds[i].pulse ? "true" : "false",
                     true);
      char freqStr[10];
      dtostrf(leds[i].blinkFrequency, 1, 1, freqStr);
      client.publish(getMqtt0FreqTopic(i).c_str(), freqStr, true);
      
      delay(5);
    }
    
  } else {
    if (DEBUG) {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" retry in 5s");
    }
  }
}

// ===== DISPLAY UPDATE =====
void updateDisplay() {
  static unsigned long lastDisplayUpdate = 0;
  if (millis() - lastDisplayUpdate < 1000) return;
  lastDisplayUpdate = millis();
  
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  
  // Gerätename
  display.setCursor(0, 0);
  display.print(DEVICE_NAME);
  
  // MQTT Status
  display.setCursor(0, 12);
  display.print("MQTT: ");
  display.print(client.connected() ? "OK" : "NO");
  
  // Blinkende LEDs zählen
  int blinking = 0;
  int active = 0;
  for (int i = 0; i < NUM_LEDS; i++) {
    if (leds[i].state) {
      active++;
      if (leds[i].blinkEnabled) blinking++;
    }
  }
  
  display.setCursor(0, 24);
  display.print("LEDs: ");
  display.print(active);
  display.print("/");
  display.print(NUM_LEDS);
  
  display.setCursor(0, 36);
  display.print("Blink: ");
  display.print(blinking);
  
  // Frequenz Info (erste blinkende LED)
  for (int i = 0; i < NUM_LEDS; i++) {
    if (leds[i].blinkEnabled && leds[i].state) {
      display.setCursor(0, 48);
      display.print("Freq: ");
      display.print(leds[i].blinkFrequency, 1);
      display.print("Hz");
      break;
    }
  }
  
  display.display();
}

// ===== SETUP =====
void setup() {
  if (DEBUG) {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n=== LED Matrix with BLINK ===");
    Serial.print("Device: ");
    Serial.println(DEVICE_NAME);
  }
  
  pinMode(BLUE_LED_PIN, OUTPUT);
  digitalWrite(BLUE_LED_PIN, LOW);
  
  Wire.begin(SDA_PIN, SCL_PIN);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    if (DEBUG) Serial.println("OLED failed!");
  }
  
  pixels.begin();
  pixels.setBrightness(DEFAULT_BRIGHTNESS);
  pixels.clear();
  
  // LEDs initialisieren
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i].state = false;
    leds[i].color = 0xFFFFFF;
    leds[i].blinkEnabled = DEFAULT_BLINK_ENABLED;
    leds[i].pulse = false;
    leds[i].blinkFrequency = DEFAULT_BLINK_FREQUENCY_HZ;
    leds[i].blinkInterval = frequencyToInterval(DEFAULT_BLINK_FREQUENCY_HZ);
    leds[i].blinkState = true;
    leds[i].lastBlinkTime = 0;
    leds[i].changed = false;
  }
  
  // States laden
  loadLEDStates();
  
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    if (DEBUG) Serial.print(".");
    digitalWrite(BLUE_LED_PIN, !digitalRead(BLUE_LED_PIN));
  }
  digitalWrite(BLUE_LED_PIN, HIGH);
  
  if (DEBUG) {
    Serial.println("\nWiFi OK!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  }
  
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(mqttCallback);
  client.setBufferSize(512);
  
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 20);
  display.println("Blink Enabled");
  display.setCursor(10, 30);
  display.println("Ready!");
  display.display();
  
  delay(1000);
}

// ===== MAIN LOOP =====
void loop() {
  if (!client.connected()) {
    reconnectMQTT();
  }
  client.loop();
  
  // Blink-Update (schnell)
  if (millis() - lastBlinkUpdate >= BLINK_UPDATE_INTERVAL) {
    updateBlink();
    updateLEDs();
    lastBlinkUpdate = millis();
  }
  
  // Display-Update (langsam)
  updateDisplay();
  
  checkAutoSave();
  
  delay(1);
}