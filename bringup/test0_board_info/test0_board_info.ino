// 測試 0：確認板子能燒錄、讀出 Flash 與 PSRAM 大小（判斷是不是 N16R8）
// 什麼都不用接，只插 TTL 孔的 USB。
// Arduino IDE：開發板選 ESP32S3 Dev Module，Flash Size 16MB，PSRAM 選 OPI PSRAM。
// Serial Monitor 速率 115200。

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println("=== ESP32-S3 板子資訊 ===");
  Serial.printf("晶片型號：%s，版本 %d，核心數 %d\n",
                ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores());
  Serial.printf("Flash 大小：%u MB\n", ESP.getFlashChipSize() / (1024 * 1024));

  if (psramFound()) {
    Serial.printf("PSRAM 大小：%u MB（可用 %u KB）\n",
                  ESP.getPsramSize() / (1024 * 1024), ESP.getFreePsram() / 1024);
  } else {
    Serial.println("PSRAM：沒有偵測到（PSRAM 設定可能不對，或模組沒有 PSRAM）");
  }

  Serial.println();
  Serial.println("判讀：Flash 16 MB 且 PSRAM 8 MB → 就是 N16R8，PSRAM 維持 OPI。");
}

void loop() {
  static uint32_t n = 0;
  Serial.printf("還活著 %u\n", n++);
  delay(2000);
}
