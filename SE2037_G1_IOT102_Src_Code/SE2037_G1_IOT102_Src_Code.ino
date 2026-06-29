/************************************************************
 * Smart Door Lock - Refactored version
 * Goals:
 *  - Clear logic, easy to explain in presentation/Q&A
 *  - Blynk V0 is the real lock state: 0 = LOCKED, 1 = UNLOCKED
 *  - No auto-lock after 5 seconds
 *  - LCD is left-aligned with a small indent
 *  - Safer ESP32 pin map, avoiding GPIO2/GPIO4/GPIO12
 ************************************************************/

/*************** BLYNK CONFIG ***************/
#define BLYNK_TEMPLATE_ID "TMPL6BiI7lqiS"
#define BLYNK_TEMPLATE_NAME "SmartLock"
#define BLYNK_AUTH_TOKEN "LxEekShqRrI4mcpiGJ0btzEa7iVnv99i"

#include <Arduino.h>
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Keypad.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include <Adafruit_Fingerprint.h>
#include <EEPROM.h>
#include <NewPing.h>

char auth[] = BLYNK_AUTH_TOKEN;
char ssid[] = "f-code";
char pass[] = "phuc0710";

/*************** PIN CONFIG ***************/
// LCD I2C uses default ESP32 I2C: SDA = GPIO21, SCL = GPIO22
// (handled internally by LiquidCrystal_I2C, no manual Wire.begin needed)

// Ultrasonic HY-SRF05
#define TRIG_PIN 23
#define ECHO_PIN 34       // input-only pin, good for Echo
#define MAX_DIST 200

// Servo SG90
#define SERVO_PIN 18

// Fingerprint AS608 - UART2
#define FP_RX 16          // ESP32 RX2  <- AS608 TX
#define FP_TX 17          // ESP32 TX2  -> AS608 RX

// Blynk virtual pins
#define VPIN_LOCK_CONTROL V0    // Integer: 0 = locked, 1 = unlocked
#define VPIN_LOCK_STATUS  V1    // String:  "LOCKED" / "UNLOCKED"

/*************** SYSTEM CONSTANTS ***************/
const byte LCD_COLS = 20;
const byte LCD_ROWS = 4;
const byte LCD_INDENT = 1;

const byte PIN_LENGTH = 4;
const String DEFAULT_USER_PASS = "1234";
const String DEFAULT_ADMIN_PASS = "6868";

const int LOCK_ANGLE = 90;
const int UNLOCK_ANGLE = 0;

const byte MAX_FAILS = 3;
const unsigned long LOCKOUT_TIME = 15000;          // 15 seconds
const unsigned long SCREEN_TIMEOUT = 10000;        // 10 seconds
const unsigned long INPUT_TIMEOUT = 15000;         // 15 seconds
const unsigned long FINGER_TIMEOUT = 12000;        // 12 seconds
const unsigned long WIFI_CONNECT_TIMEOUT = 10000;  // setup wait
const unsigned long WIFI_RETRY_INTERVAL = 15000;
const unsigned long BLYNK_RETRY_INTERVAL = 5000;
const unsigned long PROXIMITY_INTERVAL = 300;
const unsigned int WAKE_DISTANCE_CM = 50;

// EEPROM layout: user pass [0..3], admin pass [4..7], marker [8]
const int EEPROM_SIZE = 32;
const int EEPROM_USER_ADDR = 0;
const int EEPROM_ADMIN_ADDR = 4;
const int EEPROM_MARKER_ADDR = 8;
const byte EEPROM_MARKER = 0xAA;

/*************** HARDWARE OBJECTS ***************/
const byte ROWS = 4;
const byte COLS = 4;

char keys[ROWS][COLS] = {
  { '1', '2', '3', 'A' },
  { '4', '5', '6', 'B' },
  { '7', '8', '9', 'C' },
  { '*', '0', '#', 'D' }
};

// New organized keypad pin map
byte rowPins[ROWS] = { 27, 14, 13, 19 };
byte colPins[COLS] = { 32, 33, 25, 26 };

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);
LiquidCrystal_I2C lcd(0x27, LCD_COLS, LCD_ROWS);
Servo servo;
HardwareSerial fpSerial(2);
Adafruit_Fingerprint finger(&fpSerial);
NewPing sonar(TRIG_PIN, ECHO_PIN, MAX_DIST);

/*************** SYSTEM STATE ***************/
enum SystemMode {
  MODE_IDLE,    // locked, waiting
  MODE_AUTH,    // user is entering PIN or scanning finger
  MODE_ADMIN    // admin menu is active
};

