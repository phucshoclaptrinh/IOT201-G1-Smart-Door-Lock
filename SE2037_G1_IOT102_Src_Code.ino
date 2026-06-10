// #define BLYNK_TEMPLATE_ID "TMPL65EZl-7rJ"
// #define BLYNK_TEMPLATE_NAME "SmartLock"
// #define BLYNK_AUTH_TOKEN "3ifQn7Q_Ir0ycxsxX04xm5aVn5qjXVYK"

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
char ssid[] = "TuanAnh";
char pass[] = "123567890";
// char ssid[] = "S903-0717";
// char pass[] = "88888888";

#define TRIG_PIN 4
#define ECHO_PIN 2
#define MAX_DIST 200
#define SERVO_PIN 18
#define FP_RX 16
#define FP_TX 17

const byte ROWS = 4, COLS = 4;
char keys[ROWS][COLS] = {
  { '1', '2', '3', 'A' },
  { '4', '5', '6', 'B' },
  { '7', '8', '9', 'C' },
  { '*', '0', '#', 'D' }
};

byte rowPins[ROWS] = { 27, 14, 12, 13 };
byte colPins[COLS] = { 32, 33, 25, 26 };

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);
LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo servo;
HardwareSerial fpSerial(2);
Adafruit_Fingerprint finger(&fpSerial);
NewPing sonar(TRIG_PIN, ECHO_PIN, MAX_DIST);

enum Mode {
  MODE_IDLE,
  MODE_USER,
  MODE_ADMIN
};

Mode mode = MODE_IDLE;

String userPass, adminPass;
int failCount = 0;

unsigned long lockoutEnd = 0;
unsigned long wakeTime = 0;
unsigned long lastWifiRetry = 0;  // Theo dõi lần retry cuối

const unsigned long WAKE_DURATION = 10000;         // 10 giây
const unsigned long LOCKOUT_TIME = 15000;          // khóa tạm 15 giây
const unsigned long WIFI_CONNECT_TIMEOUT = 10000;  // 10 giây chờ WiFi lúc setup
const unsigned long WIFI_RETRY_INTERVAL = 15000;   // 15 giây thử reconnect 1 lần

bool lcdAwake = false;

void lcdPrint(uint8_t row, const String &msg) {
  String t = msg;
  t.toUpperCase();

  lcd.setCursor(0, row);
  for (int i = 0; i < 16; i++) lcd.print(' ');

  int len = t.length();
  int col = max(0, (16 - len) / 2);
  lcd.setCursor(col, row);

  if (len > 16) {
    lcd.print(t.substring(0, 16));
  } else {
    lcd.print(t);
  }
}

void lcdClearPrint(uint8_t row, const String &msg) {
  lcd.clear();
  lcdPrint(row, msg);
}

void lcdClearRow(uint8_t row) {
  lcd.setCursor(0, row);
  for (int i = 0; i < 16; i++) lcd.print(' ');
}

void wakeScreen() {
  lcd.backlight();
  lcdAwake = true;
  wakeTime = millis();
}

void sleepScreen() {
  lcd.noBacklight();
  lcdAwake = false;
}

void saveEEPROM() {
  for (int i = 0; i < 4; i++) EEPROM.write(i, userPass[i]);
  for (int i = 0; i < 4; i++) EEPROM.write(4 + i, adminPass[i]);
  EEPROM.write(8, 0xAA);
  EEPROM.commit();
}

void loadEEPROM() {
  if (EEPROM.read(8) != 0xAA) {
    userPass = "1234";
    adminPass = "6868";
    saveEEPROM();
  } else {
    char buf[5];

    for (int i = 0; i < 4; i++) buf[i] = EEPROM.read(i);
    buf[4] = '\0';
    userPass = String(buf);

    for (int i = 0; i < 4; i++) buf[i] = EEPROM.read(4 + i);
    buf[4] = '\0';
    adminPass = String(buf);
  }
}

void lockDoor() {
  servo.write(90);
  wakeScreen();
  lcdClearPrint(0, "LOCKED");
}

void resetToIdle() {
  mode = MODE_IDLE;
  lockDoor();
  lcdClearRow(1);
}

void unlockDoor() {
  servo.write(0);
  wakeScreen();
  lcdClearPrint(0, "UNLOCKED");
  delay(700);

  for (int i = 5; i > 0; i--) {
    lcd.clear();
    lcdPrint(0, "UNLOCKED");
    lcdPrint(1, "CLOSING " + String(i));
    delay(1000);
    // Blynk.run();
    if (WiFi.status() == WL_CONNECTED) Blynk.run();
  }

  // resetToIdle();
  // Blynk.virtualWrite(V0, 0);
  resetToIdle();
  if (WiFi.status() == WL_CONNECTED) Blynk.virtualWrite(V0, 0);
}


int getNextID() {
  for (int i = 1; i < 127; i++) {
    if (finger.loadModel(i) != FINGERPRINT_OK) {
      return i;
    }
  }
  return -1;
}

