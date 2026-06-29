# Tính Năng 12: 📱 Blynk Remote Control — `BLYNK_WRITE(V0)`

## Tổng quan

User bấm nút trên Blynk app → ESP32 nhận lệnh qua virtual pin V0 → mở hoặc khóa cửa. Có khả năng **bypass lockout** — khi hệ thống đang bị khóa, user vẫn mở được bằng app.

**Dòng code:** 750–758

---

## Giải thích

```cpp
BLYNK_WRITE(VPIN_LOCK_CONTROL) {       // V0
  int value = param.asInt();

  if (value == 1) {
    unlockDoor();       // Mở cửa + reset failCount + reset lockoutCount
  } else {
    lockDoor();         // Khóa cửa
  }
}
```

### Cách hoạt động:

`BLYNK_WRITE` là **callback** — Blynk library tự gọi khi server gửi giá trị mới cho V0 (user bấm nút trên app).

- `param.asInt()` → đọc giá trị: `1` = ON, `0` = OFF
- `value == 1` → gọi `unlockDoor()`:
  - `failCount = 0` → reset đếm lần sai
  - `lockoutCount = 0` → reset đếm lockout leo thang
  - `setDoorState(true)` → servo mở + LCD hiện "UNLOCKED" + sync V0
- `value == 0` → gọi `lockDoor()`:
  - `setDoorState(false)` → servo khóa + LCD hiện "LOCKED" + sync V0

### Bypass lockout:

Khi hệ thống đang lockout (ví dụ 45 giây):
- Keypad bị chặn (handleLockout → return true → loop dừng)
- Fingerprint bị chặn
- **Nhưng** `maintainNetwork()` vẫn chạy trong `handleLockout()`
- → `Blynk.run()` vẫn nhận event → `BLYNK_WRITE` vẫn được gọi
- → `unlockDoor()` → reset lockout → mở cửa

Đây là cơ chế an toàn: admin luôn có thể mở cửa bằng điện thoại, kể cả khi quên PIN và bị lockout.

---

## Blynk App Widget Setup

| Widget | Virtual Pin | Type | Mô tả |
|--------|-------------|------|-------|
| Button (Switch) | V0 | Integer (0/1) | Điều khiển + hiển thị trạng thái |

Button V0 nên cấu hình mode **Switch** (không phải Push), để giữ trạng thái ON/OFF.
