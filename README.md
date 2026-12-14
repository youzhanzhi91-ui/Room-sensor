# ESP32 房間環境感測器（Cyberpunk Room Monitor）

用 ESP32-S3 做的房間空氣品質監測器：量測 **CO₂、溫度、濕度、PM1.0 / PM2.5 / PM10**，在 2.0 吋 IPS 螢幕上用賽博龐克風格介面即時顯示，CO₂ 過高時會閃爍「OPEN WINDOW」提醒通風。

![實機照片：CO₂ 1062 ppm 觸發 OPEN WINDOW 警示](photos/01_finished_open_window_alert.jpg)

## 功能

- **CO₂ 大字顯示**：依濃度變色（< 800 ppm 青色 GOOD、800–999 黃色 FAIR、≥ 1000 洋紅 HIGH），下方 20 格狀態條
- **溫度、濕度**：由 SCD40 同時量測
- **PM2.5（含 PM1.0、PM10）**：PMS5003 雷射粉塵感測器，開機 30 秒暖機倒數
- **CO₂ 一小時趨勢圖**：每 30 秒記一點，共 120 點，1000 ppm 警戒線
- **通風警示**：CO₂ ≥ 1000 ppm 時，標題列與外框以洋紅色閃爍「>> OPEN WINDOW <<」
- **感測器斷線偵測**：資料過期時數字變成 `----`，Serial 印出檢查提示
- 感測器都直接用指令／封包讀取，**不需要額外的感測器程式庫**

## 硬體

| 零件 | 規格 | 介面 |
|---|---|---|
| 開發板 | GOOUUU ESP32-S3-CAM V1.3，模組 ESP32-S3-N16R8（Flash 16 MB、OPI PSRAM 8 MB） | – |
| 螢幕 | 2.0 吋 IPS，ST7789，240×320 | SPI |
| CO₂／溫濕度 | Sensirion SCD40 模組 | I2C（0x62） |
| 粉塵 | Plantower PMS5003 ＋ 轉接板 | UART 9600 |
| 其他 | 830 孔麵包板 ×2、杜邦線 | – |

### 材料成本

| 項目 | 數量／明細 | 金額（新台幣） |
|---|---|---:|
| ESP32-S3-CAM 開發板（GOOUUU V1.3） | 1 | 350 |
| 2.0 吋 ST7789 顯示模組 | 1 | 155 |
| SCD40 模組 | 1 | 580 |
| PMS5003 ＋ 轉接板 | 1 | 660 |
| 830 孔麵包板 | 50 × 2 | 100 |
| 杜邦線 | 45 ＋ 43 ＋ 40 | 128 |
| **合計** | | **1,973** |

## 接線

| 元件 | 腳位 | 開發板 |
|---|---|---|
| 螢幕 | SCL（SCK） | G38 |
| 螢幕 | SDA（MOSI） | G39 |
| 螢幕 | RST | G40 |
| 螢幕 | DC | G41 |
| 螢幕 | CS | G42 |
| 螢幕 | VCC、BL | 3.3V |
| SCD40 | SDA | G21 |
| SCD40 | SCL | G47 |
| SCD40 | VDD | 3.3V |
| PMS5003 | TX | G14 |
| PMS5003 | VCC | **5V** |
| 全部 | GND | GND（共地） |

⚠️ G38/G39/G40 和板上 microSD 卡座共用，**不要插記憶卡**。完整說明見 [docs/wiring.md](docs/wiring.md)。

## 快速開始

1. 安裝 [VS Code](https://code.visualstudio.com/) 與 PlatformIO IDE 擴充套件
2. 用 VS Code 開啟這個資料夾（PlatformIO 會自動下載平台與程式庫）
3. USB 線插開發板上標示 **TTL** 的 Type-C 孔
4. 按 PlatformIO 的 **Upload**，再開 **Serial Monitor**（115200）

詳細步驟與常見問題見 [docs/build-and-flash.md](docs/build-and-flash.md)。

## 專案結構

```
.
├── platformio.ini          # PlatformIO 設定（主程式）
├── src/
│   └── main.cpp            # 主程式：感測器讀取 + 賽博龐克介面
├── bringup/                # 零件到貨測試（Arduino IDE 草稿碼）
│   ├── CHECKLIST.md        #   到貨檢查清單
│   ├── test0_board_info/   #   讀 Flash / PSRAM 大小
│   ├── test1_screen/       #   點亮螢幕
│   ├── test2_scd40/        #   SCD40 讀值
│   └── test3_pms5003/      #   PMS5003 讀值
├── extras/
│   └── cyber_ui_v1_sim/    # 第一版介面（模擬數值，不用接感測器）
├── photos/                 # 實機照片（成品、接線、開發板、成本筆記）
└── docs/
    ├── report.md           # 專題報告
    ├── wiring.md           # 接線與腳位說明
    ├── build-and-flash.md  # 建置、燒錄、除錯
    └── images/             # Serial 截圖
```

## 判讀參考

- CO₂：室外約 420 ppm；超過 1000 ppm 建議通風
- PM2.5：參考環境部日平均標準 30 µg/m³
- 本裝置僅供日常參考，**不能取代一氧化碳或瓦斯警報器**

## 未來規劃

- [ ] Wi-Fi 手機網頁即時查看
- [ ] 歷史資料記錄與長期曲線
- [ ] 通知（LINE / Telegram 等）
- [ ] 外殼設計

## 專題報告

完整的設計動機、架構、測試過程與問題排除紀錄：[docs/report.md](docs/report.md)

## 授權

[MIT License](LICENSE)
