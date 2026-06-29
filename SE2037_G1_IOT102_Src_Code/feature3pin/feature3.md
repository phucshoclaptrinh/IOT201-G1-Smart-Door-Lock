# Tính Năng 3: 🔢 Nhập PIN Mở Cửa

## Tổng quan

Khi cửa đang khóa, user bấm số trên keypad → hệ thống đọc 4 số → so sánh với mật khẩu đã lưu → đúng user PIN thì mở cửa, đúng admin PIN thì vào menu admin, sai thì đếm lần sai.

Tính năng này trải qua **3 hàm nối tiếp**: `handleKeypad()` → `verifyPinFromKeypad()` → `readPin()`

**Dòng code:** 642–667 (handleKeypad), 612–640 (verifyPinFromKeypad), 335–382 (readPin)

---

## Hàm 1: `handleKeypad()` — Phát hiện phím bấm (dòng 642–667)

```cpp
void handleKeypad() {
  char k = keypad.getKey();
  if (!k) return;
  wakeScreen();
```

- `keypad.getKey()` → hỏi keypad: "Có phím nào bị nhấn không?". Trả về ký tự (`'1'`, `'A'`, `'D'`...) hoặc `0` nếu không có.
- `if (!k) return` → không có phím → thoát ngay, quay về loop.
- `wakeScreen()` → có phím → bật màn hình (nếu đang tắt).

```cpp
  if (doorUnlocked) {
    if (k == 'D') {
      lockDoor();
    } else {
      showMessage("UNLOCKED", "D: Lock");
    }
    return;
  }
```

Nếu cửa đang **mở**: chỉ quan tâm phím D (khóa cửa). Phím khác → nhắc "bấm D để khóa". Sau đó `return` luôn, không xử lý gì thêm.

```cpp
  if (isDigit(k)) {
    verifyPinFromKeypad(k);
    return;
  }

  if (k == 'D') {
    lockDoor();
  }
}
```

Cửa đang **khóa**:
- Bấm số (0–9) → gọi `verifyPinFromKeypad(k)`, truyền số đầu tiên làm tham số. **Số đầu tiên không bị mất.**
- Bấm D → khóa lại (thừa nhưng không hại).
- Bấm A, B, C, #, * → không khớp điều kiện nào → bỏ qua.

---

## Hàm 2: `verifyPinFromKeypad()` — So sánh PIN (dòng 612–640)

```cpp
void verifyPinFromKeypad(char firstKey) {
  if (isLockedOut()) return;

  mode = MODE_AUTH;
  String pin = readPin("PIN:", firstKey);
```

- `isLockedOut()` → đang bị khóa do sai 3 lần → không cho nhập.
- `mode = MODE_AUTH` → chuyển sang chế độ "đang xác thực" (ngăn proximity sensor chen ngang).
- `readPin("PIN:", firstKey)` → gọi hàm đọc PIN, truyền số đầu tiên. Hàm này **chờ** user nhập đủ 4 số rồi mới trả về.

```cpp
  if (pin.length() == 0) {
    mode = MODE_IDLE;
    showMessage("LOCKED", "PIN/Finger");
    return;
  }
```

`pin` rỗng = user đã hủy (bấm D) hoặc hết giờ (15 giây). Quay về trạng thái IDLE.

```cpp
  if (pin == adminPass) {
    failCount = 0;
    showMessage("ADMIN OK", "");
    delay(600);
    runAdminMenu();
    return;
  }
```

So sánh với admin PIN (mặc định `6868`). Đúng → reset bộ đếm sai, hiện "ADMIN OK", chờ 600ms, rồi vào menu admin. **Kiểm tra admin TRƯỚC user** — nếu 2 mật khẩu trùng nhau thì luôn vào admin.

```cpp
  if (pin == userPass) {
    unlockDoor();
    return;
  }
```

So sánh với user PIN (mặc định `1234`). Đúng → mở cửa.

```cpp
  registerFailedAttempt("WRONG PIN");
  mode = MODE_IDLE;
  if (!isLockedOut()) {
    showMessage("LOCKED", "PIN/Finger");
  }
}
```

