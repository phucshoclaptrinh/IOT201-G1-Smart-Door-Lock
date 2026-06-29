# Tính Năng 8: ➕ Thêm Vân Tay — `addFingerprint()`

## Tổng quan

Admin chọn phím `1` trong menu → hệ thống tìm slot trống trong sensor → yêu cầu user đặt ngón tay **2 lần** → sensor so sánh 2 mẫu → giống nhau thì lưu. Mỗi bước fail thì hủy và quay về menu.

**Dòng code:** 477–533

---

## Giải thích từng bước

### Bước 1: Tìm slot trống (dòng 478–484)

```cpp
int id = getNextFingerprintID();

if (id < 0) {
    showMessage("FP DB FULL", "");
    delay(1200);
    return;
}
```

`getNextFingerprintID()` (dòng 431–438) duyệt từ ID 1 → 127:

```cpp
for (int id = 1; id < 127; id++) {
    if (finger.loadModel(id) != FINGERPRINT_OK) {
        return id;       // Slot này trống → dùng nó
    }
}
return -1;               // Tất cả 127 slot đầy
```

- `finger.loadModel(id)` → thử đọc model từ Flash. Nếu không có → slot trống.
- Trả về ID nhỏ nhất còn trống (ví dụ: ID 1, 2 đã dùng → trả về 3).
- Nếu hết slot → trả về `-1` → hiện "FP DB FULL".

---

### Bước 2: Chụp ảnh lần 1 (dòng 486–498)

```cpp
showMessage(String("New ID: ") + id, "Place finger");

if (!waitForFingerImage(FINGER_TIMEOUT)) {
    showMessage("NO FINGER", "Canceled");
    delay(1000);
    return;
}

if (finger.image2Tz(1) != FINGERPRINT_OK) {
    showMessage("IMAGE ERROR", "Try again");
    delay(1000);
    return;
}
```

- LCD hiện: `"New ID: 3"` + `"Place finger"`
- `waitForFingerImage(12000)` → chờ tối đa 12 giây cho user đặt ngón tay. Nếu không đặt → "NO FINGER" → quay về menu.
- `finger.image2Tz(1)` → chuyển ảnh thành template, lưu vào **buffer 1** trong sensor. Số `1` là buffer slot, không phải ID vân tay.

---

### Bước 3: Nhấc tay ra (dòng 500–505)

```cpp
showMessage("REMOVE", "finger");
if (!waitForFingerRemoved(FINGER_TIMEOUT)) {
    showMessage("NOT REMOVED", "Canceled");
    delay(1000);
    return;
}
```

Chờ user nhấc ngón tay ra (12 giây). Cần bước này vì lần chụp thứ 2 phải là lần **đặt mới**, không phải cùng 1 lần đặt liên tục — đảm bảo 2 mẫu độc lập.

---

### Bước 4: Chụp ảnh lần 2 (dòng 507–518)

```cpp
showMessage("PLACE AGAIN", "same finger");
if (!waitForFingerImage(FINGER_TIMEOUT)) {
    showMessage("NO FINGER", "Canceled");
    delay(1000);
    return;
}

if (finger.image2Tz(2) != FINGERPRINT_OK) {
    showMessage("IMAGE ERROR", "Try again");
    delay(1000);
    return;
}
```

Giống bước 2, nhưng lưu vào **buffer 2**. Giờ sensor có 2 template (buffer 1 và 2) của cùng 1 ngón tay.

---

### Bước 5: So sánh + lưu (dòng 520–532)

```cpp
if (finger.createModel() != FINGERPRINT_OK) {
    showMessage("NO MATCH", "Try again");
    delay(1200);
    return;
}

if (finger.storeModel(id) == FINGERPRINT_OK) {
    showMessage("ADDED", String("ID: ") + id);
} else {
    showMessage("SAVE ERROR", "");
}

delay(1300);
```

- `finger.createModel()` → sensor so sánh 2 template (buffer 1 & 2). Nếu đủ giống → gộp thành **1 model chính thức**. Nếu 2 lần chụp khác nhau quá → "NO MATCH".
- `finger.storeModel(id)` → lưu model vào Flash tại slot `id`.
- Thành công → "ADDED ID: 3". Sau `delay(1300)` → quay về admin menu.

---

## Luồng LCD cho user

```
┌─ "New ID: 3"       ┐
│  "Place finger"     │ → Đặt ngón tay lần 1
├─ "REMOVE"           ┤
│  "finger"           │ → Nhấc tay ra
├─ "PLACE AGAIN"      ┤
│  "same finger"      │ → Đặt lại lần 2
├─ "ADDED"            ┤
│  "ID: 3"            │ → Thành công!
└─────────────────────┘
```
