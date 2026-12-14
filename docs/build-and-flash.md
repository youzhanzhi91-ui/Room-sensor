# 建置與燒錄

## 開發環境

- VS Code ＋ PlatformIO IDE 擴充套件
- 平台：`espressif32`（Arduino framework）
- 板子設定：`esp32-s3-devkitc-1`，Flash 16 MB（QIO），分割表 `default_16MB.csv`
- 程式庫（PlatformIO 會依 `platformio.ini` 自動安裝）：
  - Adafruit GFX Library
  - Adafruit ST7735 and ST7789 Library

SCD40 與 PMS5003 不使用第三方程式庫，直接以 I2C 指令與 UART 封包讀取。

## 燒錄主程式

1. USB-C 線插開發板上標示 **TTL** 的孔（不是 OTG）。
2. VS Code 開啟專案根目錄（有 `platformio.ini` 的那層）。
3. 下方狀態列按 **→ Upload**。
4. 按 **🔌 Serial Monitor**，速率 115200。

正常開機時 Serial 會印出類似以下內容（數字為示意）：

```
cyber_ui_v2 啟動
SCD40 開始量測（約 5 秒一筆）
CO2=612 T=24.8 H=55.3 | PM1=3 PM2.5=5 PM10=6 (PMS 暖機/無資料)
...
```

螢幕會先顯示框架，SCD40 約 5 秒後出現第一筆數值，PM2.5 在 30 秒暖機後出現。

## 燒錄到貨測試（bringup/）

`bringup/` 裡的四支測試是 Arduino IDE 草稿碼（`.ino`），可以：

- **Arduino IDE**：開啟對應資料夾的 `.ino`。設定：開發板 ESP32S3 Dev Module、Flash Size 16MB、PSRAM OPI PSRAM、USB CDC On Boot Disabled。
- **PlatformIO**：把 `.ino` 內容複製到另一個 PlatformIO 專案的 `src/main.cpp`，最上面加一行 `#include <Arduino.h>`。

建議依序測試 0 → 3，每次只加一個零件，接線前先拔 USB。檢查清單見 [bringup/CHECKLIST.md](../bringup/CHECKLIST.md)。

`extras/cyber_ui_v1_sim/` 是只接螢幕、用模擬數值的第一版介面，可用來單獨測螢幕與 UI。

## 常見問題

| 狀況 | 原因與處理 |
|---|---|
| 一直 `Connecting...` 無法上傳 | 按住 BOOT，按一下 RST，放開 BOOT，再上傳；或把 `upload_speed` 降到 115200 |
| 開機後在 `entry 0x403c98d0` 之後一直重開（`rst:0x3`） | PSRAM 設定錯誤。本專案的 `platformio.ini` **不要**加 `board_build.arduino.memory_type = qio_opi` 與 `-DBOARD_HAS_PSRAM`，見下方說明 |
| 螢幕顏色反相（紅變青） | `main.cpp` 的 `tft.invertDisplay(true)` 改成 `false` |
| 螢幕方向顛倒 | `tft.setRotation(1)` 改成 `3` |
| 螢幕畫面亂掉 | `tft.setSPISpeed(40000000)` 改成 `20000000` |
| CO₂ 一直顯示 `----` | SCD40 沒回應，檢查 G21/G47 是否接反、3.3V 與 GND |
| PM2.5 一直 `--` | 30 秒內是暖機；之後仍沒有就檢查 PMS 的 TX→G14 與 5V |
| 想看更詳細的錯誤訊息 | `platformio.ini` 的 `-DCORE_DEBUG_LEVEL=1` 改成 `5` |

### 關於 PSRAM 與開機迴圈

開發板模組是 ESP32-S3-N16R8（模組金屬殼上的型號），有 8 MB OPI PSRAM；測試 0 在 Arduino IDE 選 OPI PSRAM 時也讀到 16 MB Flash、8 MB PSRAM。但在 PlatformIO 加上 `qio_opi` 與 `BOARD_HAS_PSRAM` 後，主程式燒入會無聲重開機。

本專題的畫面緩衝只有約 35 KB，放內建 SRAM 就足夠，所以直接拿掉 PSRAM 設定解決。之後若要用鏡頭等需要 PSRAM 的功能，再另外研究正確的 PlatformIO 設定。
