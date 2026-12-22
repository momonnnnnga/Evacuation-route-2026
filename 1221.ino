#include <M5StickCPlus2.h>
#include "BLEDevice.h"
#include "BLEServer.h"
#include "BLEUtils.h"
#include "esp_sleep.h"
#include <map>
#include <list>

// Chip ID
uint32_t chipId = 0;

// 送信の設定
const char* device_name = "M5StickC-Device1";
#define T_PERIOD 3 // 1パケットごとのアドバタイズ秒数
RTC_DATA_ATTR static uint8_t seq_send; // 送信用シーケンス番号

BLEServer *pServer = nullptr;
BLEAdvertising *pAdvertising = nullptr;

// --------------------------------------------------
// 固定ノードの情報を管理するクラス
// --------------------------------------------------
class FixedNodeInfo {
public:
  int fnId;
  std::list<int> wdIdList;
  int faultFlag;  // 0: 正常(F), 1: 故障(T)

  FixedNodeInfo(int fn, std::list<int> wdList, int fault) {
    fnId = fn;
    wdIdList = wdList;
    faultFlag = fault;
  }
};

// --------------------------------------------------
// ① 所属情報パケット (パケットID: 100)
// [固定ノードID, ウェアラブルデバイスID] を送信
// --------------------------------------------------
void setAdvData1(BLEAdvertising *pAdv, int fnId, int wdId) {
  BLEAdvertisementData oAdvertisementData = BLEAdvertisementData();
  oAdvertisementData.setFlags(0x06);

  Serial.printf("setAdvData1 (ID:100): fnId=%d, wdId=%d, seq=%d\n", fnId, wdId, seq_send);

  String strServiceData1 = "";
  strServiceData1 += (char)18;                        // 長さ (以降18バイト)
  strServiceData1 += (char)0xff;                      // [0] AD Type: Manufacturer specific data
  strServiceData1 += (char)0xff;                      // [1] Company ID low
  strServiceData1 += (char)0xff;                      // [2] Company ID high
  strServiceData1 += (char)100;                       // [3] パケットID (100: 所属情報)
  strServiceData1 += (char)seq_send;                  // [4] シーケンス番号
  strServiceData1 += (char)(chipId & 0xff);           // [5] Chip ID
  strServiceData1 += (char)((chipId >> 8) & 0xff);    // [6]
  strServiceData1 += (char)((chipId >> 16) & 0xff);   // [7]
  strServiceData1 += (char)((chipId >> 24) & 0xff);   // [8]
  strServiceData1 += (char)(fnId & 0xff);             // [9] 固定ノードID
  strServiceData1 += (char)((fnId >> 8) & 0xff);      // [10]
  strServiceData1 += (char)((fnId >> 16) & 0xff);     // [11]
  strServiceData1 += (char)((fnId >> 24) & 0xff);     // [12]
  strServiceData1 += (char)(wdId & 0xff);             // [13] ウェアラブルデバイスID
  strServiceData1 += (char)((wdId >> 8) & 0xff);      // [14]
  strServiceData1 += (char)((wdId >> 16) & 0xff);     // [15]
  strServiceData1 += (char)((wdId >> 24) & 0xff);     // [16]

  oAdvertisementData.addData(strServiceData1);
  pAdv->setAdvertisementData(oAdvertisementData);
}

// --------------------------------------------------
// ② 故障フラグパケット (パケットID: 103・新規)
// [固定ノードID, 故障フラグ] を送信
// --------------------------------------------------
void setAdvDataFault(BLEAdvertising *pAdv, int fnId, int faultFlag) {
  BLEAdvertisementData oAdvertisementData = BLEAdvertisementData();
  oAdvertisementData.setFlags(0x06);

  Serial.printf("setAdvDataFault (ID:103): fnId=%d, faultFlag=%s(%d), seq=%d\n",
                fnId, faultFlag == 1 ? "T" : "F", faultFlag, seq_send);

  String strServiceData = "";
  strServiceData += (char)15;                         // 長さ (以降15バイト)
  strServiceData += (char)0xff;                       // [0] AD Type: Manufacturer specific data
  strServiceData += (char)0xff;                       // [1] Company ID low
  strServiceData += (char)0xff;                       // [2] Company ID high
  strServiceData += (char)103;                        // [3] パケットID (103: 故障フラグ)
  strServiceData += (char)seq_send;                   // [4] シーケンス番号
  strServiceData += (char)(chipId & 0xff);            // [5] Chip ID
  strServiceData += (char)((chipId >> 8) & 0xff);     // [6]
  strServiceData += (char)((chipId >> 16) & 0xff);    // [7]
  strServiceData += (char)((chipId >> 24) & 0xff);    // [8]
  strServiceData += (char)(fnId & 0xff);              // [9] 固定ノードID
  strServiceData += (char)((fnId >> 8) & 0xff);       // [10]
  strServiceData += (char)((fnId >> 16) & 0xff);      // [11]
  strServiceData += (char)((fnId >> 24) & 0xff);      // [12]
  strServiceData += (char)(faultFlag & 0xff);         // [13] 故障フラグ (0:正常/F, 1:故障/T)

  oAdvertisementData.addData(strServiceData);
  pAdv->setAdvertisementData(oAdvertisementData);
}

