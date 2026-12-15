
#include <M5StickCPlus2.h>
#include "BLEDevice.h"
#include "BLEServer.h"
#include "BLEUtils.h"
#include <list>
#include <iterator>

using namespace std;



// 固定ノード情報を管理するクラス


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



// グローバル変数

// Chip ID
uint32_t chipId = 0;

// BLE設定
const char* device_name = "M5StickC-Device1";

BLEServer* pServer = nullptr;

// 送信用シーケンス番号
RTC_DATA_ATTR static uint8_t seq_send = 1;

// 送信時間（1パケットあたり）
#define T_PERIOD 3

// 1パケットに格納するWD IDの最大数
#define MAX_WD_PER_PACKET 2



void appendUint32(String& data, uint32_t value) {
    data += (char)(value & 0xff);
    data += (char)((value >> 8) & 0xff);
    data += (char)((value >> 16) & 0xff);
    data += (char)((value >> 24) & 0xff);
}


void appendUint16(String& data, uint16_t value) {
    data += (char)(value & 0xff);
    data += (char)((value >> 8) & 0xff);
}


// ========================================
// BLE送信データの作成
// ========================================

bool setAdvData1(
    BLEAdvertising* pAdvertising,
    const FixedNodeInfo& sendData,
    uint16_t packetIndex,
    uint16_t totalPackets
) {

    BLEAdvertisementData oAdvertisementData;

    oAdvertisementData.setFlags(0x06);

    String strServiceData = "";

    // WDの総個数
    size_t totalWdCount = sendData.wdIdList.size();

    // 今回のパケットに格納するWDの開始位置
    size_t startIndex =
        (size_t)packetIndex * MAX_WD_PER_PACKET;

    // 今回のパケットに格納するWDの個数
    size_t remaining = totalWdCount - startIndex;

    uint8_t wdCount =
        (remaining > MAX_WD_PER_PACKET)
        ? MAX_WD_PER_PACKET
        : (uint8_t)remaining;


    // Manufacturer Specific Dataの長さ
    // 固定部分19バイト + WD ID 4バイト×個数
    strServiceData += (char)(19 + 4 * wdCount);


    // AD Type
    strServiceData += (char)0xff;

    // Company ID
    strServiceData += (char)0xff;
    strServiceData += (char)0xff;

    // パケットID
    strServiceData += (char)100;

    // シーケンス番号
    strServiceData += (char)seq_send;

    // Chip ID
    appendUint32(strServiceData, chipId);

    // 固定ノードID
    appendUint32(strServiceData, sendData.fnId);

    // パケット番号
    appendUint16(strServiceData, packetIndex);

    // 総パケット数
    appendUint16(strServiceData, totalPackets);

    // 今回のパケットに格納するWDの個数
    strServiceData += (char)wdCount;


    // WD IDを順番に格納
    auto wdIt = sendData.wdIdList.begin();

    advance(wdIt, startIndex);

    for (uint8_t i = 0; i < wdCount; i++) {

        appendUint32(strServiceData, *wdIt);

        ++wdIt;
    }


    // 故障情報
    strServiceData += (char)sendData.faultFlag;


    // BLE送信データに登録
    oAdvertisementData.addData(strServiceData);

    pAdvertising->setAdvertisementData(oAdvertisementData);

    return true;
}



// BLE送信処理


void advertise(const FixedNodeInfo& sendData) {

    // WDの総個数を取得
    size_t totalWdCount = sendData.wdIdList.size();

    // 必要なパケット数を計算
    size_t packetCount =
        (totalWdCount == 0)
        ? 1
        : (totalWdCount + MAX_WD_PER_PACKET - 1)
          / MAX_WD_PER_PACKET;


    // パケット数の上限確認
    if (packetCount > 65535) {
        Serial.println("ERROR: Too many packets.");
        return;
    }

    uint16_t totalPackets = (uint16_t)packetCount;


    // BLE初期化
    BLEDevice::init(device_name);

    pServer = BLEDevice::createServer();

    BLEAdvertising* pAdvertising =
        pServer->getAdvertising();


    Serial.println("SEND: Advertising start.");

    M5.Power.setLed(255);


    // パケットを順番に送信
    for (uint16_t packetIndex = 0;
         packetIndex < totalPackets;
         packetIndex++) {

        Serial.print("Packet: ");
        Serial.print(packetIndex + 1);
        Serial.print("/");
        Serial.println(totalPackets);


        // 送信データを設定
        if (!setAdvData1(
            pAdvertising,
            sendData,
            packetIndex,
            totalPackets
        )) {
            Serial.println("ERROR: Data creation failed.");
            break;
        }


        // アドバタイジング開始
        pAdvertising->start();

        // 送信時間
        delay(T_PERIOD * 1000);

        // アドバタイジング停止
        pAdvertising->stop();
        delay(100);
    }


    M5.Power.setLed(0);

    Serial.println("SEND: Advertising stop.");


    // 一連の送信が終了したら番号を更新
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
        101,                         // 固定ノードID
        {201, 205, 230},  // WD IDリスト
        1                            // 故障情報
    );


    // ====================================
    // BLE送信
    // ====================================

    advertise(sendData);
}


// ========================================
// メインループ
// ========================================

void loop() {

}
