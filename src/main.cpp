/*
 * ESP32 房間環境感測器 — 賽博龐克螢幕介面 v2（真實感測器版）
 * 板子：GOOUUU ESP32-S3-CAM V1.3（PlatformIO：esp32-s3-devkitc-1）
 * 螢幕：2.0 吋 ST7789 240x320，4 線 SPI，橫式 320x240
 * 感測器：SCD40（I2C）、PMS5003（UART 9600）
 *
 * 腳位與讀法沿用到貨檢查 test1～test3（已驗證可用）。
 * 注意：螢幕用的 G38/G39/G40 和板上 microSD 卡座共用，
 *       不插記憶卡、程式不開 SD 就沒問題。
 */

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

// ---------- 接線 ----------
#define TFT_SCK   38   // 螢幕 SCL
#define TFT_MOSI  39   // 螢幕 SDA
#define TFT_RST   40
#define TFT_DC    41
#define TFT_CS    42
#define I2C_SDA   21   // SCD40
#define I2C_SCL   47
#define PMS_RX    14   // 接 PMS5003 的 TX

#define SCD40_ADDR 0x62

Adafruit_ST7789 tft(&SPI, TFT_CS, TFT_DC, TFT_RST);
HardwareSerial PMS(1);

// ---------- 配色 ----------
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
const uint16_t C_BG      = rgb565(0x07, 0x07, 0x0F);
const uint16_t C_CYAN    = rgb565(0x22, 0xE6, 0xF2);
const uint16_t C_MAGENTA = rgb565(0xFF, 0x2E, 0x88);
const uint16_t C_YELLOW  = rgb565(0xF5, 0xE1, 0x00);
const uint16_t C_DIM     = rgb565(0x10, 0x3A, 0x40);  // 暗青，格線/外框
const uint16_t C_GREY    = rgb565(0x60, 0x68, 0x78);

// ---------- 門檻 ----------
const int   CO2_FAIR  = 800;    // 以上變黃
const int   CO2_HIGH  = 1000;   // 以上變洋紅 + OPEN WINDOW
const float PM25_FAIR = 15.0;
const float PM25_HIGH = 30.0;   // 參考環境部日平均標準

// ---------- 時間設定 ----------
const uint32_t PMS_WARMUP_MS     = 30000;  // PMS5003 開機暖機
const uint32_t SCD_STALE_MS      = 20000;  // SCD40 超過這麼久沒新資料就顯示 ----
const uint32_t PMS_STALE_MS      = 10000;  // PMS5003 超過這麼久沒資料就顯示 --
const uint32_t CHART_INTERVAL_MS = 30000;  // 每 30 秒記一點，120 點 = 1 小時
const int      HIST_N            = 120;

// ---------- 版面座標 ----------
const int CO2_X = 4,   CO2_Y = 22,  CO2_W = 206, CO2_H = 100;
const int TH_X  = 214, TH_Y  = 22,  TH_W  = 102, TH_H  = 100;
const int PM_X  = 4,   PM_Y  = 126, PM_W  = 104, PM_H  = 110;
const int CH_X  = 112, CH_Y  = 126, CH_W  = 204, CH_H  = 110;
const int PLOT_X = CH_X + 4, PLOT_Y = CH_Y + 16, PLOT_W = CH_W - 8, PLOT_H = CH_H - 20;
GFXcanvas16 plot(PLOT_W, PLOT_H);   // 約 35 KB，先畫在記憶體再推上螢幕，不閃
const int CO2_MIN_AXIS = 400, CO2_MAX_AXIS = 2000;

uint16_t co2Hist[HIST_N];
int histCount = 0;

// ---------- 感測值 ----------
struct Reading {
  int   co2 = 0;
  float temp = 0, hum = 0;
  int   pm1 = 0, pm25 = 0, pm10 = 0;
  bool  scdValid = false;      // 有沒有一筆可用的 SCD40 資料
  bool  pmsValid = false;      // 有沒有一筆可用的 PMS 資料（且已過暖機）
  uint32_t scdAt = 0, pmsAt = 0;
} cur;

