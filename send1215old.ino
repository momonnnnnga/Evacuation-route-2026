
#include <M5StickCPlus2.h>
#include "BLEDevice.h"
#include "BLEServer.h"
#include "BLEUtils.h"
#include <list>

using namespace std;


// 〇固定ノード情報を管理するクラス

class FixedNodeInfo {
public:
    uint32_t fnId;
    list<uint32_t> wdIdList;
    uint8_t faultFlag;

    FixedNodeInfo(uint32_t fn, list<uint32_t> wdList, uint8_t fault) {
        fnId = fn;
        wdIdList = wdList;
        faultFlag = fault;
    }
};


// 〇グローバル変数


// Chip ID
uint32_t chipId = 0;

// BLE設定
const char* device_name = "M5StickC-Device1";

BLEServer* pServer;

// 送信用シーケンス番号
RTC_DATA_ATTR static uint8_t seq_send = 1;

// 送信時間
#define T_PERIOD 3


//〇 BLE送信データの作成


void setAdvData1(
    BLEAdvertising* pAdvertising,
    const FixedNodeInfo& sendData
) {

    BLEAdvertisementData oAdvertisementData;

    oAdvertisementData.setFlags(0x06);

    String strServiceData = "";

    // WDの個数を取得
    int wdCount = sendData.wdIdList.size();

    // WD IDは最大3個まで
    if (wdCount > 3) {
        Serial.println("ERROR: Too many WD IDs.");
        return;
    }

    // Manufacturer Specific Dataの長さ
    strServiceData += (char)(15 + 4 * wdCount);

    // AD Type
    strServiceData += (char)0xff;

    // Company ID
    strServiceData += (char)0xff;
    strServiceData += (char)0xff;

    // パケットID
    strServiceData += (char)100;

    // シーケンス番号
    strServiceData += (char)seq_send;

    // Chip ID（4バイト）
    strServiceData += (char)(chipId & 0xff);
    strServiceData += (char)((chipId >> 8) & 0xff);
    strServiceData += (char)((chipId >> 16) & 0xff);
    strServiceData += (char)((chipId >> 24) & 0xff);

    // 固定ノードID（4バイト）
    strServiceData += (char)(sendData.fnId & 0xff);
    strServiceData += (char)((sendData.fnId >> 8) & 0xff);
    strServiceData += (char)((sendData.fnId >> 16) & 0xff);
    strServiceData += (char)((sendData.fnId >> 24) & 0xff);

    // WDの個数
    strServiceData += (char)wdCount;

    // WD IDを順番に格納
    for (uint32_t wdId : sendData.wdIdList) {

        strServiceData += (char)(wdId & 0xff);
        strServiceData += (char)((wdId >> 8) & 0xff);
        strServiceData += (char)((wdId >> 16) & 0xff);
        strServiceData += (char)((wdId >> 24) & 0xff);
    }

    // 故障情報
    strServiceData += (char)sendData.faultFlag;

    // BLE送信データに登録
    oAdvertisementData.addData(strServiceData);

    pAdvertising->setAdvertisementData(oAdvertisementData);
}

// ========================================
// BLE送信処理
// ========================================

void advertise(const FixedNodeInfo& sendData) {

    BLEDevice::init(device_name);

    pServer = BLEDevice::createServer();

    BLEAdvertising* pAdvertising =
        pServer->getAdvertising();

    // 送信データを設定
    setAdvData1(pAdvertising, sendData);

    Serial.println("SEND: Advertising start.");

    M5.Power.setLed(255);

    // アドバタイジング開始
    pAdvertising->start();

    delay(T_PERIOD * 1000);

    // アドバタイジング終了
    pAdvertising->stop();

    M5.Power.setLed(0);

    Serial.println("SEND: Advertising stop.");

    // シーケンス番号を更新
    seq_send++;
}

// ========================================
// 初期設定
// ========================================

void setup() {

    Serial.begin(115200);

    M5.begin();

    M5.Display.setBrightness(128);

    M5.Lcd.setRotation(3);
    M5.Lcd.setTextSize(2);
    M5.Lcd.fillScreen(BLACK);

    // Chip IDを取得
    for (int i = 0; i < 32; i += 8) {
        chipId |=
            ((ESP.getEfuseMac() >> (40 - i)) & 0xff) << i;
    }

    Serial.print("Chip ID: ");
    Serial.println(chipId);

    // ====================================
    // 固定ノード情報を作成
    // ====================================

    FixedNodeInfo sendData(
        101,                 // 固定ノードID
        {201, 205, 230},     // WD IDリスト
        1                    // 故障情報
    );

    // ====================================
    // BLE送信
    // ====================================

    advertise(sendData);
}
void loop() {

}
