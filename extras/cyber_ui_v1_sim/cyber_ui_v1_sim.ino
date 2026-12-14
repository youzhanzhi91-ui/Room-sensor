/*
 * ESP32 房間環境感測器 — 賽博龐克螢幕介面 v1（模擬數值版）
 * 板子：GOOUUU ESP32-S3-CAM V1.3
 * 螢幕：2.0 吋 ST7789 240x320，4 線 SPI，橫式 320x240
 *
 * 需要的程式庫（Arduino IDE → 程式庫管理員）：
 *   - Adafruit ST7735 and ST7789 Library
 *   - Adafruit GFX Library
 *
 * 這一版還沒接感測器，CO2 / 溫濕度 / PM 都是模擬值。
 * CO2 會在大約 3 分鐘內從 ~550 爬到 ~1300 ppm 再降回來，
 * 用來測試「OPEN WINDOW」警示。
 */

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

// ---------- 接線（依專題摘要） ----------
#define TFT_CS   42
#define TFT_DC   41
#define TFT_RST  40
#define TFT_MOSI 39   // 螢幕 SDA
#define TFT_SCLK 38   // 螢幕 SCL
// BL 直接接 3.3V，常亮

Adafruit_ST7789 tft(&SPI, TFT_CS, TFT_DC, TFT_RST);

// ---------- 配色 ----------
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
const uint16_t C_BG      = rgb565(0x07, 0x07, 0x0F);
const uint16_t C_CYAN    = rgb565(0x22, 0xE6, 0xF2);
const uint16_t C_MAGENTA = rgb565(0xFF, 0x2E, 0x88);
const uint16_t C_YELLOW  = rgb565(0xF5, 0xE1, 0x00);
const uint16_t C_DIM     = rgb565(0x10, 0x3A, 0x40);  // 暗青，用在格線/外框
const uint16_t C_GREY    = rgb565(0x60, 0x68, 0x78);

// ---------- 門檻 ----------
const int   CO2_FAIR  = 800;    // 以上變黃
const int   CO2_HIGH  = 1000;   // 以上變洋紅 + OPEN WINDOW
const float PM25_FAIR = 15.0;
const float PM25_HIGH = 30.0;   // 參考環境部日平均標準

// ---------- 曲線設定 ----------
// 實際：每 30 秒一點，120 點 = 1 小時。
// DEMO_FAST = true 時每秒一點，方便看曲線動起來。
const bool     DEMO_FAST         = true;
const uint32_t CHART_INTERVAL_MS = DEMO_FAST ? 1000 : 30000;
const int      HIST_N            = 120;
uint16_t co2Hist[HIST_N];
int histCount = 0;

// ---------- 版面座標 ----------
const int CO2_X = 4,   CO2_Y = 22,  CO2_W = 206, CO2_H = 100;
const int TH_X  = 214, TH_Y  = 22,  TH_W  = 102, TH_H  = 100;
const int PM_X  = 4,   PM_Y  = 126, PM_W  = 104, PM_H  = 110;
const int CH_X  = 112, CH_Y  = 126, CH_W  = 204, CH_H  = 110;
// 曲線繪圖區（扣掉標題列）
const int PLOT_X = CH_X + 4, PLOT_Y = CH_Y + 16, PLOT_W = CH_W - 8, PLOT_H = CH_H - 20;
GFXcanvas16 plot(PLOT_W, PLOT_H);   // 約 37 KB，畫在記憶體再一次推上螢幕，不閃
const int CO2_MIN_AXIS = 400, CO2_MAX_AXIS = 2000;

// ---------- 感測值 ----------
struct Reading {
  int   co2;
  float temp;
  float hum;
  float pm1, pm25, pm10;
} cur;

// ---------- 模擬 ----------
float noise(float amp) { return (random(-1000, 1001) / 1000.0f) * amp; }

void simulate(uint32_t ms) {
  float t = ms / 1000.0f;
  // 180 秒週期：550 ~ 1300 ppm
  cur.co2  = (int)(925 + 375 * sinf(t * 2 * PI / 180.0f - PI / 2) + noise(8));
  cur.temp = 25.2f + 0.6f * sinf(t / 90.0f) + noise(0.05f);
  cur.hum  = 56.0f + 6.0f * sinf(t / 70.0f) + noise(0.3f);
  static float pm = 12;
  pm += noise(1.2f);
  pm = constrain(pm, 3, 48);
  cur.pm25 = pm;
  cur.pm1  = pm * 0.7f;
  cur.pm10 = pm * 1.35f;
}