Không khớp cả 2 → sai PIN:
- `registerFailedAttempt()` → tăng `failCount`, nếu đủ 3 lần → kích hoạt lockout.
- Quay về IDLE. Nếu chưa lockout → hiện lại "LOCKED".

---

## Hàm 3: `readPin()` — Đọc từng số, hiện dấu * (dòng 335–382)

Đây là hàm **blocking** — giữ chương trình ở đây cho đến khi đủ 4 số, hủy, hoặc timeout.

```cpp
String readPin(const String &prompt, char firstKey = 0) {
  String pin = "";
  showMessage(prompt, "");
```

Tạo chuỗi PIN rỗng, hiện prompt ("PIN:") trên LCD dòng 1, dòng 2 trống.

```cpp
  if (firstKey && isDigit(firstKey)) {
    pin += firstKey;
    lcdLine(1, stars(pin.length()));
  }
```

Nếu có số đầu tiên (từ `handleKeypad`) → thêm vào chuỗi, hiện `*` trên LCD.

```cpp
  unsigned long lastInput = millis();

  while (millis() - lastInput < INPUT_TIMEOUT) {
    maintainNetwork();

    char k = keypad.getKey();
    if (!k) { delay(10); continue; }

    wakeScreen();
    lastInput = millis();
```

Vòng lặp chờ nhập. `INPUT_TIMEOUT = 15000` (15 giây). Mỗi lần có phím → reset bộ đếm timeout. `maintainNetwork()` giữ WiFi/Blynk sống trong lúc chờ.

```cpp
    if (k == '*') {
      pin = "";
      lcdLine(1, "");
      continue;
    }
```

Phím `*` = **xóa hết**, nhập lại từ đầu. LCD xóa dòng 2.

```cpp
    if (k == 'D') {
      return "";
    }
```

Phím `D` = **hủy bỏ**. Trả về chuỗi rỗng → `verifyPinFromKeypad` hiểu là "user không muốn nhập nữa".

```cpp
    if (isDigit(k) && pin.length() < PIN_LENGTH) {
      pin += k;
      lcdLine(1, stars(pin.length()));

      if (pin.length() == PIN_LENGTH) {
        delay(150);
        return pin;
      }
    }
  }
```

Phím số (0–9):
- Thêm vào chuỗi PIN.
- Hiện thêm `*` trên LCD (`*`, `**`, `***`, `****`).
- Đủ 4 số (`PIN_LENGTH = 4`) → chờ 150ms cho user kịp thấy `****` → trả về PIN. **Tự động submit, không cần nhấn `#`.**
- Phím A, B, C, # → không phải số → bị bỏ qua.

```cpp
  showMessage("TIMEOUT", "Canceled");
  delay(700);
  return "";
}
```

Hết 15 giây không bấm → hiện "TIMEOUT" → trả về rỗng.

---

## Các phím đặc biệt khi nhập PIN

| Phím | Chức năng |
|------|-----------|
| `0-9` | Nhập số vào PIN |
| `*` | Xóa hết, nhập lại |
| `D` | Hủy bỏ, quay về LOCKED |
| `A, B, C, #` | Bị bỏ qua |
| Không bấm 15s | Timeout, tự hủy |

---

## Ví dụ: User nhập 1234

1. User bấm `1` → `handleKeypad()` nhận `'1'` → gọi `verifyPinFromKeypad('1')`
2. `verifyPinFromKeypad` gọi `readPin("PIN:", '1')` → LCD hiện `PIN:` và `*`
3. User bấm `2` → LCD hiện `**`
4. User bấm `3` → LCD hiện `***`
5. User bấm `4` → LCD hiện `****` → đủ 4 số → `readPin()` return `"1234"`
6. `verifyPinFromKeypad`: so sánh `"1234" == adminPass("6868")`? Không
7. So sánh `"1234" == userPass("1234")`? Đúng! → `unlockDoor()` → MỞ CỬA
