// Include necessary libraries for display, sensors, and real-time clock
#include <Wire.h>                         // I2C communication
#include <Adafruit_SSD1306.h>            // OLED display driver
#include <Adafruit_SHT31.h>              // SHT31 temperature & humidity sensor
#include <RTClib.h>                       // Real Time Clock (PCF8563)
#include <AGS10.h>                        // AGS10 TVOC air quality sensor

// OLED display dimensions
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1                     // Reset pin not used

// Create display and sensor objects
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
Adafruit_SHT31 sht31 = Adafruit_SHT31();
RTC_PCF8563 rtc;
AGS10 ags10;  // AGS10 TVOC sensor over I2C

// Define ESP32 GPIO pins
#define BUZZER_PIN 13
#define BUTTON_PIN 14

// User-defined information
const char* userName = "Gaithaingam Gonmei";
const char* userAge = "";
const char* bloodGroup = "";
const char* homePhone = "+91 xxxxxxxxxx";
const char* homeAddress = "Chingmeirong, Imphal";
const char* stateAddress = "Manipur, India";

// Variables for screen/page switching
uint8_t screenIndex = 0;                         // Current display page index
unsigned long lastInteractionTime = 0;           // Last time user pressed button
const unsigned long DISPLAY_TIMEOUT = 10000;     // Time before turning off display (10s)
bool displayOn = true;                           // Display power state
bool lastButtonState = HIGH;                     // For debouncing the button
unsigned long debounceDelay = 200;
unsigned long lastDebounceTime = 0;

// Buzzer tone control
unsigned long toneStartTime = 0;
bool isToneActive = false;

// Screen update timing control
unsigned long lastUpdateTime = 0;
const unsigned long updateInterval = 500;        // Update interval for live data screens (0.5s)

// Sensor readings
float temperature, humidity;
int tvocPPB;

void setup() {
  Serial.begin(115200);                                      // Start serial communication
  pinMode(BUTTON_PIN, INPUT_PULLUP);                         // Configure button pin
  pinMode(BUZZER_PIN, OUTPUT);                               // Configure buzzer pin

  Wire.begin(21, 22);                                        // Initialize I2C with custom SDA/SCL for ESP32

  // Initialize OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED init failed"));
    while (true);
  }
  display.setRotation(2);                                    // Rotate OLED 180 degrees
  display.clearDisplay();
  display.display();

  // Initialize RTC
  if (!rtc.begin()) {
    Serial.println("Couldn't find RTC");
    while (1);
  }

  // Initialize temperature/humidity sensor
  if (!sht31.begin(0x44)) {
    Serial.println("Couldn't find SHT31");
    while (1);
  }

  ags10.begin();                                             // Initialize AGS10 TVOC sensor
  lastInteractionTime = millis();                            // Record initial interaction time
}

void loop() {
  readSensors();               // Continuously read sensor data
  handleButton();              // Check for button press and change screen
  manageDisplayTimeout();      // Turn off display if idle

  // Live updates for first 3 screens
  if (displayOn && (screenIndex == 0 || screenIndex == 1 || screenIndex == 2)) {
    if (millis() - lastUpdateTime >= updateInterval) {
      updateDisplay(screenIndex);
      lastUpdateTime = millis();
    }
  }
}

// Read temperature, humidity, and TVOC data
void readSensors() {
  static unsigned long lastTVOCRead = 0;

  temperature = sht31.readTemperature();          // Read temperature
  humidity = sht31.readHumidity();                // Read humidity

  // Read TVOC no faster than every 1600ms
  if (millis() - lastTVOCRead >= 1600) {
    tvocPPB = ags10.readTVOC();
    lastTVOCRead = millis();
    Serial.print("TVOC: ");
    Serial.println(tvocPPB);
  }
}

// Handle screen navigation and button-press tone
void handleButton() {
  bool buttonState = digitalRead(BUTTON_PIN);
  if (buttonState == LOW && lastButtonState == HIGH && (millis() - lastDebounceTime > debounceDelay)) {
    lastDebounceTime = millis();
    screenIndex = displayOn ? (screenIndex + 1) % 6 : 0;
    displayOn = true;
    display.ssd1306_command(SSD1306_DISPLAYON);
    lastInteractionTime = millis();
    updateDisplay(screenIndex);

    tone(BUZZER_PIN, 3700);               // Start tone
    toneStartTime = millis();
    isToneActive = true;
  }

  if (isToneActive && (millis() - toneStartTime >= 20)) {
    noTone(BUZZER_PIN);                   // Stop tone after 20ms
    isToneActive = false;
  }

  lastButtonState = buttonState;
}

// Turns off OLED after timeout, but system keeps running
void manageDisplayTimeout() {
  if (displayOn && (millis() - lastInteractionTime > DISPLAY_TIMEOUT)) {
    display.clearDisplay();
    display.display();
    display.ssd1306_command(SSD1306_DISPLAYOFF);
    displayOn = false;
  }
}

// Display current screen based on index
void updateDisplay(uint8_t index) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 0);

  switch (index) {
    case 0:
      showDateTime();
      break;
    case 1:
      display.setTextSize(1);
      display.setCursor(0, 0);
      display.printf("Temperature\n");
      display.setTextSize(2);
      display.setCursor(0, 12);
      display.printf("%.2f C\n", temperature);
      display.setTextSize(1);
      display.setCursor(0, 35);
      display.printf("Humidity\n");
      display.setTextSize(2);
      display.setCursor(0, 47);
      display.printf("%.2f %%", humidity);
      break;
    case 2:
      showAirQuality(tvocPPB);
      break;
    case 3:
      display.println("User Info\n");
      display.println("User Name:\n");
      display.setCursor(0, 30);
      display.println(userName);
      display.setCursor(0, 42);
      display.println("Age: " + String(userAge));
      display.setCursor(0, 54);
      display.println("Blood: "+String(bloodGroup));
      break;
    case 4:
      display.println("Home Phone\n");
      display.println(String(homePhone));
      break;
    case 5:
      display.println("Home Address\n");
      display.println(String(homeAddress));
      display.setCursor(0, 27);
      display.println(String(stateAddress));
      break;
  }

  display.display();
}

// Show current date, day and time
void showDateTime() {
  DateTime now = rtc.now();
  char daysOfTheWeek[7][10] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};

  int hour = now.hour();
  String ampm = "AM";
  if (hour >= 12) {
    ampm = "PM";
    if (hour > 12) hour -= 12;
  } else if (hour == 0) {
    hour = 12;
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(daysOfTheWeek[now.dayOfTheWeek()]);
  display.setTextSize(2);
  display.setCursor(0, 20);
  display.printf("%02d-%02d-%04d", now.day(), now.month(), now.year());
  display.setTextSize(2);
  display.setCursor(0, 45);
  display.printf("%02d:%02d %s", hour, now.minute(), ampm.c_str());
  display.display();
}

// Show air quality classification and raw TVOC value
void showAirQuality(int tvoc) {
  String quality = "Unknown";
  if (tvoc < 200) quality = "Excellent";
  else if (tvoc < 400) quality = "Good";
  else if (tvoc < 800) quality = "Moderate";
  else if (tvoc < 1000) quality = "Poor";
  else quality = "Unhealthy";

  display.printf("Air Quality\n");
  display.setTextSize(2);
  display.setCursor(0, 12);
  display.printf("%s\n", quality.c_str());
  display.setTextSize(1);
  display.setCursor(0, 35);
  display.printf("TVOC\n");
  display.setTextSize(2);
  display.setCursor(0, 47);
  display.printf("%d ppb\n", tvoc);
}
