
#include <M5StickCPlus2.h>
#include "BLEDevice.h"
#include "BLEServer.h"
#include "BLEUtils.h"
#include "esp_sleep.h"
#include <map>
#include <list>

// Chip ID
uint32_t chipId = 0;

// 受信の設定
std::map<String, int> seq_recv; // 送信元ごとの最新シーケンス番号
#define MyManufacturerId 0xffff
BLEScan* pBLEScan = nullptr;

// 送信（返答）の設定
const char* device_name = "M5StickC-Receiver";
#define T_PERIOD 3 // 返答パケット(ID:102)のアドバタイズ秒数
RTC_DATA_ATTR static uint8_t seq_send;
BLEServer *pServer = nullptr;
BLEAdvertising *pAdvertising = nullptr;

// --------------------------------------------------
// 固定ノードの情報を管理するクラス（send.ino と同じ）
// --------------------------------------------------
class FixedNodeInfo {
public:
  int fnId;
  std::list<int> wdIdList;
  int faultFlag;  // 0: 正常(F), 1: 故障(T)

  FixedNodeInfo() : fnId(0), faultFlag(0) {}

  FixedNodeInfo(int fn, std::list<int> wdList, int fault) {
    fnId = fn;
    wdIdList = wdList;
    faultFlag = fault;
  }
};

// 全ノード分の再構成データを保持する管理表（fnId -> FixedNodeInfo）
std::map<int, FixedNodeInfo> haveList;

// --------------------------------------------------
// ⑤ 受信完了通知パケット (パケットID: 102)
// --------------------------------------------------
void setAdvData3(BLEAdvertising *pAdv) {
  BLEAdvertisementData oAdvertisementData = BLEAdvertisementData();
  oAdvertisementData.setFlags(0x06);

  Serial.printf("setAdvData3 (ID:102): ACK signal, seq=%d\n", seq_send);

  String strServiceData3 = "";
  strServiceData3 += (char)11;                        // 長さ (以降11バイト)
  strServiceData3 += (char)0xff;                      // [0] AD Type: Manufacturer specific data
  strServiceData3 += (char)0xff;                      // [1] Company ID low
  strServiceData3 += (char)0xff;                      // [2] Company ID high
  strServiceData3 += (char)102;                       // [3] パケットID (102: 受信完了通知)
  strServiceData3 += (char)seq_send;                  // [4] シーケンス番号
  strServiceData3 += (char)(chipId & 0xff);           // [5] Chip ID
  strServiceData3 += (char)((chipId >> 8) & 0xff);    // [6]
  strServiceData3 += (char)((chipId >> 16) & 0xff);   // [7]
  strServiceData3 += (char)((chipId >> 24) & 0xff);   // [8]
  strServiceData3 += (char)0x01;                      // [9] 受信完了信号

  oAdvertisementData.addData(strServiceData3);
  pAdv->setAdvertisementData(oAdvertisementData);
}

// --------------------------------------------------
// 返答（ID: 102）をアドバタイズ送信する関数
// --------------------------------------------------
void sendAck() {
  setAdvData3(pAdvertising);
  Serial.println("SEND ACK: Advertising start.");
  M5.Power.setLed(255);

  pAdvertising->start();
  delay(T_PERIOD * 1000);
  pAdvertising->stop();

  Serial.println("SEND ACK: Advertising stop.");
  M5.Power.setLed(0);
  seq_send++;
}

// --------------------------------------------------
// 再構成した管理表（haveList）を表示する関数
// --------------------------------------------------
void printHaveList() {
  Serial.println("\n=== RECONSTRUCTED TABLE (haveList) ===");
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);

  for (const auto& entry : haveList) {
    const FixedNodeInfo& node = entry.second;
    Serial.printf("FN:%d | WD:[", node.fnId);
    M5.Lcd.printf("FN:%d [%s]\nWD:", node.fnId, node.faultFlag == 1 ? "T" : "F");

    bool first = true;
    for (int wd : node.wdIdList) {
      if (!first) {
        Serial.print(",");
        M5.Lcd.print(",");
      }
      Serial.print(wd);
      M5.Lcd.print(wd);
      first = false;
    }
    Serial.printf("] | Fault:%s\n", node.faultFlag == 1 ? "T" : "F");
    M5.Lcd.println();
  }
  Serial.println("======================================\n");
}