void addFingerprint() {
  int id = getNextID();

  if (id < 0) {
    wakeScreen();
    lcdClearPrint(0, "FULL DB");
    delay(2000);
    resetToIdle();
    return;
  }

  wakeScreen();
  lcdClearPrint(0, "ID=" + String(id));
  delay(1000);

  lcdClearPrint(0, "PLACE FINGER");

  while (finger.getImage() != FINGERPRINT_OK) {
    // Blynk.run();
    if (WiFi.status() == WL_CONNECTED) Blynk.run();
  }

  if (finger.image2Tz(1) != FINGERPRINT_OK) {
    lcdClearPrint(0, "IMG ERROR");
    delay(1500);
    resetToIdle();
    return;
  }

  lcdClearPrint(0, "REMOVE FINGER");
  delay(2000);

  while (finger.getImage() != FINGERPRINT_NOFINGER) {
    // Blynk.run();
    if (WiFi.status() == WL_CONNECTED) Blynk.run();
  }

  lcdClearPrint(0, "PLACE AGAIN");

  while (finger.getImage() != FINGERPRINT_OK) {
    // Blynk.run();
    if (WiFi.status() == WL_CONNECTED) Blynk.run();
  }

  if (finger.image2Tz(2) != FINGERPRINT_OK) {
    lcdClearPrint(0, "IMG ERROR");
    delay(1500);
    resetToIdle();
    return;
  }

  if (finger.createModel() == FINGERPRINT_OK) {
    if (finger.storeModel(id) == FINGERPRINT_OK) {
      lcdClearPrint(0, "ADDED ID=" + String(id));
    } else {
      lcdClearPrint(0, "SAVE ERROR");
    }
  } else {
    lcdClearPrint(0, "NO MATCH");
  }

  delay(2000);
  resetToIdle();
}

void deleteFingerprint() {
  wakeScreen();
  lcdClearPrint(0, "ENTER ID:");
  String sid = "";
  lcdClearRow(1);

  while (true) {
    // Blynk.run();
    if (WiFi.status() == WL_CONNECTED) Blynk.run();
    char k = keypad.getKey();
    if (!k) continue;

    wakeScreen();

    if (k == '#') break;

    if (k == '*') {
      sid = "";
      lcdClearRow(1);
      continue;
    }

    if (isDigit(k) && sid.length() < 3) {
      sid += k;
      lcdPrint(1, sid);
    }
  }

  if (sid.length() == 0) {
    lcdClearPrint(0, "NO ID");
    delay(1000);
    resetToIdle();
    return;
  }

  if (finger.deleteModel(sid.toInt()) == FINGERPRINT_OK) {
    lcdClearPrint(0, "DELETED " + sid);
  } else {
    lcdClearPrint(0, "DELETE FAIL");
  }

  delay(1500);
  resetToIdle();
}

String inputPINWithMasking(char firstKey = 0) {
  String pin = "";
  lcdClearRow(1);

  if (firstKey && isDigit(firstKey)) {
    pin += firstKey;
    lcdPrint(1, "*");
  }

  while (true) {
    // Blynk.run();
    if (WiFi.status() == WL_CONNECTED) Blynk.run();
    char k = keypad.getKey();
    if (!k) continue;

    wakeScreen();

    if (k == '#') {
      return pin;
    }

    if (k == '*') {
      pin = "";
      lcdClearRow(1);
      continue;
    }

    if (isDigit(k) && pin.length() < 8) {
      pin += k;

      String mask = "";
      for (int i = 0; i < pin.length(); i++) mask += '*';

      lcdPrint(1, mask);
      delay(150);
    }
  }
}

void changeUserPass() {
  wakeScreen();
  lcdClearPrint(0, "OLD PASS:");
  if (inputPINWithMasking() != userPass) {
    lcdClearPrint(0, "WRONG OLD");
    delay(1200);
    resetToIdle();
    return;
  }

  lcdClearPrint(0, "NEW PASS:");
  String n = inputPINWithMasking();

  if (n.length() == 0) {
    lcdClearPrint(0, "INVALID");
    delay(1200);
    resetToIdle();
    return;
  }

  lcdClearPrint(0, "CONFIRM:");
  if (inputPINWithMasking() == n) {
    userPass = n;
    saveEEPROM();
    lcdClearPrint(0, "UPDATED");
  } else {
    lcdClearPrint(0, "MISMATCH");
  }

  delay(1200);
  resetToIdle();
}

void changeAdminPass() {
  wakeScreen();
  lcdClearPrint(0, "OLD ADM:");
  if (inputPINWithMasking() != adminPass) {
    lcdClearPrint(0, "WRONG OLD");
    delay(1200);
    resetToIdle();
    return;
  }

  lcdClearPrint(0, "NEW ADM:");
  String n = inputPINWithMasking();

  if (n.length() == 0) {
    lcdClearPrint(0, "INVALID");
    delay(1200);
    resetToIdle();
    return;
  }

  adminPass = n;
  saveEEPROM();
  lcdClearPrint(0, "ADM OK");
  delay(1200);
  resetToIdle();
}