// ---------- 小工具 ----------
uint16_t co2Color(int v)   { return v >= CO2_HIGH ? C_MAGENTA : v >= CO2_FAIR ? C_YELLOW : C_CYAN; }
const char* co2Label(int v){ return v >= CO2_HIGH ? "HIGH" : v >= CO2_FAIR ? "FAIR" : "GOOD"; }
uint16_t pmColor(float v)  { return v > PM25_HIGH ? C_MAGENTA : v > PM25_FAIR ? C_YELLOW : C_CYAN; }

// 切角外框，賽博龐克常見的斜角面板
void panel(int x, int y, int w, int h, uint16_t c, const char* title) {
  const int k = 8;  // 切角大小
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

// ---------- 靜態部分 ----------
void drawFrame(uint16_t c) {
  panel(CO2_X, CO2_Y, CO2_W, CO2_H, c, "// CO2  ppm");
  panel(TH_X,  TH_Y,  TH_W,  TH_H,  c, "// CLIMATE");
  panel(PM_X,  PM_Y,  PM_W,  PM_H,  c, "// PM2.5 ug/m3");
  panel(CH_X,  CH_Y,  CH_W,  CH_H,  c, "// CO2 1H TREND");
}

void drawStatic() {
  tft.fillScreen(C_BG);
  drawFrame(C_DIM);
  // 右側小標
  tft.setTextSize(1);
  tft.setTextColor(C_GREY, C_BG);
  tft.setCursor(TH_X + 6, TH_Y + 18); tft.print("TEMP");
  tft.setCursor(TH_X + 6, TH_Y + 58); tft.print("HUMI");
  tft.setCursor(PM_X + 6, PM_Y + 72); tft.print("PM1 ");
  tft.setCursor(PM_X + 6, PM_Y + 88); tft.print("PM10");
}

// ---------- 標題列 / 警示 ----------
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
  tft.setTextColor(C_MAGENTA, C_BG);
  tft.print(" //SYS ONLINE");
  // 運作時間 T+hh:mm:ss
  uint32_t s = ms / 1000;
  char buf[20];
  snprintf(buf, sizeof(buf), "T+%02lu:%02lu:%02lu",
           (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  tft.setTextColor(C_YELLOW, C_BG);
  tft.setCursor(316 - 6 * strlen(buf), 5);
  tft.print(buf);
  tft.drawFastHLine(0, 17, 320, C_DIM);
}

// ---------- 動態數值 ----------
void drawCO2() {
  uint16_t c = co2Color(cur.co2);
  char buf[8];
  snprintf(buf, sizeof(buf), "%4d", cur.co2);
  tft.setTextSize(6);                    // 每字 36x48 px
  tft.setTextColor(c, C_BG);
  tft.setCursor(CO2_X + 12, CO2_Y + 22);
  tft.print(buf);

  // 狀態文字
  tft.setTextSize(2);
  tft.setTextColor(c, C_BG);
  tft.setCursor(CO2_X + CO2_W - 56, CO2_Y + 4);
  tft.print(co2Label(cur.co2));

  // 分段狀態條：400 ~ 2000 ppm，20 格
  const int segs = 20, bx = CO2_X + 10, by = CO2_Y + 76, bw = 8, bh = 12, gap = 1;
  int lit = map(constrain(cur.co2, CO2_MIN_AXIS, CO2_MAX_AXIS), CO2_MIN_AXIS, CO2_MAX_AXIS, 0, segs);
  for (int i = 0; i < segs; i++) {
    int segPpm = CO2_MIN_AXIS + (CO2_MAX_AXIS - CO2_MIN_AXIS) * (i + 1) / segs;
    uint16_t sc = i < lit ? co2Color(segPpm) : C_DIM;
    tft.fillRect(bx + i * (bw + gap), by, bw, bh, sc);
  }
}

void drawClimate() {
  char buf[12];
  tft.setTextSize(3);
  tft.setTextColor(C_YELLOW, C_BG);
  snprintf(buf, sizeof(buf), "%4.1f", cur.temp);
  tft.setCursor(TH_X + 6, TH_Y + 30); tft.print(buf);
  tft.setTextSize(1); tft.print(" C");

  tft.setTextSize(3);
  tft.setTextColor(C_CYAN, C_BG);
  snprintf(buf, sizeof(buf), "%4.1f", cur.hum);
  tft.setCursor(TH_X + 6, TH_Y + 70); tft.print(buf);
  tft.setTextSize(1); tft.print(" %");
}

void drawPM() {
  char buf[12];
  uint16_t c = pmColor(cur.pm25);
  tft.setTextSize(4);
  tft.setTextColor(c, C_BG);
  snprintf(buf, sizeof(buf), "%3d", (int)roundf(cur.pm25));
  tft.setCursor(PM_X + 14, PM_Y + 24); tft.print(buf);

  tft.setTextSize(1);
  tft.setTextColor(C_CYAN, C_BG);
  snprintf(buf, sizeof(buf), "%4d", (int)roundf(cur.pm1));
  tft.setCursor(PM_X + 40, PM_Y + 72); tft.print(buf);
  snprintf(buf, sizeof(buf), "%4d", (int)roundf(cur.pm10));
  tft.setCursor(PM_X + 40, PM_Y + 88); tft.print(buf);
}

// ---------- 曲線 ----------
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
  // 格線：每 400 ppm 一條
  for (int p = 800; p < CO2_MAX_AXIS; p += 400) {
    int y = ppmToY(p);
    for (int x = 0; x < PLOT_W; x += 4) plot.drawPixel(x, y, C_DIM);
  }
  // 1000 ppm 警戒線
  int yh = ppmToY(CO2_HIGH);
  for (int x = 0; x < PLOT_W; x += 6) plot.drawFastHLine(x, yh, 3, C_MAGENTA);

  // 曲線（新資料靠右）
  if (histCount > 1) {
    int offset = HIST_N - histCount;
    for (int i = 1; i < histCount; i++) {
      int x0 = (offset + i - 1) * (PLOT_W - 1) / (HIST_N - 1);
      int x1 = (offset + i)     * (PLOT_W - 1) / (HIST_N - 1);
      int y0 = ppmToY(co2Hist[i - 1]);
      int y1 = ppmToY(co2Hist[i]);
      uint16_t c = co2Color(co2Hist[i]);
      plot.drawLine(x0, y0, x1, y1, c);
      plot.drawLine(x0, y0 + 1, x1, y1 + 1, c);   // 加粗一點
    }
  }
  // 刻度字
  plot.setTextSize(1);
  plot.setTextColor(C_GREY);
  plot.setCursor(1, ppmToY(1600) - 9); plot.print("1600");
  plot.setTextColor(C_MAGENTA);
  plot.setCursor(1, yh - 9); plot.print("1000");

  tft.drawRGBBitmap(PLOT_X, PLOT_Y, plot.getBuffer(), PLOT_W, PLOT_H);
}

// ---------- 主程式 ----------
uint32_t lastSensor = 0, lastChart = 0, lastBlink = 0;
bool blinkOn = false, wasAlert = false;

void setup() {
  Serial.begin(115200);
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.init(240, 320);           // ST7789 原生 240x320
  tft.setSPISpeed(40000000);
  tft.setRotation(1);           // 橫式 320x240；上下顛倒就改成 3
  // tft.invertDisplay(false);  // 若顏色反相（底變白）就打開這行

  randomSeed(esp_random());
  drawStatic();

  // 先灌一段假的歷史，開機就看得到曲線
  for (int i = 0; i < HIST_N; i++) {
    simulate((uint32_t)i * CHART_INTERVAL_MS);
    pushHistory(cur.co2);
  }
  simulate(millis());
  drawCO2(); drawClimate(); drawPM(); drawChart();
  drawHeader(false, false, millis());
}

void loop() {
  uint32_t now = millis();

  // 每秒更新數值（之後換成真的感測器讀值）
  if (now - lastSensor >= 1000) {
    lastSensor = now;
    simulate(now);
    drawCO2(); drawClimate(); drawPM();
    if (!(cur.co2 >= CO2_HIGH)) drawHeader(false, false, now);
    Serial.printf("CO2=%d T=%.1f H=%.1f PM2.5=%.1f\n", cur.co2, cur.temp, cur.hum, cur.pm25);
  }

  if (now - lastChart >= CHART_INTERVAL_MS) {
    lastChart = now;
    pushHistory(cur.co2);
    drawChart();
  }

  // 警示：外框洋紅 + 標題列閃 OPEN WINDOW（每 500 ms 切換）
  bool alert = cur.co2 >= CO2_HIGH;
  if (alert && now - lastBlink >= 500) {
    lastBlink = now;
    blinkOn = !blinkOn;
    drawHeader(true, blinkOn, now);
    drawFrame(blinkOn ? C_MAGENTA : C_DIM);
  }
  if (!alert && wasAlert) {           // 剛解除警示：恢復外框和標題列
    tft.fillRect(0, 0, 320, 18, C_BG);
    drawFrame(C_DIM);
    drawHeader(false, false, now);
  }
  wasAlert = alert;
}
