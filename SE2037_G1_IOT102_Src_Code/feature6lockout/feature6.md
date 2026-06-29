# Tính Năng 6: ⏱️ Lockout — Khóa Tạm Khi Sai Quá Nhiều

## Tổng quan

Khi user sai PIN hoặc vân tay **3 lần liên tiếp**, hệ thống khóa tạm (lockout) — vô hiệu hóa keypad và cảm biến vân tay, hiển thị đếm ngược trên LCD. Thời gian lockout **leo thang**: lần 1 = 15s, lần 2 = 30s, lần 3 = 45s... Reset khi mở cửa thành công.

**Dòng code:** 270–316 (isLockedOut, startLockout, handleLockout, registerFailedAttempt)

---

## Hàm 1: `registerFailedAttempt()` — Đếm lần sai (dòng 303–316)

```cpp
void registerFailedAttempt(const String &reason) {
  failCount++;

  if (failCount >= MAX_FAILS) {            // MAX_FAILS = 3
    showMessage("TOO MANY FAILS", "Locking...");
    delay(800);
    startLockout();
    return;
  }

  byte triesLeft = MAX_FAILS - failCount;
  showMessage(reason, String("Left: ") + triesLeft);
  delay(900);
}
```

Hàm này được gọi từ **2 nơi**, dùng chung bộ đếm `failCount`:
- `verifyPinFromKeypad()` → `registerFailedAttempt("WRONG PIN")`
- `handleFingerprint()` → `registerFailedAttempt("NO MATCH")`

Nghĩa là: sai PIN 2 lần + sai vân tay 1 lần = 3 lần → lockout.

Khi chưa đủ 3 lần → hiện lý do + số lần còn lại: `"WRONG PIN Left: 2"`

---

## Hàm 2: `startLockout()` — Bắt đầu khóa tạm (dòng 274–280)

```cpp
void startLockout() {
  lockoutCount++;                                         // Đếm số lần lockout liên tiếp
  failCount = 0;                                          // Reset bộ đếm sai
  lockoutEnd = millis() + (LOCKOUT_TIME * lockoutCount);  // Thời gian leo thang
  lastLockoutSecond = -1;
  lockDoor();                                             // Đảm bảo cửa khóa
}
```

- `lockoutCount++` → mỗi lần lockout, biến này tăng 1.
- `LOCKOUT_TIME * lockoutCount` → thời gian nhân lên:
  - Lần 1: `15000 * 1` = 15 giây
  - Lần 2: `15000 * 2` = 30 giây
  - Lần 3: `15000 * 3` = 45 giây
- `failCount = 0` → reset ngay vì lockout đã là hình phạt. Khi hết lockout, user được thử lại 3 lần mới.
- `lockDoor()` → phòng trường hợp Blynk vừa mở cửa trong lúc user đang nhập sai.

**Reset `lockoutCount`:** Khi `unlockDoor()` được gọi (đúng PIN, đúng vân tay, hoặc Blynk mở) → `lockoutCount = 0`.

---

## Hàm 3: `isLockedOut()` — Kiểm tra trạng thái (dòng 270–272)

```cpp
bool isLockedOut() {
  return lockoutEnd != 0 && (long)(lockoutEnd - millis()) > 0;
}
```

Trả về `true` khi:
1. `lockoutEnd != 0` → có lockout đang diễn ra.
2. `(long)(lockoutEnd - millis()) > 0` → thời điểm kết thúc **chưa đến**.

Ép `(long)` để tránh tràn số `unsigned long` (nếu không ép, phép trừ tràn sẽ luôn dương → lockout vĩnh viễn).

Hàm này được gọi ở **rất nhiều nơi** như guard check:
- `handleKeypad()`, `handleFingerprint()`, `handleProximityWake()`, `verifyPinFromKeypad()`...

---

## Hàm 4: `handleLockout()` — Đếm ngược trên LCD (dòng 283–300)

```cpp
bool handleLockout() {
  if (!isLockedOut()) {
    if (lockoutEnd != 0) {            // Lockout VỪA HẾT?
      lockoutEnd = 0;                 // Dọn dẹp
      lastLockoutSecond = -1;
      showMessage("LOCKED", "Try again");
    }
    return false;                     // → loop() tiếp tục bình thường
  }

  int secLeft = (int)((lockoutEnd - millis() + 999) / 1000);
  if (secLeft != lastLockoutSecond) {
    showMessage("LOCKOUT", String(secLeft) + " sec");   // "LOCKOUT 28 sec"
    lastLockoutSecond = secLeft;
  }

  maintainNetwork();
  return true;                        // → loop() DỪNG ở đây
}
```

**Điểm quan trọng — return value:**

Trong `loop()`, hàm này được gọi như sau:

```cpp
if (handleLockout()) return;
```

- `return true` → loop nhận `true` → gọi `return` → **không chạy** handleKeypad, handleFingerprint... → user bị chặn hoàn toàn.
- `return false` → loop tiếp tục bình thường.

**Trick `+999`:** Làm tròn lên (ceiling division). Ví dụ: còn 1ms → hiện "1 sec" thay vì "0 sec". Tránh hiện "0 sec" trong 1 giây cuối.

**`lastLockoutSecond`:** Chỉ update LCD khi giây thay đổi, tránh ghi LCD liên tục → nhấp nháy.

---

## Ai có thể bypass lockout?

| Nguồn | Bypass được? | Lý do |
|-------|-------------|-------|
| Keypad | ❌ Không | `isLockedOut()` chặn trong handleKeypad |
| Vân tay | ❌ Không | `isLockedOut()` chặn trong handleFingerprint |
| Blynk app | ✅ Được | `BLYNK_WRITE` gọi `unlockDoor()` trực tiếp, không check lockout |

Blynk bypass là **tính năng có chủ đích** — owner có thể ứng cứu từ xa khi trẻ con nghịch gây lockout dài.

---

## Bảng thời gian lockout leo thang

| Lần liên tiếp | Thời gian | LCD hiển thị |
|----------------|-----------|--------------|
| 1 | 15 giây | `LOCKOUT 15 sec` đếm ngược |
| 2 | 30 giây | `LOCKOUT 30 sec` đếm ngược |
| 3 | 45 giây | `LOCKOUT 45 sec` đếm ngược |
| n | n × 15 giây | — |
| Mở cửa thành công | — | Reset về 0 |