SystemMode mode = MODE_IDLE;

String userPass = DEFAULT_USER_PASS;
String adminPass = DEFAULT_ADMIN_PASS;

bool doorUnlocked = false;     // this is the code-level lock state
bool lcdAwake = false;

byte failCount = 0;
byte lockoutCount = 0;          // consecutive lockouts → escalating time
int lastLockoutSecond = -1;

unsigned long lockoutEnd = 0;
unsigned long lastScreenWake = 0;
unsigned long lastWifiRetry = 0;
unsigned long lastBlynkRetry = 0;
unsigned long lastProximityCheck = 0;

/*************** LCD HELPERS ***************/
void wakeScreen() {
  lcd.backlight();
  lcdAwake = true;
  lastScreenWake = millis();
}

void sleepScreen() {
  lcd.noBacklight();
  lcdAwake = false;
}

void lcdClearLine(byte row) {
  lcd.setCursor(0, row);
  for (byte i = 0; i < LCD_COLS; i++) {
    lcd.print(' ');
  }
}

void lcdLine(byte row, const String &message) {
  lcdClearLine(row);
  lcd.setCursor(LCD_INDENT, row);

  String text = message;
  byte maxLen = LCD_COLS - LCD_INDENT;
  if (text.length() > maxLen) {
    text = text.substring(0, maxLen);
  }

  lcd.print(text);
}

void showMessage(const String &line1, const String &line2 = "") {
  wakeScreen();
  lcdLine(0, line1);
  lcdLine(1, line2);
}

String stars(byte count) {
  String result = "";
  for (byte i = 0; i < count; i++) {
    result += '*';
  }
  return result;
}

/*************** NETWORK + BLYNK ***************/
void syncBlynkDoorState() {
  if (WiFi.status() == WL_CONNECTED && Blynk.connected()) {
    Blynk.virtualWrite(VPIN_LOCK_CONTROL, doorUnlocked ? 1 : 0);
    Blynk.virtualWrite(VPIN_LOCK_STATUS, doorUnlocked ? "UNLOCKED" : "LOCKED");
  }
}

void maintainNetwork() {
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastWifiRetry >= WIFI_RETRY_INTERVAL) {
      WiFi.reconnect();
      lastWifiRetry = millis();
    }
    return;
  }

  if (!Blynk.connected()) {
    if (millis() - lastBlynkRetry >= BLYNK_RETRY_INTERVAL) {
      Blynk.connect(1000);     // short timeout, avoids long blocking
      lastBlynkRetry = millis();
    }
    return;
  }

  Blynk.run();
}

/*************** EEPROM PASSWORDS ***************/
void writePasswordToEEPROM(int startAddr, const String &password) {
  for (byte i = 0; i < PIN_LENGTH; i++) {
    EEPROM.write(startAddr + i, password[i]);
  }
}

String readPasswordFromEEPROM(int startAddr) {
  char buffer[PIN_LENGTH + 1];

  for (byte i = 0; i < PIN_LENGTH; i++) {
    buffer[i] = EEPROM.read(startAddr + i);
  }

  buffer[PIN_LENGTH] = '\0';
  return String(buffer);
}

void savePasswords() {
  writePasswordToEEPROM(EEPROM_USER_ADDR, userPass);
  writePasswordToEEPROM(EEPROM_ADMIN_ADDR, adminPass);
  EEPROM.write(EEPROM_MARKER_ADDR, EEPROM_MARKER);
  EEPROM.commit();
}

void loadPasswords() {
  if (EEPROM.read(EEPROM_MARKER_ADDR) != EEPROM_MARKER) {
    userPass = DEFAULT_USER_PASS;
    adminPass = DEFAULT_ADMIN_PASS;
    savePasswords();
    return;
  }

  userPass = readPasswordFromEEPROM(EEPROM_USER_ADDR);
  adminPass = readPasswordFromEEPROM(EEPROM_ADMIN_ADDR);

  // Simple safety check. If EEPROM contains invalid data, reset defaults.
  if (userPass.length() != PIN_LENGTH || adminPass.length() != PIN_LENGTH) {
    userPass = DEFAULT_USER_PASS;
    adminPass = DEFAULT_ADMIN_PASS;
    savePasswords();
  }
}

