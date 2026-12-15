#include <list>
using namespace std;

// 固定ノードの情報を管理するクラス
class FixedNodeInfo {
public:
    int fnId;
    list<int> wdIdList;
    int faultFlag;

    // コンストラクタ
    FixedNodeInfo(int fn, list<int> wdList, int fault) {
        fnId = fn;
        wdIdList = wdList;
        faultFlag = fault;
    }
};

void setup() {

    // 固定ノードの情報を作成
    FixedNodeInfo sendData(101, {201, 205, 230}, 1);
}