// --------------------------------------------------
// 重複を除いて wdId を追加するヘルパー
// --------------------------------------------------
void addWdId(int fnId, int wdId) {
  if (haveList.find(fnId) == haveList.end()) {
    haveList[fnId] = FixedNodeInfo(fnId, {}, 0);
  }
  auto& wdList = haveList[fnId].wdIdList;
  for (int existing : wdList) {
    if (existing == wdId) return; // すでに登録済みなら追加しない
  }
  wdList.push_back(wdId);
}

// --------------------------------------------------
// ①〜⑤ 受信・分類・蓄積・再構成・表示・返答
// --------------------------------------------------
void receive() {
  BLEScanResults *foundDevices = pBLEScan->start(3, false);
  int count = foundDevices->getCount();

  for (int i = 0; i < count; i++) {
    BLEAdvertisedDevice d = foundDevices->getDevice(i);
    String address = d.getAddress().toString();

    if (d.haveManufacturerData()) {
      String data = d.getManufacturerData();
      if (data.length() < 9) continue;

      int manu = ((uint8_t)data[1] << 8) | (uint8_t)data[0];
      uint8_t pktId = (uint8_t)data[2];
      uint8_t seq = (uint8_t)data[3];

      // カンパニーIDが0xFFFFで、シーケンス番号が新しいものを処理
      if (manu == MyManufacturerId && seq_recv[address] != seq) {
        seq_recv[address] = seq;
        uint32_t sourceChipId = ((uint8_t)data[7] << 24) | ((uint8_t)data[6] << 16) |
                                ((uint8_t)data[5] << 8) | (uint8_t)data[4];

        // ② パケットIDの確認と分類
        if (pktId == 100 && data.length() >= 16) {
          // ① 所属情報パケット: [fnId, wdId]
          int fnValue = ((uint8_t)data[11] << 24) | ((uint8_t)data[10] << 16) |
                        ((uint8_t)data[9] << 8) | (uint8_t)data[8];
          int wdValue = ((uint8_t)data[15] << 24) | ((uint8_t)data[14] << 16) |
                        ((uint8_t)data[13] << 8) | (uint8_t)data[12];

          // ③ 分割データの蓄積
          addWdId(fnValue, wdValue);
          Serial.printf("RECV (ID:100): from=%u, seq=%d, fnId=%d, wdId=%d\n",
                        sourceChipId, seq, fnValue, wdValue);

        } else if (pktId == 103 && data.length() >= 13) {
          // ② 故障フラグパケット: [fnId, faultFlag]
          int fnValue = ((uint8_t)data[11] << 24) | ((uint8_t)data[10] << 16) |
                        ((uint8_t)data[9] << 8) | (uint8_t)data[8];
          int faultValue = (uint8_t)data[12];

          // ③ 故障フラグの更新（既存の wdIdList は削除せず維持）
          if (haveList.find(fnValue) == haveList.end()) {
            haveList[fnValue] = FixedNodeInfo(fnValue, {}, faultValue);
          } else {
            haveList[fnValue].faultFlag = faultValue;
          }
          Serial.printf("RECV (ID:103): from=%u, seq=%d, fnId=%d, fault=%s\n",
                        sourceChipId, seq, fnValue, faultValue == 1 ? "T" : "F");

        } else if (pktId == 101) {
          // ③ 送信終了通知パケット受信 -> ④再構成データ表示 & ⑤受信完了通知(102)送信
          Serial.printf("RECV (ID:101): END signal from=%u, seq=%d\n", sourceChipId, seq);
          printHaveList();
          sendAck();
        }
      }
    }
  }

  pBLEScan->clearResults();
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
  M5.Lcd.println("Waiting to RECV...");

  // BLE初期化（setupで1回だけ行う）
  BLEDevice::init(device_name);
  pServer = BLEDevice::createServer();
  pAdvertising = pServer->getAdvertising();

  pBLEScan = BLEDevice::getScan();
  pBLEScan->setActiveScan(false);
}

void loop() {
  receive();
}