/*************** DOOR CONTROL ***************/
void setDoorState(bool unlocked) {
  doorUnlocked = unlocked;
  servo.write(doorUnlocked ? UNLOCK_ANGLE : LOCK_ANGLE);

  mode = MODE_IDLE;

  if (doorUnlocked) {
    showMessage("UNLOCKED", "D: Lock");
  } else {
    showMessage("LOCKED", "PIN/Finger");
  }

  syncBlynkDoorState();
}

void unlockDoor() {
  failCount = 0;
  lockoutCount = 0;              // reset escalating lockout on successful unlock
  setDoorState(true);
}

void lockDoor() {
  setDoorState(false);
}

/*************** LOCKOUT ***************/
bool isLockedOut() {
  return lockoutEnd != 0 && (long)(lockoutEnd - millis()) > 0;
}

void startLockout() {
  lockoutCount++;
  failCount = 0;
  lockoutEnd = millis() + (LOCKOUT_TIME * lockoutCount);  // 15s, 30s, 45s...
  lastLockoutSecond = -1;
  lockDoor();
}

bool handleLockout() {
  if (!isLockedOut()) {
    if (lockoutEnd != 0) {
      lockoutEnd = 0;
      lastLockoutSecond = -1;
      showMessage("LOCKED", "Try again");
    }
    return false;
  }

  int secLeft = (int)((lockoutEnd - millis() + 999) / 1000);
  if (secLeft != lastLockoutSecond) {
    showMessage("LOCKOUT", String(secLeft) + " sec");
    lastLockoutSecond = secLeft;
  }

  maintainNetwork();
  return true;
}

void registerFailedAttempt(const String &reason) {
  failCount++;

  if (failCount >= MAX_FAILS) {
    showMessage("TOO MANY FAILS", "Locking...");
    delay(800);
    startLockout();
    return;
  }

  byte triesLeft = MAX_FAILS - failCount;
  showMessage(reason, String("Left: ") + triesLeft);
  delay(900);
}

/*************** KEYPAD INPUT ***************/
char waitForKey(unsigned long timeoutMs) {
  unsigned long start = millis();

  while (millis() - start < timeoutMs) {
    maintainNetwork();

    char k = keypad.getKey();
    if (k) {
      wakeScreen();
      return k;
    }

    delay(10);
  }

  return 0;
}

String readPin(const String &prompt, char firstKey = 0) {
  String pin = "";
  showMessage(prompt, "");

  if (firstKey && isDigit(firstKey)) {
    pin += firstKey;
    lcdLine(1, stars(pin.length()));
  }

  unsigned long lastInput = millis();

  while (millis() - lastInput < INPUT_TIMEOUT) {
    maintainNetwork();

    char k = keypad.getKey();
    if (!k) {
      delay(10);
      continue;
    }

    wakeScreen();
    lastInput = millis();

    if (k == '*') {
      pin = "";
      lcdLine(1, "");
      continue;
    }

    if (k == 'D') {
      return "";       // cancel
    }

    if (isDigit(k) && pin.length() < PIN_LENGTH) {
      pin += k;
      lcdLine(1, stars(pin.length()));

      if (pin.length() == PIN_LENGTH) {
        delay(150);
        return pin;
      }
    }
  }

  showMessage("TIMEOUT", "Canceled");
  delay(700);
  return "";
}

String readNumber(const String &prompt, byte maxLength) {
  String value = "";
  showMessage(prompt, "# OK, D Back");

  unsigned long lastInput = millis();

  while (millis() - lastInput < INPUT_TIMEOUT) {
    maintainNetwork();

    char k = keypad.getKey();
    if (!k) {
      delay(10);
      continue;
    }

    wakeScreen();
    lastInput = millis();

    if (k == 'D') {
      return "";
    }

    if (k == '*') {
      value = "";
      lcdLine(1, "# OK, D Back");
      continue;
    }

    if (k == '#') {
      return value;
    }

    if (isDigit(k) && value.length() < maxLength) {
      value += k;
      lcdLine(1, value + " #=OK");
    }
  }

  showMessage("TIMEOUT", "Canceled");
  delay(700);
  return "";
}

/*************** FINGERPRINT HELPERS ***************/
int getNextFingerprintID() {
  for (int id = 1; id < 127; id++) {
    if (finger.loadModel(id) != FINGERPRINT_OK) {
      return id;
    }
  }
  return -1;
}

bool waitForFingerImage(unsigned long timeoutMs) {
  unsigned long start = millis();

  while (millis() - start < timeoutMs) {
    maintainNetwork();

    int result = finger.getImage();
    if (result == FINGERPRINT_OK) {
      return true;
    }

    if (result != FINGERPRINT_NOFINGER) {
      return false;
    }

    delay(50);
  }

  return false;
}