// ======================= SCD40（同 test2 的讀法） =======================
uint8_t crc8(const uint8_t *data, int len) {
  uint8_t crc = 0xFF;
  for (int i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : (crc << 1);
  }
  return crc;
}

bool scdCmd(uint16_t cmd) {
  Wire.beginTransmission(SCD40_ADDR);
  Wire.write(cmd >> 8);
  Wire.write(cmd & 0xFF);
  return Wire.endTransmission() == 0;
}

bool scdReadWords(uint16_t *out, int n) {
  int bytes = n * 3;
  if (Wire.requestFrom(SCD40_ADDR, bytes) != bytes) return false;
  for (int i = 0; i < n; i++) {
    uint8_t d[2] = {(uint8_t)Wire.read(), (uint8_t)Wire.read()};
    uint8_t c = Wire.read();
    if (crc8(d, 2) != c) return false;
    out[i] = (d[0] << 8) | d[1];
  }
  return true;
}

void scdBegin() {
  Wire.begin(I2C_SDA, I2C_SCL, 100000);
  scdCmd(0x3F86);          // 停止上次可能還在跑的量測
  delay(500);
  if (scdCmd(0x21B1)) Serial.println("SCD40 開始量測（約 5 秒一筆）");
  else                Serial.println("SCD40 沒回應：檢查 G21/G47 接線");
}

// 每秒呼叫一次；有新資料回傳 true
bool scdPoll(uint32_t now) {
  uint16_t status;
  if (!scdCmd(0xE4B8)) return false;
  delay(1);
  if (!scdReadWords(&status, 1)) return false;
  if ((status & 0x07FF) == 0) return false;   // 還沒好

  uint16_t w[3];
  if (!scdCmd(0xEC05)) return false;
  delay(1);
  if (!scdReadWords(w, 3)) { Serial.println("SCD40 CRC 錯誤"); return false; }

  cur.co2  = w[0];
  cur.temp = -45.0f + 175.0f * w[1] / 65535.0f;
  cur.hum  = 100.0f * w[2] / 65535.0f;
  cur.scdValid = true;
  cur.scdAt = now;
  return true;
}

// ======================= PMS5003（同 test3 的讀法） =======================
uint8_t pmsBuf[32];

bool pmsReadFrame() {
  while (PMS.available()) {
    if (PMS.peek() != 0x42) { PMS.read(); continue; }
    if (PMS.available() < 32) return false;   // 等整包到齊
    PMS.readBytes(pmsBuf, 32);
    if (pmsBuf[1] != 0x4D) return false;
    uint16_t sum = 0;
    for (int i = 0; i < 30; i++) sum += pmsBuf[i];
    if (sum != ((pmsBuf[30] << 8) | pmsBuf[31])) return false;
    return true;
  }
  return false;
}

uint16_t pmsWord(int i) { return (pmsBuf[i] << 8) | pmsBuf[i + 1]; }

// 每圈 loop 呼叫；有新資料回傳 true
bool pmsPoll(uint32_t now) {
  bool got = false;
  while (pmsReadFrame()) {           // 一次把累積的包讀完，留最新那筆
    cur.pm1  = pmsWord(10);           // 大氣環境值
    cur.pm25 = pmsWord(12);
    cur.pm10 = pmsWord(14);
    cur.pmsAt = now;
    got = true;
  }
  if (got && now >= PMS_WARMUP_MS) cur.pmsValid = true;
  return got;
}

// ======================= 畫面 =======================
uint16_t co2Color(int v)    { return v >= CO2_HIGH ? C_MAGENTA : v >= CO2_FAIR ? C_YELLOW : C_CYAN; }
const char* co2Label(int v) { return v >= CO2_HIGH ? "HIGH" : v >= CO2_FAIR ? "FAIR" : "GOOD"; }
uint16_t pmColor(float v)   { return v > PM25_HIGH ? C_MAGENTA : v > PM25_FAIR ? C_YELLOW : C_CYAN; }

