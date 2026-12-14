// 測試 2：SCD40（CO2、溫度、濕度），I2C
// 不需要另裝函式庫，直接用指令讀（避免函式庫版本差異）。
//
// 接線：
//   SCD40 SDA → G21    SCD40 SCL → G47
//   SCD40 VCC(VDD) → 3.3V    GND → GND
//   和板子之間拉開約 10 cm
//
// 預期結果：
//   1. 先掃描 I2C，應該看到 0x62
//   2. 約 5 秒一筆 CO2 / 溫度 / 濕度。剛開機前幾筆可能偏高，室內一般 450–1000 ppm。

#include <Wire.h>

#define I2C_SDA 21
#define I2C_SCL 47
#define SCD40_ADDR 0x62

uint8_t crc8(const uint8_t *data, int len) {
  uint8_t crc = 0xFF;
  for (int i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : (crc << 1);
  }
  return crc;
}

bool sendCmd(uint16_t cmd) {
  Wire.beginTransmission(SCD40_ADDR);
  Wire.write(cmd >> 8);
  Wire.write(cmd & 0xFF);
  return Wire.endTransmission() == 0;
}

// 讀 n 個 16 位元字（每個字後面有 1 byte CRC）
bool readWords(uint16_t *out, int n) {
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

void i2cScan() {
  Serial.println("I2C 掃描中…");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  找到裝置 0x%02X%s\n", a, a == SCD40_ADDR ? "（SCD40）" : "");
      found++;
    }
  }
  if (!found) Serial.println("  什麼都沒找到：檢查 SDA/SCL 有沒有接反、VCC/GND 有沒有接好");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("測試 2：SCD40");

  Wire.begin(I2C_SDA, I2C_SCL, 100000);
  i2cScan();

  // 先停止量測（上次可能還在量），等 500 ms
  sendCmd(0x3F86);
  delay(500);

  // 讀序號，確認通訊正常
  uint16_t sn[3];
  if (sendCmd(0x3682)) {
    delay(1);
    if (readWords(sn, 3)) Serial.printf("序號：%04X%04X%04X\n", sn[0], sn[1], sn[2]);
    else Serial.println("讀序號失敗（CRC 或長度錯）");
  } else {
    Serial.println("SCD40 沒回應");
  }

  // 開始週期量測（約 5 秒一筆）
  if (sendCmd(0x21B1)) Serial.println("開始量測，第一筆約 5 秒後出來");
}

void loop() {
  delay(1000);

  // 問有沒有新資料
  uint16_t status;
  if (!sendCmd(0xE4B8)) return;
  delay(1);
  if (!readWords(&status, 1)) return;
  if ((status & 0x07FF) == 0) return;   // 還沒好

  uint16_t w[3];
  if (!sendCmd(0xEC05)) return;
  delay(1);
  if (!readWords(w, 3)) { Serial.println("讀值 CRC 錯誤"); return; }

  uint16_t co2 = w[0];
  float temp = -45.0f + 175.0f * w[1] / 65535.0f;
  float hum  = 100.0f * w[2] / 65535.0f;
  Serial.printf("CO2 %4u ppm   溫度 %.1f °C   濕度 %.1f %%\n", co2, temp, hum);
}
