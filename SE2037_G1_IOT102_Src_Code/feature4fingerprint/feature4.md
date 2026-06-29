# Tính Năng 4: 🖐️ Quét Vân Tay Mở Cửa — `handleFingerprint()`

## Tổng quan

Cảm biến vân tay AS608 liên tục kiểm tra xem có ai đặt ngón tay lên không. Nếu có → chụp ảnh → chuyển thành mã đặc trưng → so sánh với tất cả vân tay đã lưu → khớp thì mở cửa, không khớp thì đếm lần sai.

**Dòng code:** 669–699

---

## Giải thích từng dòng

### Guard checks (dòng 670–672)

```cpp
if (doorUnlocked) return;
if (mode == MODE_ADMIN) return;
if (isLockedOut()) return;
```

3 điều kiện "không nên chạy":
- Cửa đang mở → không cần quét nữa.
- Admin đang thao tác (thêm/xóa vân tay, đổi pass) → đừng chen ngang.
- Đang lockout (sai 3 lần) → không cho quét.

---

### Chụp ảnh vân tay (dòng 674–682)

```cpp
int result = finger.getImage();

if (result == FINGERPRINT_NOFINGER) {
    return;
}

if (result != FINGERPRINT_OK) {
    return;
}
```

- `finger.getImage()` → sensor AS608 chụp 1 ảnh bề mặt ngón tay.
- `FINGERPRINT_NOFINGER` → không có ngón tay trên sensor. Đây là trường hợp **99% thời gian** vì loop chạy liên tục.
- `FINGERPRINT_OK` → chụp thành công, ảnh rõ nét.
- Giá trị khác → lỗi (sensor bẩn, ngón tay di chuyển quá nhanh...) → bỏ qua im lặng.

---

### Chuyển chế độ + hiển thị (dòng 684–685)

```cpp
mode = MODE_AUTH;
showMessage("CHECKING", "finger...");
```

Có ngón tay hợp lệ → chuyển sang chế độ AUTH (ngăn proximity sensor chen ngang), hiện "CHECKING finger..." trên LCD để user biết đang xử lý.

---

### So khớp vân tay (dòng 687)

```cpp
if (finger.image2Tz() == FINGERPRINT_OK && finger.fingerSearch() == FINGERPRINT_OK) {
```

**2 bước nối tiếp** (dùng `&&` — nếu bước 1 fail thì bước 2 không chạy):

1. **`finger.image2Tz()`** → Chuyển ảnh vân tay thô thành **mã đặc trưng** (template). Giống như: chụp ảnh khuôn mặt → trích xuất các điểm nhận diện (vị trí mắt, mũi, miệng). Ảnh gốc rất nặng, mã đặc trưng nhẹ hơn và dễ so sánh.

2. **`finger.fingerSearch()`** → Lấy mã đặc trưng vừa tạo, so sánh lần lượt với **tất cả vân tay đã lưu** trong bộ nhớ sensor (tối đa 127 mẫu). Nếu khớp → trả về `FINGERPRINT_OK` và lưu ID vào `finger.fingerID`.

---

### Khớp → Mở cửa (dòng 688–690)

```cpp
Serial.print("Fingerprint matched. ID: ");
Serial.println(finger.fingerID);
unlockDoor();
```

- In ID ra Serial Monitor (debug, ví dụ: `"Fingerprint matched. ID: 3"`).
- Gọi `unlockDoor()` → servo xoay → cửa mở → LCD hiện "UNLOCKED".

---

### Không khớp → Đếm sai (dòng 691–698)

```cpp
} else {
    registerFailedAttempt("BAD FINGER");
    waitForFingerRemoved(2000);
    mode = MODE_IDLE;
    if (!isLockedOut()) {
        showMessage("LOCKED", "PIN/Finger");
    }
}
```

- `registerFailedAttempt("BAD FINGER")` → tăng `failCount`. **Chung bộ đếm với sai PIN!** Sai PIN 2 lần + sai vân tay 1 lần = 3 lần → lockout.

- `waitForFingerRemoved(2000)` → chờ user **nhấc ngón tay ra** (tối đa 2 giây). **Tại sao cần?** Nếu không chờ, vòng loop tiếp theo (~vài ms sau) sẽ lại chụp ảnh ngay → cùng ngón tay sai → lại đếm sai → chỉ trong 1 giây đã lockout 3 lần. Dòng này ngăn chặn điều đó.

- Quay về `MODE_IDLE`, hiện lại "LOCKED PIN/Finger" (trừ khi đã lockout thì để `handleLockout` xử lý màn hình).

---

## So sánh với nhập PIN

| | PIN (Feature 3) | Vân tay (Feature 4) |
|---|---|---|
| Thao tác | Bấm 4 số | Đặt ngón tay |
| Thời gian | ~3 giây | ~1 giây |
| Blocking? | Có (chờ trong readPin) | Không (check mỗi loop) |
| Bộ đếm sai | Chung `failCount` | Chung `failCount` |
| Chống spam | Timeout 15s | `waitForFingerRemoved()` |