bool waitForFingerRemoved(unsigned long timeoutMs) {
  unsigned long start = millis();

  while (millis() - start < timeoutMs) {
    maintainNetwork();

    if (finger.getImage() == FINGERPRINT_NOFINGER) {
      return true;
    }

    delay(50);
  }

  return false;
}

void addFingerprint() {
  int id = getNextFingerprintID();

  if (id < 0) {
    showMessage("FP DB FULL", "");
    delay(1200);
    return;
  }

  showMessage(String("New ID: ") + id, "Place finger");

  if (!waitForFingerImage(FINGER_TIMEOUT)) {
    showMessage("NO FINGER", "Canceled");
    delay(1000);
    return;
  }

  if (finger.image2Tz(1) != FINGERPRINT_OK) {
    showMessage("IMAGE ERROR", "Try again");
    delay(1000);
    return;
  }

  showMessage("REMOVE", "finger");
  if (!waitForFingerRemoved(FINGER_TIMEOUT)) {
    showMessage("NOT REMOVED", "Canceled");
    delay(1000);
    return;
  }

  showMessage("PLACE AGAIN", "same finger");
  if (!waitForFingerImage(FINGER_TIMEOUT)) {
    showMessage("NO FINGER", "Canceled");
    delay(1000);
    return;
  }

  if (finger.image2Tz(2) != FINGERPRINT_OK) {
    showMessage("IMAGE ERROR", "Try again");
    delay(1000);
    return;
  }

  if (finger.createModel() != FINGERPRINT_OK) {
    showMessage("NO MATCH", "Try again");
    delay(1200);
    return;
  }

  if (finger.storeModel(id) == FINGERPRINT_OK) {
    showMessage("ADDED", String("ID: ") + id);
  } else {
    showMessage("SAVE ERROR", "");
  }

  delay(1300);
}

void deleteFingerprint() {
  String idText = readNumber("Delete ID:", 3);

  if (idText.length() == 0) {
    showMessage("NO ID", "Canceled");
    delay(900);
    return;
  }

  int id = idText.toInt();

  if (id < 1 || id > 127) {
    showMessage("INVALID ID", "Range: 1-127");
    delay(1000);
    return;
  }

  showMessage(String("Del ID:") + id + "?", "1=Yes Other=No");
  char confirm = waitForKey(INPUT_TIMEOUT);
  if (confirm != '1') {
    showMessage("CANCELED", "");
    delay(700);
    return;
  }

  if (finger.deleteModel(id) == FINGERPRINT_OK) {
    showMessage("DELETED", String("ID: ") + id);
  } else {
    showMessage("DELETE FAIL", String("ID: ") + id);
  }

  delay(1200);
}

/*************** PASSWORD MANAGEMENT ***************/
bool setNewPassword(String &targetPassword, const String &label) {
  String newPass = readPin(String("New ") + label + ":");
  if (newPass.length() != PIN_LENGTH) {
    showMessage("INVALID PIN", "Need 4 digits");
    delay(1000);
    return false;
  }

  String confirmPass = readPin("Confirm:");
  if (confirmPass != newPass) {
    showMessage("MISMATCH", "Not saved");
    delay(1000);
    return false;
  }

  targetPassword = newPass;
  savePasswords();
  showMessage(label + String(" SAVED"), "");
  delay(1000);
  return true;
}

void runAdminMenu() {
  mode = MODE_ADMIN;

  while (mode == MODE_ADMIN) {
    showMessage("1:Add 2:Del", "3:User 4:Admin");

    char k = waitForKey(INPUT_TIMEOUT);

    if (k == 0 || k == 'D') {
      showMessage("EXIT ADMIN", "");
      delay(700);
      mode = MODE_IDLE;
      showMessage("LOCKED", "PIN/Finger");
      return;
    }

    switch (k) {
      case '1': 
        addFingerprint();
        break;
      case '2': 
        deleteFingerprint();
        break;
      case '3': 
        setNewPassword(userPass, "USER PIN");
        break;
      case '4': 
        setNewPassword(adminPass, "ADMIN PIN");
        break;
    }
  }
}