// --------------------------------------------------
// ③ 送信終了通知パケット (パケットID: 101)
// --------------------------------------------------
void setAdvData2(BLEAdvertising *pAdv) {
  BLEAdvertisementData oAdvertisementData = BLEAdvertisementData();
  oAdvertisementData.setFlags(0x06);

  Serial.printf("setAdvData2 (ID:101): END signal, seq=%d\n", seq_send);

  String strServiceData2 = "";
  strServiceData2 += (char)11;                        // 長さ (以降11バイト)
  strServiceData2 += (char)0xff;                      // [0] AD Type: Manufacturer specific data
  strServiceData2 += (char)0xff;                      // [1] Company ID low
  strServiceData2 += (char)0xff;                      // [2] Company ID high
  strServiceData2 += (char)101;                       // [3] パケットID (101: 送信終了通知)
  strServiceData2 += (char)seq_send;                  // [4] シーケンス番号
  strServiceData2 += (char)(chipId & 0xff);           // [5] Chip ID
  strServiceData2 += (char)((chipId >> 8) & 0xff);    // [6]
  strServiceData2 += (char)((chipId >> 16) & 0xff);   // [7]
  strServiceData2 += (char)((chipId >> 24) & 0xff);   // [8]
  strServiceData2 += (char)0x01;                      // [9] 終了信号

  oAdvertisementData.addData(strServiceData2);
  pAdv->setAdvertisementData(oAdvertisementData);
}

// --------------------------------------------------
// 共通のアドバタイズ実行関数
// --------------------------------------------------
void runAdvertise() {
  Serial.println("SEND: Advertising start.");
  M5.Power.setLed(255);

  pAdvertising->start();
  delay(T_PERIOD * 1000);
  pAdvertising->stop();

  Serial.println("SEND: Advertising stop.");
  M5.Power.setLed(0);
  seq_send++;
}

// --------------------------------------------------
// FixedNodeInfo 1行分をまとめて送信する関数
// ①所属デバイス -> ②故障フラグ -> ③送信終了通知
// --------------------------------------------------
void sendNodeInfo(const FixedNodeInfo& node) {
  // ① 所属ウェアラブルデバイスIDを1つずつ送信 (ID: 100)
  for (int wdId : node.wdIdList) {
    setAdvData1(pAdvertising, node.fnId, wdId);
    runAdvertise();
  }

  // ② 故障フラグを送信 (ID: 103)
  setAdvDataFault(pAdvertising, node.fnId, node.faultFlag);
  runAdvertise();

  // ③ 送信終了通知を送信 (ID: 101)
  setAdvData2(pAdvertising);
  runAdvertise();
}

void setup() {
  seq_send = 1;
  Serial.begin(115200);

  // Chip ID取得
  for (int i = 0; i < 17; i += 8) {
    chipId |= ((ESP.getEfuseMac() >> (40 - i)) & 0xff) << i;
  }
  Serial.print("Chip ID: ");
  Serial.println(chipId);

  // M5StickC Plus2 画面初期化
  M5.begin();
  M5.Display.setBrightness(128);
  M5.Lcd.setRotation(3);
  M5.Lcd.setTextSize(2);
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.println("Ready to SEND");

  // BLE初期化（setupで1回だけ行う）
  BLEDevice::init(device_name);
  pServer = BLEDevice::createServer();
  pAdvertising = pServer->getAdvertising();

  // 送信する固定ノードの情報を作成: [2, {3, 4, 5}, F(0)]
  FixedNodeInfo sendData(2, {3, 4, 5}, 0);

  // 送信実行
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.printf("Sending FN:%d\nFault:%s",
                sendData.fnId, sendData.faultFlag == 1 ? "T" : "F");

  sendNodeInfo(sendData);

  M5.Lcd.println("\nDone!");
  Serial.println("=== ALL SEND COMPLETE ===");
}

void loop() {
  // 今は1回送信して完了（繰り返し送りたい場合はここに移動する）
}