void showPasswordMenu() {
  wakeScreen();
  lcd.clear();
  lcdPrint(0, "1:ADM 2:USR");
  lcdPrint(1, "3:BACK");

  while (true) {
    // Blynk.run();
    if (WiFi.status() == WL_CONNECTED) Blynk.run();
    char k = keypad.getKey();
    if (!k) continue;

    wakeScreen();

    if (k == '1') {
      changeAdminPass();
      break;
    }
    if (k == '2') {
      changeUserPass();
      break;
    }
    if (k == '3') {
      resetToIdle();
      break;
    }
  }
}

void showAdminMenu() {
  wakeScreen();
  lcd.clear();
  lcdPrint(0, "1:ADD 2:DEL");
  lcdPrint(1, "3:PASS 4:EXT");

  while (true) {
    // Blynk.run();
    if (WiFi.status() == WL_CONNECTED) Blynk.run();
    char k = keypad.getKey();
    if (!k) continue;

    wakeScreen();

    if (k == '1') {
      addFingerprint();
      break;
    }
    if (k == '2') {
      deleteFingerprint();
      break;
    }
    if (k == '3') {
      showPasswordMenu();
      break;
    }
    if (k == '4') {
      resetToIdle();
      break;
    }
  }
}

void failAttempt() {
  failCount++;
  wakeScreen();
  lcdClearPrint(0, "WRONG " + String(failCount));

  if (failCount >= 3) {
    lockoutEnd = millis() + LOCKOUT_TIME;
    failCount = 0;
  }

  delay(1000);
}

BLYNK_WRITE(V0) {
  wakeScreen();

  if (param.asInt() == 1) {
    unlockDoor();
  } else {
    lockDoor();
  }
}

void handleInput() {
  if (mode != MODE_USER) return;

  char k = keypad.getKey();
  if (!k) return;

  wakeScreen();

  if (!isDigit(k)) return;

  String pin = inputPINWithMasking(k);

  if (pin == adminPass) {
    failCount = 0;
    mode = MODE_ADMIN;
    showAdminMenu();
  } else if (pin == userPass) {
    failCount = 0;
    unlockDoor();
  } else if (pin.length() > 0) {
    failAttempt();
    lcdClearPrint(0, "ENTER PIN");
  }
}

void setup() {
  Serial.begin(115200);

  EEPROM.begin(32);
  loadEEPROM();

  lcd.init();
  lcd.backlight();
  lcdAwake = true;

  servo.attach(SERVO_PIN);
  servo.write(90);

  fpSerial.begin(57600, SERIAL_8N1, FP_RX, FP_TX);
  finger.begin(57600);

  if (!finger.verifyPassword()) {
    lcdClearPrint(0, "FP ERROR");
    delay(1500);
  }

  // Blynk.begin(auth, ssid, pass);

  WiFi.begin(ssid, pass);
  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < WIFI_CONNECT_TIMEOUT) {
    delay(500);  // Chờ tối đa 10 giây
  }
  // Dù có kết nối hay không, chạy tiếp
  Blynk.config(auth);
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.connect(3000);  // Timeout 3 giây, không blocking lâu
  }

  lockDoor();
}

void loop() {
  // Blynk.run();
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastWifiRetry > WIFI_RETRY_INTERVAL) {
      WiFi.reconnect();
      lastWifiRetry = millis();
    }
  } else {
    Blynk.run();
  }

  if (millis() < lockoutEnd) {
    wakeScreen();
    lcd.clear();
    lcdPrint(0, "SYSTEM LOCKED");
    // lcdPrint(1, String((lockoutEnd - millis()) / 1000) + "S");
    long secLeft = max(0L, (long)((lockoutEnd - millis()) / 1000));  // ← SỬA
    lcdPrint(1, String(secLeft) + "S");
    delay(300);
    return;
  }

  if (mode == MODE_IDLE) {
    unsigned int d = sonar.ping_cm();
    if (d > 0 && d < 50) {
      mode = MODE_USER;
      wakeScreen();
      lcdClearPrint(0, "ENTER PIN");
    }
  }

  if (lcdAwake && (millis() - wakeTime > WAKE_DURATION)) {
    sleepScreen();
    if (mode == MODE_USER) {
      resetToIdle();
    }
  }

  if (mode == MODE_USER) {
    int p = finger.getImage();

    if (p == FINGERPRINT_OK) {
      Serial.println("Da tim thay ngon tay!");

      if (finger.image2Tz() == FINGERPRINT_OK) {
        if (finger.fingerSearch() == FINGERPRINT_OK) {
          Serial.print("Khop van tay! ID: ");
          failCount = 0;
          Serial.println(finger.fingerID);
          unlockDoor();
        } else {
          Serial.println("Van tay khong khop trong he thong.");
          wakeScreen();
          lcdClearPrint(0, "UNKNOWN FINGER");
          // delay(1000);
          delay(1000);
          failAttempt();
          delay(1000);
          lcdClearPrint(0, "ENTER PIN");
        }
      }
    } else if (p != FINGERPRINT_NOFINGER) {
      Serial.println("Loi cam bien van tay!");
    }
  }

  handleInput();
}