/*************** AUTHENTICATION ***************/
void verifyPinFromKeypad(char firstKey) {
  if (isLockedOut()) return;

  mode = MODE_AUTH;
  String pin = readPin("PIN:", firstKey);

  if (pin.length() == 0) {
    mode = MODE_IDLE;
    showMessage("LOCKED", "PIN/Finger");
    return;
  }

  if (pin == adminPass) {
    failCount = 0;
    showMessage("ADMIN OK", "");
    delay(600);
    runAdminMenu();
    return;
  }

  if (pin == userPass) {
    unlockDoor();
    return;
  }

  registerFailedAttempt("WRONG PIN");
  mode = MODE_IDLE;
  if (!isLockedOut()) {
    showMessage("LOCKED", "PIN/Finger");
  }
}

void handleKeypad() {
  char k = keypad.getKey();
  if (!k) return;

  wakeScreen();

  // When unlocked, local user only needs a lock action.
  if (doorUnlocked) {
    if (k == 'D') {
      lockDoor();
    } else {
      showMessage("UNLOCKED", "D: Lock");
    }
    return;
  }

  // When locked, typing any digit starts PIN authentication.
  if (isDigit(k)) {
    verifyPinFromKeypad(k);
    return;
  }

  if (k == 'D') {
    lockDoor();
  }
}

void handleFingerprint() {
  if (doorUnlocked) return;
  if (mode == MODE_ADMIN) return;
  if (isLockedOut()) return;

  int result = finger.getImage();

  if (result == FINGERPRINT_NOFINGER) {
    return;
  }

  if (result != FINGERPRINT_OK) {
    return;
  }

  mode = MODE_AUTH;
  showMessage("CHECKING", "finger...");

  if (finger.image2Tz() == FINGERPRINT_OK && finger.fingerSearch() == FINGERPRINT_OK) {
    Serial.print("Fingerprint matched. ID: ");
    Serial.println(finger.fingerID);
    unlockDoor();
  } else {
    registerFailedAttempt("NO MATCH");
    waitForFingerRemoved(2000);
    mode = MODE_IDLE;
    if (!isLockedOut()) {
      showMessage("LOCKED", "PIN/Finger");
    }
  }
}

/*************** PROXIMITY + SCREEN ***************/
void handleProximityWake() {
  if (doorUnlocked) return;
  if (mode == MODE_ADMIN) return;
  if (mode == MODE_AUTH) return;      // already awake, no need to re-trigger
  if (isLockedOut()) return;          // don't overwrite lockout screen

  if (millis() - lastProximityCheck < PROXIMITY_INTERVAL) {
    return;
  }

  lastProximityCheck = millis();

  unsigned int distance = sonar.ping_cm();
  if (distance > 0 && distance < WAKE_DISTANCE_CM) {
    mode = MODE_AUTH;
    showMessage("Enter PIN", "or Finger");
  }
}

void handleScreenTimeout() {
  if (!lcdAwake) return;

  if (millis() - lastScreenWake > SCREEN_TIMEOUT) {
    sleepScreen();

    if (mode == MODE_AUTH && !doorUnlocked) {
      mode = MODE_IDLE;
    }
  }
}

/*************** BLYNK HANDLERS ***************/
BLYNK_WRITE(VPIN_LOCK_CONTROL) {
  int value = param.asInt();

  if (value == 1) {
    unlockDoor();
  } else {
    lockDoor();
  }
}

BLYNK_CONNECTED() {
  syncBlynkDoorState();
}

/*************** SETUP + LOOP ***************/
void setup() {
  Serial.begin(115200);

  EEPROM.begin(EEPROM_SIZE);
  loadPasswords();

  // LCD init (library handles Wire.begin internally)
  lcd.init();
  lcd.backlight();
  lcdAwake = true;

  showMessage("Smart Lock", "Starting...");

  // Servo init — attach draws current, delay to stabilize 5V rail
  servo.setPeriodHertz(50);
  servo.attach(SERVO_PIN, 500, 2400);
  servo.write(LOCK_ANGLE);
  delay(300);

  fpSerial.begin(57600, SERIAL_8N1, FP_RX, FP_TX);
  finger.begin(57600);

  if (!finger.verifyPassword()) {
    showMessage("FP SENSOR", "not found");
    delay(1500);
  }

  WiFi.begin(ssid, pass);
  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < WIFI_CONNECT_TIMEOUT) {
    delay(300);
  }

  Blynk.config(auth);
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.connect(2000);
  }

  lockDoor();
}

void loop() {
  maintainNetwork();

  if (handleLockout()) {
    return;
  }

  handleScreenTimeout();
  handleProximityWake();
  handleKeypad();
  handleFingerprint();
}
