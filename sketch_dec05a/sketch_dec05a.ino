#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// --- ST7735 腳位設定 ---
#define TFT_CS   5
#define TFT_DC   2
#define TFT_RST  4

// --- PMS5003 UART2 腳位設定 ---
#define PMS_RX   16  // 接 PMS5003 的 TXD
#define PMS_TX   17  // 接 PMS5003 的 RXD

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

struct PMS5003Data {
  uint16_t pm1_0_cf1;
  uint16_t pm2_5_cf1;
  uint16_t pm10_cf1;
  uint16_t pm1_0_atm;
  uint16_t pm2_5_atm;
  uint16_t pm10_atm;
};

PMS5003Data pmsData;

// 讀取並驗證 PMS5003 32-byte 封包
bool readPMS5003(PMS5003Data &data) {
  uint8_t buf[32];

  while (Serial2.available() >= 32) {
    if (Serial2.peek() != 0x42) {
      Serial2.read();
      continue;
    }

    Serial2.readBytes(buf, 32);

    if (buf[0] != 0x42 || buf[1] != 0x4D) {
      continue;
    }

    uint16_t sum = 0;
    for (int i = 0; i < 30; i++) {
      sum += buf[i];
    }
    uint16_t checksum = (buf[30] << 8) | buf[31];

    if (sum != checksum) {
      continue;
    }

    data.pm1_0_cf1 = (buf[4] << 8) | buf[5];
    data.pm2_5_cf1 = (buf[6] << 8) | buf[7];
    data.pm10_cf1  = (buf[8] << 8) | buf[9];
    data.pm1_0_atm = (buf[10] << 8) | buf[11];
    data.pm2_5_atm = (buf[12] << 8) | buf[13];
    data.pm10_atm  = (buf[14] << 8) | buf[15];
    return true;
  }

  return false;
}

// 繪製固定介面框架（只在開機時畫一次，避免閃爍）
void drawUI() {
  tft.fillScreen(ST77XX_BLACK);

  // 標題列
  tft.fillRect(0, 0, 160, 24, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.setCursor(18, 8);
  tft.print("AIR QUALITY MONITOR");

  // PM2.5 主區塊標籤
  tft.setTextColor(ST77XX_CYAN);
  tft.setTextSize(1);
  tft.setCursor(10, 34);
  tft.print("PM2.5 (ug/m3)");

  // 分隔線
  tft.drawFastHLine(8, 88, 144, ST77XX_WHITE);

  // 底部 PM1.0 與 PM10 標籤
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.setCursor(10, 98);
  tft.print("PM1.0:");
  tft.setCursor(86, 98);
  tft.print("PM10:");
}

// 依 PM2.5 濃度回傳對應顏色
uint16_t getPM25Color(uint16_t pm25) {
  if (pm25 <= 15) return ST77XX_GREEN;       // 良好
  if (pm25 <= 35) return ST77XX_YELLOW;      // 普通
  if (pm25 <= 54) return ST77XX_ORANGE;      // 對敏感族群不健康
  return ST77XX_RED;                         // 不健康
}

// 更新螢幕數值
void updateDisplay(const PMS5003Data &data) {
  uint16_t statusColor = getPM25Color(data.pm2_5_atm);

  // 1. 顯示大字體 PM2.5 數值（指定黑底覆蓋舊字，避免殘影）
  tft.setTextColor(statusColor, ST77XX_BLACK);
  tft.setTextSize(3);
  tft.setCursor(10, 50);
  char pm25Str[8];
  snprintf(pm25Str, sizeof(pm25Str), "%-4u", data.pm2_5_atm);
  tft.print(pm25Str);

  // 2. 右側顯示空氣品質等級文字
  tft.setTextSize(1);
  tft.setCursor(98, 60);
  if (data.pm2_5_atm <= 15) {
    tft.print("GOOD    ");
  } else if (data.pm2_5_atm <= 35) {
    tft.print("MODERATE");
  } else if (data.pm2_5_atm <= 54) {
    tft.print("SENSITIV");
  } else {
    tft.print("BAD     ");
  }

  // 3. 更新底部 PM1.0 與 PM10
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
  tft.setTextSize(1);

  char subStr[8];
  tft.setCursor(10, 112);
  snprintf(subStr, sizeof(subStr), "%-4u", data.pm1_0_atm);
  tft.print(subStr);

  tft.setCursor(86, 112);
  snprintf(subStr, sizeof(subStr), "%-4u", data.pm10_atm);
  tft.print(subStr);
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, PMS_RX, PMS_TX);

  // 若顏色異常或邊緣有雜點，可將 INITR_BLACKTAB 改為 INITR_GREENTAB 或 INITR_REDTAB
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1); // 橫向顯示 (160x128)

  drawUI();

  // 開機提示（PMS5003 剛通電需約 10~30 秒風扇穩定）
  tft.setTextColor(ST77XX_YELLOW, ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setCursor(10, 55);
  tft.print("Warming up...");
}

void loop() {
  if (readPMS5003(pmsData)) {
    updateDisplay(pmsData);

    // 同時輸出到電腦序列埠監控視窗除錯
    Serial.printf("PM1.0: %u | PM2.5: %u | PM10: %u ug/m3\n",
                  pmsData.pm1_0_atm, pmsData.pm2_5_atm, pmsData.pm10_atm);
  }
}
