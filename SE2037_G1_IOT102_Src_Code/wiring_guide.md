# 🔌 Hướng Dẫn Nối Dây — Smart Door Lock

Cấu hình chân theo code `SE2037_G1_IOT102_Src_Code.ino` (đã sửa).

---

## 1. LCD I2C 20×4 (Addr: 0x27)

| LCD I2C | ESP32          |
|---------|----------------|
| VCC     | 5V / VIN       |
| GND     | GND            |
| SDA     | GPIO21         |
| SCL     | GPIO22         |

---

## 2. Keypad 4×4

| Keypad Pin | Chức năng | ESP32  |
|------------|-----------|--------|
| Pin 1      | Row 1     | GPIO27 |
| Pin 2      | Row 2     | GPIO14 |
| Pin 3      | Row 3     | GPIO13 |
| Pin 4      | Row 4     | GPIO19 |
| Pin 5      | Col 1     | GPIO32 |
| Pin 6      | Col 2     | GPIO33 |
| Pin 7      | Col 3     | GPIO25 |
| Pin 8      | Col 4     | GPIO26 |

> [!NOTE]
> Keypad có 8 chân, đánh số từ trái qua phải khi nhìn mặt trước. 4 chân đầu là Row, 4 chân sau là Col.

---

## 3. Servo SG90

| Servo SG90  | ESP32      |
|-------------|------------|
| VCC (đỏ)    | 5V / VIN   |
| GND (nâu)   | GND        |
| Signal (cam) | GPIO18    |

> [!WARNING]
> **Servo SG90 kéo dòng lớn (300–700mA) khi xoay.** Nếu LCD nhấp nháy hoặc tắt khi servo hoạt động → nên cấp nguồn ngoài 5V riêng cho servo (chung GND với ESP32).

---

## 4. Cảm Biến Vân Tay AS608 (UART)

| AS608      | ESP32          |
|------------|----------------|
| VCC (đỏ)   | 3.3V           |
| GND (đen)  | GND            |
| TX (xanh)  | GPIO16 (RX2)   |
| RX (vàng)  | GPIO17 (TX2)   |

> [!IMPORTANT]
> **TX của AS608 → RX của ESP32** và ngược lại (nối chéo). Một số module AS608 chạy 5V, kiểm tra datasheet module cụ thể.

---

## 5. Cảm Biến Siêu Âm HY-SRF05 / HC-SR04

| Ultrasonic | ESP32          |
|------------|----------------|
| VCC        | 5V / VIN       |
| GND        | GND            |
| TRIG       | GPIO23         |
| ECHO       | GPIO34         |

> [!NOTE]
> GPIO34 là chân input-only trên ESP32, phù hợp cho ECHO (chỉ cần đọc tín hiệu). Nếu module là HY-SRF05, chân OUT không cần nối.

---

## Tổng Hợp Chân ESP32 Đã Sử Dụng

| GPIO | Chức năng         | Loại    |
|------|-------------------|---------|
| 13   | Keypad Row 3      | Output  |
| 14   | Keypad Row 2      | Output  |
| 16   | AS608 RX2         | UART RX |
| 17   | AS608 TX2         | UART TX |
| 18   | Servo Signal      | PWM     |
| 19   | Keypad Row 4      | Output  |
| 21   | LCD SDA           | I2C     |
| 22   | LCD SCL           | I2C     |
| 23   | Ultrasonic TRIG   | Output  |
| 25   | Keypad Col 3      | Output  |
| 26   | Keypad Col 4      | Output  |
| 27   | Keypad Row 1      | Output  |
| 32   | Keypad Col 1      | Output  |
| 33   | Keypad Col 2      | Output  |
| 34   | Ultrasonic ECHO   | Input   |

> [!TIP]
> Cấu hình này **tránh hoàn toàn** các strapping pin gây lỗi boot (GPIO0, GPIO2, GPIO4, GPIO12, GPIO15), an toàn hơn code nhóm trước.
