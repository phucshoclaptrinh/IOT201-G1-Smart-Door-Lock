# Tính Năng 5: 🔒 Khóa Cửa — `lockDoor()` + Phím D

## Tổng quan

Khi cửa đang mở, user bấm phím **D** trên keypad để khóa lại. Servo xoay về 90° (vị trí khóa), LCD hiện "LOCKED", trạng thái đồng bộ lên Blynk app.

**Dòng code:** 244–267 (setDoorState, unlockDoor, lockDoor) + 648–656 (xử lý phím D trong handleKeypad)

---

## Giải thích từng bước

### Hàm gốc: `setDoorState()` (dòng 245–258)

```cpp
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
```

Đây là hàm **trung tâm** điều khiển cửa, cả mở và khóa đều đi qua đây:

- `doorUnlocked = unlocked` → lưu trạng thái vào biến global (các hàm khác kiểm tra biến này để biết cửa đang mở hay khóa).
- `servo.write(...)` → xoay servo đến góc tương ứng:
  - `UNLOCK_ANGLE = 0°` → chốt cửa rút vào → mở
  - `LOCK_ANGLE = 90°` → chốt cửa đẩy ra → khóa
- `mode = MODE_IDLE` → dù đang ở AUTH hay ADMIN, thao tác cửa xong → quay về chế độ chờ.
- `showMessage(...)` → cập nhật LCD theo trạng thái mới.
- `syncBlynkDoorState()` → gửi trạng thái lên Blynk app (nếu đang kết nối WiFi).

---

### Wrapper: `lockDoor()` và `unlockDoor()` (dòng 260–267)

```cpp
void unlockDoor() {
  failCount = 0;
  setDoorState(true);
}

void lockDoor() {
  setDoorState(false);
}
```

**Tại sao `unlockDoor()` reset `failCount` mà `lockDoor()` không?**

- Mở cửa thành công = user hợp lệ (đúng PIN hoặc vân tay) → xóa lịch sử sai, cho phép nhập lại từ đầu.
- Khóa cửa chỉ là "đóng lại", bất kỳ ai cũng bấm D được → không chứng minh quyền sở hữu → giữ nguyên bộ đếm sai.

---

### Phím D trong `handleKeypad()` (dòng 648–666)

Phím D được xử lý ở **2 ngữ cảnh**:

```cpp
// Ngữ cảnh 1: Cửa đang MỞ
if (doorUnlocked) {
    if (k == 'D') {
        lockDoor();                    // Bấm D → khóa cửa
    } else {
        showMessage("UNLOCKED", "D: Lock");  // Phím khác → nhắc bấm D
    }
    return;
}

// Ngữ cảnh 2: Cửa đang KHÓA
if (k == 'D') {
    lockDoor();   // Khóa lại — thừa nhưng không gây hại
}
```

Khi cửa đang mở, bấm bất kỳ phím nào khác D (ví dụ số, *, #) → hệ thống chỉ nhắc "D: Lock", không xử lý gì khác.

---

### Blynk khóa/mở từ xa (dòng 734–745)

```cpp
BLYNK_WRITE(VPIN_LOCK_CONTROL) {
  int value = param.asInt();
  if (value == 1) {
    unlockDoor();     // App gửi 1 → mở cửa
  } else {
    lockDoor();       // App gửi 0 → khóa cửa
  }
}
```

Blynk app gọi cùng hàm `lockDoor()` / `unlockDoor()` → **cùng logic, cùng hiệu ứng** (servo xoay, LCD cập nhật, sync lại).

---

## Tổng kết: Ai có thể khóa cửa?

| Nguồn | Cách khóa | Gọi hàm |
|-------|-----------|---------|
| Keypad | Bấm phím D | `lockDoor()` |
| Blynk app | Gửi giá trị 0 | `lockDoor()` |

Cả hai đều đi qua `setDoorState(false)` → **1 điểm xử lý duy nhất**, không bao giờ bị lệch trạng thái.
