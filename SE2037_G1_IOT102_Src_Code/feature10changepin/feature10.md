# Tính Năng 10–11: 🔑 Đổi PIN — `setNewPassword()`

## Tổng quan

Admin chọn phím `3` (đổi user PIN) hoặc `4` (đổi admin PIN) trong menu → nhập PIN mới 4 số → nhập lại xác nhận → lưu vào EEPROM. Cả 2 dùng chung **1 hàm** với tham chiếu.

**Dòng code:** 570–590

---

## Cách gọi

```cpp
// Từ admin menu:
case '3': setNewPassword(userPass, "USER PIN");   // Feature 10
case '4': setNewPassword(adminPass, "ADMIN PIN"); // Feature 11
```

Tham số `targetPassword` là **tham chiếu** (`String &`) → hàm trực tiếp thay đổi biến gốc (`userPass` hoặc `adminPass`) mà không cần biết đang đổi loại nào. Đây là điểm thiết kế quan trọng: **1 hàm phục vụ 2 mục đích**.

---

## Giải thích từng bước

### Bước 1: Nhập PIN mới (dòng 571–576)

```cpp
String newPass = readPin(String("New ") + label + ":");
if (newPass.length() != PIN_LENGTH) {
    showMessage("INVALID PIN", "Need 4 digits");
    delay(1000);
    return false;
}
```

- LCD hiện: `"New USER PIN:"` (hoặc `"New ADMIN PIN:"`)
- `readPin()` chờ admin nhập 4 số, hiện `****` trên LCD.
- Hủy (bấm D) hoặc timeout → `readPin` trả về `""` → `length() != 4` → "INVALID PIN".
- Nếu đủ 4 số → tự động trả về (không cần bấm #).

---

### Bước 2: Xác nhận (dòng 578–583)

```cpp
String confirmPass = readPin("Confirm:");
if (confirmPass != newPass) {
    showMessage("MISMATCH", "Not saved");
    delay(1000);
    return false;
}
```

- LCD hiện: `"Confirm:"`
- Admin nhập lại 4 số → so sánh với lần 1.
- Không khớp → "MISMATCH Not saved" → quay về menu.

---

### Bước 3: Lưu vào EEPROM (dòng 585–589)

```cpp
targetPassword = newPass;
savePasswords();
showMessage(label + String(" SAVED"), "");
delay(1000);
return true;
```

- `targetPassword = newPass` → cập nhật biến trong RAM (userPass hoặc adminPass).
- `savePasswords()` → ghi cả 2 PIN vào EEPROM → khởi động lại vẫn giữ PIN mới.
- LCD hiện: `"USER PIN SAVED"` (hoặc `"ADMIN PIN SAVED"`).

---

## Luồng LCD

```
┌─ "New USER PIN:"    ┐
│  "****"              │ → Nhập 4 số
├─ "Confirm:"          ┤
│  "****"              │ → Nhập lại 4 số
├─ "USER PIN SAVED"    ┤
│                      │ → Thành công!
└──────────────────────┘
```
