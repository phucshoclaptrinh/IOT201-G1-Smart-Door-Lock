# Tính Năng 1: 🔌 Khởi Động Hệ Thống — `setup()`

## Tổng quan

Hàm `setup()` chạy **1 lần duy nhất** khi cắm điện hoặc nhấn nút reset. Nó khởi tạo tất cả linh kiện theo thứ tự an toàn, đọc mật khẩu đã lưu, kết nối mạng, và đặt cửa về trạng thái KHÓA.

**Dòng code:** 749–788

---

## Giải thích từng bước

### Bước 1: Mở cổng debug (dòng 750)

```cpp
Serial.begin(115200);
```

Bật cổng Serial ở tốc độ 115200 baud. Đây là "cửa sổ chat" giữa ESP32 và máy tính. Khi cắm USB, mở Serial Monitor trong Arduino IDE sẽ thấy các dòng log như `"Fingerprint matched. ID: 3"`. Chỉ dùng để debug, không ảnh hưởng hoạt động thực tế.

---

### Bước 2: Đọc mật khẩu đã lưu (dòng 752–753)

```cpp
EEPROM.begin(EEPROM_SIZE);   // EEPROM_SIZE = 32 byte
loadPasswords();
```

**EEPROM** = bộ nhớ nhỏ bên trong ESP32, không mất dữ liệu khi tắt điện (khác RAM). Giống như cuốn sổ tay ghi mật khẩu.

- `EEPROM.begin(32)` → "Mở cuốn sổ ra, chuẩn bị 32 ô nhớ"
- `loadPasswords()` → "Đọc mật khẩu từ sổ"

Bên trong `loadPasswords()`:
- Kiểm tra ô nhớ thứ 8 có ghi `0xAA` không (đây là dấu hiệu cho biết đã từng lưu mật khẩu)
- **Có `0xAA`** → đọc user PIN từ ô 0–3, admin PIN từ ô 4–7
- **Không có** → lần đầu dùng → ghi mặc định `1234` (user) và `6868` (admin)

---

### Bước 3: Bật màn hình LCD (dòng 755–760)

```cpp
lcd.init();           // Khởi tạo LCD qua giao tiếp I2C
lcd.backlight();      // Bật đèn nền
lcdAwake = true;      // Ghi nhớ: "màn hình đang sáng"

showMessage("Smart Lock", "Starting...");
```

- `lcd.init()` → "Bật TV lên". Thư viện tự kết nối qua chân SDA (GPIO21) và SCL (GPIO22)
- `lcd.backlight()` → "Bật đèn nền cho sáng"
- `lcdAwake = true` → Biến này để sau này hệ thống biết LCD đang sáng hay tắt
- `showMessage(...)` → Hiện trên LCD:
  ```
  ┌────────────────────┐
  │ Smart Lock         │
  │ Starting...        │
  │                    │
  │                    │
  └────────────────────┘
  ```

---

### Bước 4: Gắn servo vào vị trí KHÓA (dòng 762–766)

```cpp
servo.setPeriodHertz(50);              // Tần số PWM = 50Hz (chuẩn servo)
servo.attach(SERVO_PIN, 500, 2400);    // Gắn servo vào GPIO18
servo.write(LOCK_ANGLE);              // LOCK_ANGLE = 90° → xoay tới vị trí khóa
delay(300);                            // Chờ 300ms cho nguồn ổn định
```

Servo SG90 là motor nhỏ xoay đến góc bạn chỉ định:

- `setPeriodHertz(50)` → Servo cần tín hiệu 50 lần/giây (chuẩn quốc tế)
- `attach(18, 500, 2400)` → "Nối dây điều khiển vào chân GPIO18". Số 500 và 2400 là phạm vi xung (microsecond), giúp servo xoay chính xác hơn
- `write(90)` → "Xoay tới 90°" = vị trí KHÓA
- `delay(300)` → **Rất quan trọng!** Khi servo xoay, nó kéo dòng điện lớn (300–700mA). Chờ 300ms để nguồn 5V ổn định lại, tránh LCD bị chớp