// 切角外框
void panel(int x, int y, int w, int h, uint16_t c, const char* title) {
  const int k = 8;
  tft.drawFastHLine(x, y, w - k, c);
  tft.drawLine(x + w - k, y, x + w - 1, y + k, c);
  tft.drawFastVLine(x + w - 1, y + k, h - k, c);
  tft.drawFastHLine(x + k, y + h - 1, w - k, c);
  tft.drawLine(x, y + h - 1 - k, x + k, y + h - 1, c);
  tft.drawFastVLine(x, y, h - k, c);
  if (title) {
    tft.setTextSize(1);
    tft.setTextColor(c, C_BG);
    tft.setCursor(x + 5, y + 4);
    tft.print(title);
  }
}

void drawFrame(uint16_t c) {
  panel(CO2_X, CO2_Y, CO2_W, CO2_H, c, "// CO2  ppm");
  panel(TH_X,  TH_Y,  TH_W,  TH_H,  c, "// CLIMATE");
  panel(PM_X,  PM_Y,  PM_W,  PM_H,  c, "// PM2.5 ug/m3");
  panel(CH_X,  CH_Y,  CH_W,  CH_H,  c, "// CO2 1H TREND");
}

void drawStatic() {
  tft.fillScreen(C_BG);
  drawFrame(C_DIM);
  tft.setTextSize(1);
  tft.setTextColor(C_GREY, C_BG);
  tft.setCursor(TH_X + 6, TH_Y + 18); tft.print("TEMP");
  tft.setCursor(TH_X + 6, TH_Y + 58); tft.print("HUMI");
  tft.setCursor(PM_X + 6, PM_Y + 72); tft.print("PM1 ");
  tft.setCursor(PM_X + 6, PM_Y + 88); tft.print("PM10");
}

