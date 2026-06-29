# Tính Năng 11: 🌐 WiFi/Blynk Connection & Sync

## Tổng quan

Hệ thống tự duy trì kết nối WiFi và Blynk trong suốt quá trình hoạt động. Khi mất kết nối → tự reconnect (không blocking). Khi kết nối lại → tự đồng bộ trạng thái cửa lên app.

**3 hàm liên quan:**
- `maintainNetwork()` — duy trì kết nối (dòng 181–199)
- `syncBlynkDoorState()` — đồng bộ trạng thái (dòng 174–178)
- `BLYNK_CONNECTED()` — callback khi Blynk kết nối (dòng 760–762)

---

## Hàm 1: `maintainNetwork()` — Duy trì kết nối

```cpp
void maintainNetwork() {
  // Bước 1: Kiểm tra WiFi
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastWifiRetry >= WIFI_RETRY_INTERVAL) {   // 15 giây
      WiFi.reconnect();
      lastWifiRetry = millis();
    }
    return;     // WiFi chưa có → không làm gì thêm
  }

  // Bước 2: Kiểm tra Blynk
  if (!Blynk.connected()) {
    if (millis() - lastBlynkRetry >= BLYNK_RETRY_INTERVAL) { // 5 giây
      Blynk.connect(1000);    // timeout 1 giây, tránh blocking
      lastBlynkRetry = millis();
    }
    return;     // Blynk chưa có → không làm gì thêm
  }

  // Bước 3: Cả 2 đều connected → xử lý Blynk events
  Blynk.run();
}
```

### Tại sao thiết kế non-blocking?

Hàm này được gọi **liên tục** ở nhiều nơi:
- `loop()` (dòng 807)
- `waitForKey()` — trong mọi vòng chờ phím
- `waitForFingerImage()` — trong vòng chờ vân tay
- `handleLockout()` — trong countdown lockout

Nếu blocking (chờ WiFi 10 giây) → cả hệ thống đứng. Vì vậy mỗi lần gọi chỉ **kiểm tra + thử 1 lần** rồi return.

### Retry interval:

| Kết nối | Retry mỗi | Timeout |
|---------|-----------|---------|
| WiFi | 15 giây | Không có (reconnect là async) |
| Blynk | 5 giây | 1 giây mỗi lần thử |

---

## Hàm 2: `syncBlynkDoorState()` — Đồng bộ trạng thái

```cpp
void syncBlynkDoorState() {
  if (WiFi.status() == WL_CONNECTED && Blynk.connected()) {
    Blynk.virtualWrite(VPIN_LOCK_CONTROL, doorUnlocked ? 1 : 0);   // V0
  }
}
```

Ghi trạng thái cửa lên **V0**: `1` = unlocked, `0` = locked → Switch widget trên app tự cập nhật.

**Được gọi từ:** `setDoorState()` — tức là MỌI thao tác mở/khóa cửa (PIN, vân tay, Blynk, lockout) đều tự đồng bộ lên app.

---

## Hàm 3: `BLYNK_CONNECTED()` — Khi vừa kết nối Blynk

```cpp
BLYNK_CONNECTED() {
  syncBlynkDoorState();
}
```

Khi Blynk kết nối (lần đầu hoặc reconnect) → gửi trạng thái cửa lên app ngay. Tránh trường hợp app hiện sai (ví dụ cửa đã mở bằng PIN nhưng app vẫn hiện LOCKED vì Blynk bị mất kết nối lúc đó).

---

## Tóm tắt kiến trúc

```
loop() gọi maintainNetwork() liên tục
  │
  ├─ WiFi mất?     → reconnect mỗi 15s
  ├─ Blynk mất?    → reconnect mỗi 5s
  └─ Cả 2 OK?      → Blynk.run() → xử lý events từ app
                                    │
                     BLYNK_CONNECTED → syncBlynkDoorState()
                                       (đồng bộ V0)
```
