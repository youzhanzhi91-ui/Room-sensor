# 接線與腳位說明

## 腳位總表

| 元件 | 元件腳位 | 開發板 GPIO | 介面 | 備註 |
|---|---|---|---|---|
| ST7789 螢幕 | SCL（SCK） | G38 | SPI 時脈 | 與 SD 卡 CMD 共用 |
| ST7789 螢幕 | SDA（MOSI） | G39 | SPI 資料 | 與 SD 卡 CLK 共用 |
| ST7789 螢幕 | RST（RES） | G40 | 重置 | 與 SD 卡 D0 共用 |
| ST7789 螢幕 | DC | G41 | 資料/指令選擇 | |
| ST7789 螢幕 | CS | G42 | 片選 | |
| ST7789 螢幕 | BL | 3.3V | 背光常亮 | |
| ST7789 螢幕 | VCC | 3.3V | | |
| SCD40 | SDA | G21 | I2C 資料 | 位址 0x62 |
| SCD40 | SCL | G47 | I2C 時脈 | 100 kHz |
| SCD40 | VDD | 3.3V | | |
| PMS5003 | TX | G14 | UART1 RX | 9600 8N1 |
| PMS5003 | VCC | 5V | | 風扇需要 5V |
| PMS5003 | RX、SET、RESET | 不接 | | |
| 全部 | GND | GND | | 必須共地 |

注意：螢幕上的「SDA / SCL」字樣其實是 SPI 訊號，**不能**和 SCD40 的 I2C 接在一起。

## 接線示意

```mermaid
flowchart LR
    USB["USB-C（TTL 孔）"] --> ESP["ESP32-S3-CAM<br/>GOOUUU V1.3"]
    ESP -- "SPI：G38 SCK / G39 MOSI<br/>G40 RST / G41 DC / G42 CS" --> TFT["ST7789 2.0 吋螢幕"]
    ESP -- "I2C：G21 SDA / G47 SCL" --> SCD["SCD40<br/>CO₂ / 溫度 / 濕度"]
    PMS["PMS5003<br/>PM1.0 / 2.5 / 10"] -- "UART TX → G14" --> ESP
    ESP -. "3.3V" .-> TFT
    ESP -. "3.3V" .-> SCD
    ESP -. "5V" .-> PMS
```

![實際接線](../photos/02_wiring_overview.jpg)

## 電源

- 開發板的 3V3 與 GND 各只有一支針，先接到麵包板電源軌再分給螢幕和 SCD40。
- 兩塊麵包板都有用到電時，要用短線把兩邊的 GND 軌接起來。
- PMS5003 的 5V 直接從開發板 5V 腳拉線，**不要經過 3.3V 電源軌**，避免插錯。
- 實測：USB 插 TTL 孔時，板子的 5V 腳足以推動 PMS5003。

## 腳位選擇考量

這塊板子很多 GPIO 已被鏡頭、PSRAM、USB 佔用，下表是選腳時避開的部分（資料來源為同款相容板 Keyestudio 文件，並經實機驗證可用）：

| 功能 | 已佔用的 GPIO |
|---|---|
| 鏡頭 | 4–13、15–18 |
| microSD（1-bit） | 38（CMD）、39（CLK）、40（D0） |
| Flash / OPI PSRAM（模組內部） | 26–37 |
| USB（OTG 孔） | 19、20 |
| 燒錄 / Serial（TTL 孔） | 43（TX）、44（RX） |

螢幕刻意共用 SD 卡的 38/39/40：本專題不用 SD 卡、也不用鏡頭，剩下可用的腳不多，共用 SD 腳是最省腳位的做法。**代價是不能插記憶卡**。

## 擺放注意

- SCD40 與 ESP32 拉開約 10 cm，避免板子的熱讓溫度偏高。
- PMS5003 的進出風口不能擋住；加濕器水霧、煮飯蒸氣會讓讀數偏高。
- SCD40 的自動校正（ASC）需要定期接觸新鮮空氣，約每週徹底通風一次。
