// 測試 1：點亮 2.0 吋 ST7789（240x320）螢幕
// 需要的函式庫（Arduino 函式庫管理員搜尋安裝）：
//   Adafruit ST7735 and ST7789 Library（會一併要求安裝 Adafruit GFX Library，選全部安裝）
//
// 接線（和專題摘要一致）：
//   螢幕 SCL(SCK) → G38    螢幕 SDA(MOSI) → G39
//   螢幕 RST      → G40    螢幕 DC        → G41
//   螢幕 CS       → G42    螢幕 BL、VCC   → 3.3V    GND → GND
//
// 預期結果：依序全螢幕紅、綠、藍，然後深色底上出現霓虹青外框和文字。

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

#define TFT_SCK  38
#define TFT_MOSI 39
#define TFT_RST  40
#define TFT_DC   41
#define TFT_CS   42

Adafruit_ST7789 tft = Adafruit_ST7789(&SPI, TFT_CS, TFT_DC, TFT_RST);

// 把 #RRGGBB 轉成螢幕用的 16 位元顏色
uint16_t rgb(uint32_t hex) {
  return tft.color565((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("測試 1：螢幕");

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);   // 螢幕不用 MISO
  tft.init(240, 320);                          // 2.0 吋 240x320
  tft.setSPISpeed(40000000);                   // 畫面亂掉時改成 20000000
  tft.setRotation(1);                          // 1 = 橫式 320x240；方向反了改成 3

  // 如果下面三個顏色看起來不對（例如紅變青），把這行改成 true 或 false 再試
  tft.invertDisplay(true);

  tft.fillScreen(ST77XX_RED);   Serial.println("紅"); delay(800);
  tft.fillScreen(ST77XX_GREEN); Serial.println("綠"); delay(800);
  tft.fillScreen(ST77XX_BLUE);  Serial.println("藍"); delay(800);

  uint16_t bg = rgb(0x07070F), cyan = rgb(0x22E6F2), magenta = rgb(0xFF2E88), yellow = rgb(0xF5E100);
  tft.fillScreen(bg);
  tft.drawRect(0, 0, tft.width(), tft.height(), cyan);
  tft.drawRect(2, 2, tft.width() - 4, tft.height() - 4, magenta);

  tft.setTextColor(cyan);    tft.setTextSize(3); tft.setCursor(16, 20);  tft.print("CO2 0842");
  tft.setTextColor(yellow);  tft.setTextSize(2); tft.setCursor(16, 70);  tft.print("TEMP 25.3C");
  tft.setTextColor(yellow);  tft.setTextSize(2); tft.setCursor(16, 100); tft.print("HUM  58%");
  tft.setTextColor(magenta); tft.setTextSize(2); tft.setCursor(16, 130); tft.print("PM2.5 12");
  tft.setTextColor(cyan);    tft.setTextSize(1); tft.setCursor(16, 200); tft.print("SCREEN TEST OK");

  Serial.printf("畫面大小 %d x %d\n", tft.width(), tft.height());
}

void loop() {
  // 右下角小方塊閃爍，確認程式在跑
  static bool on = false;
  on = !on;
  tft.fillRect(tft.width() - 20, tft.height() - 20, 10, 10, on ? rgb(0xFF2E88) : rgb(0x07070F));
  delay(500);
}