---

### Bước 5: Khởi động cảm biến vân tay (dòng 768–774)

```cpp
fpSerial.begin(57600, SERIAL_8N1, FP_RX, FP_TX);
finger.begin(57600);

if (!finger.verifyPassword()) {
    showMessage("FP SENSOR", "not found");
    delay(1500);
}
```

Cảm biến AS608 giao tiếp qua UART (truyền dữ liệu nối tiếp):

- `fpSerial.begin(57600, SERIAL_8N1, 16, 17)` → "Mở kênh liên lạc" ở tốc độ 57600 baud, dùng chân GPIO16 (nhận) và GPIO17 (gửi)
  - `SERIAL_8N1` = 8 bit dữ liệu, không parity, 1 stop bit (cấu hình chuẩn)
- `finger.begin(57600)` → Thư viện Adafruit cũng set tốc độ 57600 để "nói chung ngôn ngữ" với sensor
- `finger.verifyPassword()` → "Gửi mật khẩu mặc định đến sensor, hỏi: Mày có đó không?"
  - **true** → sensor phản hồi, OK
  - **false** → sensor không phản hồi → hiện "FP SENSOR not found", chờ 1.5s rồi **vẫn chạy tiếp** (không dừng hẳn)

---

### Bước 6: Kết nối WiFi + Blynk (dòng 776–785)

```cpp
WiFi.begin(ssid, pass);                    // Bắt đầu kết nối WiFi
unsigned long wifiStart = millis();        // Ghi nhận thời điểm bắt đầu
while (WiFi.status() != WL_CONNECTED      // Lặp cho đến khi kết nối được
       && millis() - wifiStart < WIFI_CONNECT_TIMEOUT) {  // HOẶC quá 10 giây
    delay(300);                            // Chờ 300ms mỗi lần kiểm tra
}

Blynk.config(auth);                        // Cấu hình Blynk token
if (WiFi.status() == WL_CONNECTED) {       // Nếu WiFi đã kết nối
    Blynk.connect(2000);                   // Thử kết nối Blynk, timeout 2s
}
```

- `WiFi.begin(...)` → "Kết nối tới WiFi"
- Vòng `while` → Chờ tối đa 10 giây. Nếu quá 10s mà chưa được → bỏ qua, chạy tiếp. Hệ thống vẫn hoạt động OFFLINE (mở/khóa bằng PIN, vân tay), chỉ mất tính năng Blynk
- `Blynk.config(auth)` → "Đăng ký token xác thực với server Blynk"
- `Blynk.connect(2000)` → "Kết nối server Blynk, chờ tối đa 2s". Chỉ gọi nếu WiFi đã sẵn sàng

---

### Bước 7: Khóa cửa chính thức (dòng 787)

```cpp
lockDoor();
```

Gọi `lockDoor()` → `setDoorState(false)`:

- `doorUnlocked = false` → ghi nhớ "cửa đang khóa"
- `servo.write(90)` → đảm bảo servo ở vị trí khóa
- `mode = MODE_IDLE` → trạng thái: "không làm gì, chờ lệnh"
- Hiện LCD: `"LOCKED"` / `"PIN/Finger"`
- `syncBlynkDoorState()` → gửi trạng thái lên app Blynk

```
┌────────────────────┐
│ LOCKED             │
│ PIN/Finger         │
│                    │
│                    │
└────────────────────┘
```

---

## Tóm tắt thứ tự

1. Serial (debug)
2. EEPROM → đọc mật khẩu
3. LCD → bật màn hình
4. Servo → xoay về vị trí khóa + chờ nguồn ổn định
5. Fingerprint → kiểm tra sensor
6. WiFi + Blynk → kết nối mạng (không blocking)
7. lockDoor() → trạng thái ban đầu = KHÓA
