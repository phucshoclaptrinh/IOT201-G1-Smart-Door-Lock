# Tính Năng 7: ⚙️ Menu Admin — `runAdminMenu()`

## Tổng quan

Menu admin là **trung tâm quản trị** — chỉ vào được khi nhập đúng admin PIN (mặc định: 6868). Từ đây admin chọn 1 trong 4 chức năng: thêm vân tay, xóa vân tay, đổi user PIN, đổi admin PIN.

**Dòng code:** 584–607

---

## Cách vào menu

Trong `verifyPinFromKeypad()` (feature 3), khi nhập đúng admin PIN:

```cpp
if (pin == adminPass) {
    failCount = 0;
    showMessage("ADMIN OK", "");
    delay(600);
    runAdminMenu();            // → VÀO MENU
}
```

---

## Giải thích từng bước

### Khởi tạo (dòng 584–585)

```cpp
void runAdminMenu() {
  mode = MODE_ADMIN;
```

Chuyển sang `MODE_ADMIN` → ngăn chặn:
- `handleProximityWake()` → thấy MODE_ADMIN → return
- `handleFingerprint()` → thấy MODE_ADMIN → return

Không ai chen ngang khi admin đang thao tác.

---

### Vòng lặp menu (dòng 587–607)

```cpp
  while (mode == MODE_ADMIN) {
    showMessage("1:Add 2:Del", "3:User 4:Admin");

    char k = waitForKey(INPUT_TIMEOUT);    // Chờ phím (15 giây timeout)

    if (k == 0 || k == 'D') {              // Timeout hoặc bấm D
      showMessage("EXIT ADMIN", "");
      delay(700);
      mode = MODE_IDLE;
      showMessage("LOCKED", "PIN/Finger");
      return;
    }

    switch (k) {
      case '1': addFingerprint();                      break;
      case '2': deleteFingerprint();                   break;
      case '3': setNewPassword(userPass, "USER PIN");  break;
      case '4': setNewPassword(adminPass, "ADMIN PIN"); break;
    }
  }
}
```

**Mỗi vòng lặp:**
1. Hiện menu trên LCD:
   ```
   ┌────────────────────┐
   │ 1:Add 2:Del        │
   │ 3:User 4:Admin     │
   └────────────────────┘
   ```
2. `waitForKey(15000)` → chờ admin bấm phím (tối đa 15 giây).
3. Xử lý phím → thực hiện chức năng → quay lại bước 1 (hiện menu lại).

---

### Thoát menu — 2 cách

- **Bấm D** → thoát ngay, hiện "EXIT ADMIN" 0.7 giây → quay về "LOCKED".
- **Không bấm 15 giây** → `waitForKey` trả về `0` → thoát tự động.

Cả 2 đều: `mode = MODE_IDLE` → hệ thống quay về chế độ bình thường.

---

### Phím khác (A, B, C, 5–9, *, #)

`switch` không có `case` khớp → không làm gì → quay lại `while` → hiện menu lại. Admin bấm nhầm không bị lỗi.

---

## 4 chức năng con

| Phím | Chức năng | Gọi hàm | Feature |
|------|-----------|---------|---------|
| `1` | Thêm vân tay mới | `addFingerprint()` | 8 |
| `2` | Xóa vân tay | `deleteFingerprint()` | 9 |
| `3` | Đổi user PIN | `setNewPassword(userPass, ...)` | 10 |
| `4` | Đổi admin PIN | `setNewPassword(adminPass, ...)` | 11 |

Mỗi chức năng chạy xong → quay lại vòng `while` → hiện menu lại → admin tiếp tục hoặc thoát.
