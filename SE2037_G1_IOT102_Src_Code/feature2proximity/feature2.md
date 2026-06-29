# Tính Năng 2: 👁️ Phát Hiện Người Đến Gần — `handleProximityWake()`

## Tổng quan

Cảm biến siêu âm HC-SR04 hoạt động như **con mắt canh cửa**. Khi không ai đứng trước, màn hình tắt tiết kiệm điện. Khi có người lại gần (< 50cm) → bật màn hình, mời nhập PIN hoặc quét vân tay.

**Dòng code:** 702–719

---

## Giải thích từng dòng

### Khối kiểm tra điều kiện (dòng 703–706)

```cpp
if (doorUnlocked) return;
```

Cửa đang mở rồi → không cần kiểm tra người đến gần nữa. Giống như: bạn đã vào nhà rồi, sao phải mời nữa?

```cpp
if (mode == MODE_ADMIN) return;
```

Admin đang thao tác trong menu (thêm vân tay, đổi pass...) → đừng chen ngang. Nếu không có dòng này, giữa lúc admin đang thêm vân tay, cảm biến phát hiện người → ghi đè màn hình admin → mất hết thao tác.

```cpp
if (mode == MODE_AUTH) return;
```

User đã thấy "Enter PIN" rồi (do bấm phím hoặc do cảm biến trước đó) → đừng hiển thị lại lần nữa. **Đây là bug đã sửa** — trước đó không có dòng này, khiến LCD nhấp nháy liên tục giữa 2 trạng thái.

```cpp
if (isLockedOut()) return;
```

Đang bị khóa do sai PIN 3 lần → màn hình đang đếm ngược. Nếu cảm biến vẫn chạy → nó sẽ ghi đè "Enter PIN" lên đếm ngược → người dùng tưởng được nhập lại. **Cũng là bug đã sửa.**

---

### Kiểm soát tần suất (dòng 708–712)

```cpp
if (millis() - lastProximityCheck < PROXIMITY_INTERVAL) {
    return;
}
```

`millis()` trả về số millisecond kể từ khi bật ESP32. `PROXIMITY_INTERVAL = 300` (300ms).

Ý nghĩa: "Nếu lần kiểm tra gần nhất cách đây **chưa đến 300ms** → bỏ qua."

**Tại sao cần?** Vì `loop()` chạy **hàng ngàn lần/giây**. Nếu mỗi lần loop đều bắn sóng siêu âm → lãng phí CPU, và sóng có thể chồng lấn nhau cho kết quả sai. 300ms = khoảng **3.3 lần/giây** là đủ nhạy.

---

### Ghi nhận thời điểm (dòng 714)

```cpp
lastProximityCheck = millis();
```

Cập nhật "lần kiểm tra gần nhất" = thời điểm hiện tại. Để lần loop sau so sánh và biết đã đủ 300ms chưa.

---

### Đo khoảng cách (dòng 716)

```cpp
unsigned int distance = sonar.ping_cm();
```

Đây là bước **vật lý thực sự**:

1. ESP32 gửi 1 xung ngắn ra chân TRIG (GPIO23)
2. Cảm biến bắn sóng siêu âm ra phía trước
3. Sóng chạm vật cản → dội lại
4. Cảm biến nhận sóng dội, gửi tín hiệu qua chân ECHO (GPIO34)
5. Thư viện `NewPing` đo thời gian sóng đi-về → tính ra khoảng cách (cm)

Nếu không có gì cản (hoặc quá xa > 200cm) → trả về `0`.

---

### Kiểm tra và phản ứng (dòng 717–719)

```cpp
if (distance > 0 && distance < WAKE_DISTANCE_CM) {
    mode = MODE_AUTH;
    showMessage("Enter PIN", "or Finger");
}
```

**2 điều kiện:**
- `distance > 0` → có đo được gì đó (không phải lỗi/không có vật)
- `distance < 50` → vật ở gần hơn 50cm (WAKE_DISTANCE_CM = 50)

**Cả 2 đúng** → có người đứng trước cửa:
- `mode = MODE_AUTH` → chuyển sang chế độ "đang xác thực"
- `showMessage(...)` → bật LCD, hiện:
  ```
  ┌────────────────────┐
  │ Enter PIN          │
  │ or Finger          │
  │                    │
  │                    │
  └────────────────────┘
  ```

---

## Hàm này được gọi ở đâu?

Trong `loop()` (dòng 798):

```
loop() chạy lặp vô hạn:
  1. maintainNetwork()       ← giữ WiFi
  2. handleLockout()          ← lockout thì return luôn
  3. handleScreenTimeout()    ← tắt màn hình nếu lâu
  4. handleProximityWake()    ← 👈 ĐÂY
  5. handleKeypad()           ← xử lý phím
  6. handleFingerprint()      ← xử lý vân tay
```

Mỗi vòng loop, hàm này **chỉ chạy thật sự 3.3 lần/giây** (nhờ PROXIMITY_INTERVAL), phần còn lại return sớm.
