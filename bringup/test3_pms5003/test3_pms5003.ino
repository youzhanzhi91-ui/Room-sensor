// 測試 3：PMS5003（PM1.0、PM2.5、PM10），UART 9600
// 不需要另裝函式庫。
//
// 接線：
//   PMS5003 TX  → G14（PMS 的 TX 接板子的 RX）
//   PMS5003 VCC → 5V（先確認 5V 腳有電，見檢查清單第 1 步）
//   PMS5003 GND → GND（和板子共地）
//   PMS5003 RX、SET、RESET 先不接
//
// 預期結果：風扇會轉，約每 1 秒一筆。前 30 秒的數值先不要看。
// 室內乾淨時 PM2.5 常見個位數到 20 幾 µg/m³。

#define PMS_RX 14   // 板子收資料的腳，接 PMS 的 TX

HardwareSerial PMS(1);

uint8_t buf[32];

// 讀一整包 32 bytes：0x42 0x4D 開頭
bool readFrame() {
  while (PMS.available()) {
    if (PMS.peek() != 0x42) { PMS.read(); continue; }
    if (PMS.available() < 32) return false;
    PMS.readBytes(buf, 32);
    if (buf[1] != 0x4D) return false;

    uint16_t sum = 0;
    for (int i = 0; i < 30; i++) sum += buf[i];
    uint16_t check = (buf[30] << 8) | buf[31];
    if (sum != check) { Serial.println("校驗碼錯誤，丟掉這包"); return false; }
    return true;
  }
  return false;
}

uint16_t word16(int i) { return (buf[i] << 8) | buf[i + 1]; }

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("測試 3：PMS5003（前 30 秒是暖機）");
  PMS.begin(9600, SERIAL_8N1, PMS_RX, -1);
}

void loop() {
  static uint32_t lastByte = millis();
  if (PMS.available()) lastByte = millis();

  if (readFrame()) {
    // 大氣環境值（一般看這組）
    uint16_t pm1  = word16(10);
    uint16_t pm25 = word16(12);
    uint16_t pm10 = word16(14);
    uint32_t sec = millis() / 1000;
    Serial.printf("[%3us] PM1.0 %3u   PM2.5 %3u   PM10 %3u  µg/m³%s\n",
                  sec, pm1, pm25, pm10, sec < 30 ? "（暖機中）" : "");
  }

  if (millis() - lastByte > 5000) {
    Serial.println("5 秒沒收到資料：檢查 TX 是否接 G14、5V 有沒有電、風扇有沒有轉");
    lastByte = millis();
  }
}
