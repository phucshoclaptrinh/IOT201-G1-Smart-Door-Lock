# Tính Năng 9: ➖ Xóa Vân Tay — `deleteFingerprint()`

## Tổng quan

Admin chọn phím `2` trong menu → nhập ID vân tay cần xóa → xác nhận → xóa khỏi bộ nhớ sensor. Có bước xác nhận "Del ID:X? 1=Yes" để tránh xóa nhầm.

**Dòng code:** 535–567

---

## Giải thích từng bước

### Bước 1: Nhập ID (dòng 536–542)

```cpp
String idText = readNumber("Delete ID:", 3);

if (idText.length() == 0) {
    showMessage("NO ID", "Canceled");
    delay(900);
    return;
}
```

- `readNumber("Delete ID:", 3)` → LCD hiện "Delete ID:", chờ admin nhập tối đa 3 chữ số.
  - Bấm `#` → xác nhận số đã nhập
  - Bấm `D` → hủy → trả về `""`
  - Bấm `*` → xóa hết, nhập lại
  - Timeout 15 giây → trả về `""`
- Nếu trả về rỗng → "NO ID Canceled" → quay về admin menu.

---

### Bước 2: Kiểm tra ID hợp lệ (dòng 544–550)

```cpp
int id = idText.toInt();

if (id < 1 || id > 127) {
    showMessage("INVALID ID", "Range: 1-127");
    delay(1000);
    return;
}
```

Sensor AS608 chỉ hỗ trợ ID từ 1 → 127. Nhập 0, 128, hay 999 → "INVALID ID" → quay về menu.

---

### Bước 3: Xác nhận (dòng 552–558)

```cpp
showMessage(String("Del ID:") + id + "?", "1=Yes Other=No");
char confirm = waitForKey(INPUT_TIMEOUT);
if (confirm != '1') {
    showMessage("CANCELED", "");
    delay(700);
    return;
}
```

LCD hiện: `"Del ID:3?"` + `"1=Yes Other=No"`. Admin phải bấm `1` để xác nhận. Bất kỳ phím nào khác hoặc timeout → hủy.

---

### Bước 4: Xóa (dòng 560–566)

```cpp
if (finger.deleteModel(id) == FINGERPRINT_OK) {
    showMessage("DELETED", String("ID: ") + id);
} else {
    showMessage("DELETE FAIL", String("ID: ") + id);
}

delay(1200);
```

- `finger.deleteModel(id)` → gửi lệnh xóa model tại slot `id` trong Flash của sensor.
- Thành công → "DELETED ID: 3".
- Thất bại → ID chưa từng lưu vân tay, hoặc lỗi giao tiếp sensor.

Sau `delay(1200)` → quay về admin menu.

---

## Luồng LCD cho admin

```
┌─ "Delete ID:"       ┐
│  "3 #=OK"            │ → Nhập ID, bấm # xác nhận
├─ "Del ID:3?"         ┤
│  "1=Yes Other=No"    │ → Bấm 1 để xác nhận
├─ "DELETED"           ┤
│  "ID: 3"             │ → Xóa thành công!
└──────────────────────┘
```