void drawHeader(bool alert, bool blinkOn, uint32_t ms) {
  if (alert) {
    uint16_t bg = blinkOn ? C_MAGENTA : C_BG;
    uint16_t fg = blinkOn ? C_BG : C_MAGENTA;
    tft.fillRect(0, 0, 320, 18, bg);
    tft.setTextSize(2);
    tft.setTextColor(fg, bg);
    tft.setCursor(52, 2);
    tft.print(">> OPEN WINDOW <<");
    return;
  }
  tft.setTextSize(1);
  tft.setTextColor(C_CYAN, C_BG);
  tft.setCursor(4, 5);
  tft.print("ROOM.ENV");
  // 狀態：任一感測器沒資料就顯示 SENSOR WAIT
  bool ok = cur.scdValid && cur.pmsValid;
  tft.setTextColor(ok ? C_MAGENTA : C_YELLOW, C_BG);
  tft.print(ok ? " //SYS ONLINE " : " //SENSOR WAIT");
  uint32_t s = ms / 1000;
  char buf[20];
  snprintf(buf, sizeof(buf), "T+%02lu:%02lu:%02lu",
           (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  tft.setTextColor(C_YELLOW, C_BG);
  tft.setCursor(316 - 6 * strlen(buf), 5);
  tft.print(buf);
  tft.drawFastHLine(0, 17, 320, C_DIM);
}

void drawCO2() {
  char buf[8];
  uint16_t c = cur.scdValid ? co2Color(cur.co2) : C_GREY;
  if (cur.scdValid) snprintf(buf, sizeof(buf), "%4d", cur.co2);
  else              snprintf(buf, sizeof(buf), "----");
  tft.setTextSize(6);
  tft.setTextColor(c, C_BG);
  tft.setCursor(CO2_X + 12, CO2_Y + 22);
  tft.print(buf);

  tft.setTextSize(2);
  tft.setTextColor(c, C_BG);
  tft.setCursor(CO2_X + CO2_W - 56, CO2_Y + 4);
  tft.print(cur.scdValid ? co2Label(cur.co2) : "WAIT");

  const int segs = 20, bx = CO2_X + 10, by = CO2_Y + 76, bw = 8, bh = 12, gap = 1;
  int lit = cur.scdValid
    ? map(constrain(cur.co2, CO2_MIN_AXIS, CO2_MAX_AXIS), CO2_MIN_AXIS, CO2_MAX_AXIS, 0, segs) : 0;
  for (int i = 0; i < segs; i++) {
    int segPpm = CO2_MIN_AXIS + (CO2_MAX_AXIS - CO2_MIN_AXIS) * (i + 1) / segs;
    tft.fillRect(bx + i * (bw + gap), by, bw, bh, i < lit ? co2Color(segPpm) : C_DIM);
  }
}

void drawClimate() {
  char buf[12];
  tft.setTextSize(3);
  tft.setTextColor(cur.scdValid ? C_YELLOW : C_GREY, C_BG);
  if (cur.scdValid) snprintf(buf, sizeof(buf), "%4.1f", cur.temp); else snprintf(buf, sizeof(buf), "--.-");
  tft.setCursor(TH_X + 6, TH_Y + 30); tft.print(buf);
  tft.setTextSize(1); tft.print(" C");

  tft.setTextSize(3);
  tft.setTextColor(cur.scdValid ? C_CYAN : C_GREY, C_BG);
  if (cur.scdValid) snprintf(buf, sizeof(buf), "%4.1f", cur.hum); else snprintf(buf, sizeof(buf), "--.-");
  tft.setCursor(TH_X + 6, TH_Y + 70); tft.print(buf);
  tft.setTextSize(1); tft.print(" %");
}

void drawPM(uint32_t now) {
  char buf[12];
  tft.setTextSize(4);
  if (cur.pmsValid) {
    tft.setTextColor(pmColor(cur.pm25), C_BG);
    snprintf(buf, sizeof(buf), "%3d", cur.pm25);
  } else {
    tft.setTextColor(C_GREY, C_BG);
    snprintf(buf, sizeof(buf), " --");
  }
  tft.setCursor(PM_X + 14, PM_Y + 24); tft.print(buf);

  tft.setTextSize(1);
  tft.setTextColor(C_CYAN, C_BG);
  if (cur.pmsValid) snprintf(buf, sizeof(buf), "%4d", cur.pm1); else snprintf(buf, sizeof(buf), "  --");
  tft.setCursor(PM_X + 40, PM_Y + 72); tft.print(buf);
  if (cur.pmsValid) snprintf(buf, sizeof(buf), "%4d", cur.pm10); else snprintf(buf, sizeof(buf), "  --");
  tft.setCursor(PM_X + 40, PM_Y + 88); tft.print(buf);

  // 暖機倒數
  tft.setCursor(PM_X + 6, PM_Y + 100);
  if (now < PMS_WARMUP_MS) {
    tft.setTextColor(C_YELLOW, C_BG);
    snprintf(buf, sizeof(buf), "WARMUP %2lus", (unsigned long)((PMS_WARMUP_MS - now) / 1000 + 1));
  } else {
    snprintf(buf, sizeof(buf), "           ");
  }
  tft.print(buf);
}

int ppmToY(int v) {
  v = constrain(v, CO2_MIN_AXIS, CO2_MAX_AXIS);
  return PLOT_H - 1 - (long)(v - CO2_MIN_AXIS) * (PLOT_H - 1) / (CO2_MAX_AXIS - CO2_MIN_AXIS);
}

void pushHistory(int v) {
  if (histCount < HIST_N) {
    co2Hist[histCount++] = v;
  } else {
    memmove(co2Hist, co2Hist + 1, (HIST_N - 1) * sizeof(co2Hist[0]));
    co2Hist[HIST_N - 1] = v;
  }
}

void drawChart() {
  plot.fillScreen(C_BG);
  for (int p = 800; p < CO2_MAX_AXIS; p += 400) {
    int y = ppmToY(p);
    for (int x = 0; x < PLOT_W; x += 4) plot.drawPixel(x, y, C_DIM);
  }
  int yh = ppmToY(CO2_HIGH);
  for (int x = 0; x < PLOT_W; x += 6) plot.drawFastHLine(x, yh, 3, C_MAGENTA);

  if (histCount > 1) {
    int offset = HIST_N - histCount;   // 資料不滿一小時時靠右畫
    for (int i = 1; i < histCount; i++) {
      int x0 = (offset + i - 1) * (PLOT_W - 1) / (HIST_N - 1);
      int x1 = (offset + i)     * (PLOT_W - 1) / (HIST_N - 1);
      int y0 = ppmToY(co2Hist[i - 1]);
      int y1 = ppmToY(co2Hist[i]);
      uint16_t c = co2Color(co2Hist[i]);
      plot.drawLine(x0, y0, x1, y1, c);
      plot.drawLine(x0, y0 + 1, x1, y1 + 1, c);
    }
  } else {
    plot.setTextSize(1);
    plot.setTextColor(C_GREY);
    plot.setCursor(PLOT_W / 2 - 39, PLOT_H / 2 + 10);
    plot.print("COLLECTING...");
  }
  plot.setTextSize(1);
  plot.setTextColor(C_GREY);
  plot.setCursor(1, ppmToY(1600) - 9); plot.print("1600");
  plot.setTextColor(C_MAGENTA);
  plot.setCursor(1, yh - 9); plot.print("1000");

  tft.drawRGBBitmap(PLOT_X, PLOT_Y, plot.getBuffer(), PLOT_W, PLOT_H);
}

// ======================= 主程式 =======================
uint32_t lastTick = 0, lastChart = 0, lastBlink = 0;
bool blinkOn = false, wasAlert = false;

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("cyber_ui_v2 啟動");

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  tft.init(240, 320);
  tft.setSPISpeed(40000000);    // 畫面亂掉時改成 20000000
  tft.setRotation(1);           // 橫式；上下顛倒改成 3
  tft.invertDisplay(true);      // 和 test1 一樣；顏色反相就改成 false

  drawStatic();
  drawCO2(); drawClimate(); drawPM(0); drawChart();
  drawHeader(false, false, 0);

  scdBegin();
  PMS.begin(9600, SERIAL_8N1, PMS_RX, -1);
}

void loop() {
  uint32_t now = millis();

  pmsPoll(now);   // UART 隨時有資料，每圈都讀

  // 每秒：問 SCD40、檢查資料是否過期、刷新數字
  if (now - lastTick >= 1000) {
    lastTick = now;
    bool newScd = scdPoll(now);

    if (cur.scdValid && now - cur.scdAt > SCD_STALE_MS) {
      cur.scdValid = false;
      Serial.println("SCD40 太久沒資料，檢查接線");
    }
    if (cur.pmsValid && now - cur.pmsAt > PMS_STALE_MS) {
      cur.pmsValid = false;
      Serial.println("PMS5003 太久沒資料，檢查 TX→G14 和 5V");
    }

    drawCO2(); drawClimate(); drawPM(now);
    if (!(cur.scdValid && cur.co2 >= CO2_HIGH)) drawHeader(false, false, now);

    if (newScd) {
      Serial.printf("CO2=%d T=%.1f H=%.1f | PM1=%d PM2.5=%d PM10=%d%s\n",
                    cur.co2, cur.temp, cur.hum, cur.pm1, cur.pm25, cur.pm10,
                    cur.pmsValid ? "" : " (PMS 暖機/無資料)");
      // 第一筆 CO2 進來就先畫一點，不用等 30 秒
      if (histCount == 0) { pushHistory(cur.co2); lastChart = now; drawChart(); }
    }
  }

  if (now - lastChart >= CHART_INTERVAL_MS && cur.scdValid) {
    lastChart = now;
    pushHistory(cur.co2);
    drawChart();
  }

  // 警示：外框洋紅 + 標題列閃 OPEN WINDOW
  bool alert = cur.scdValid && cur.co2 >= CO2_HIGH;
  if (alert && now - lastBlink >= 500) {
    lastBlink = now;
    blinkOn = !blinkOn;
    drawHeader(true, blinkOn, now);
    drawFrame(blinkOn ? C_MAGENTA : C_DIM);
  }
  if (!alert && wasAlert) {
    tft.fillRect(0, 0, 320, 18, C_BG);
    drawFrame(C_DIM);
    drawHeader(false, false, now);
  }
  wasAlert = alert;
}
