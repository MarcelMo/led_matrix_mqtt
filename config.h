// config.h - DEINE KONFIGURATION
// ==========================================

// WiFi Settings
const char* WIFI_SSID = "MM";
const char* WIFI_PASSWORD = "katrinsnetz";

// MQTT Settings
const char* MQTT_SERVER = "192.168.178.48";
const char* MQTT_USER = "marcel";
const char* MQTT_PASSWORD = "mqttmonroe";
const int MQTT_PORT = 1883;

// ===== GERÄTEKONFIGURATION =====
const char* DEVICE_NAME = "ledmatrix";       // WICHTIG: Eindeutiger Name für jedes Gerät!
const char* DEVICE_LOCATION = "arbeitszimmer";       // Optional: Standort
const char* MQTT_CLIENT_ID = "ESP32C3-LEDMatrix";

// Hardware Pins
const int LED_PIN = 2;           // WS2812B Datenpin
const int BLUE_LED_PIN = 8;       // Blaue Status LED
const int SDA_PIN = 5;            // OLED SDA
const int SCL_PIN = 6;            // OLED SCL

// LED Settings
const int NUM_LEDS = 64;
const int DEFAULT_BRIGHTNESS = 255;  // 0-255

// Display Settings
const int OLED_ADDRESS = 0x3C;     // OLED I2C Adresse

// Persistence Settings
const bool SAVE_IMMEDIATELY = true;     // Sofort speichern bei Änderung
const unsigned long SAVE_INTERVAL = 30000;  // Auto-save alle 30 Sekunden
const bool RESET_STATES_ON_STARTUP = false; // Auf true setzen zum Löschen

const unsigned long DEFAULT_BLINK_INTERVAL_MS = 500;  // 500ms = 1Hz Blinken
const float DEFAULT_BLINK_FREQUENCY_HZ = 1.0;         // 1.0 Hz
const bool DEFAULT_BLINK_ENABLED = false;             // Blinken standardmäßig aus

// Debug
const bool DEBUG = false;           // Serial Output an/aus