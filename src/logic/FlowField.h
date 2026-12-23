#pragma once
// BFS 流場：
// 以玩家所在格為起點做一次 BFS，得到每一格到玩家的步數 dist。
// 所有敵人共用這張表：往 dist 更小的相鄰格走 = 追玩家；往 dist 更大的走 = 逃離玩家。
// 只用 STL，不依賴 Allegro，可以在 tests/ 裡單獨測試。
#include <utility>
#include <vector>

class FlowField {
public:
    void reset(int w, int h, std::vector<bool> solid);
    void compute(int srcX, int srcY);   // O(格子數)
    // 起點是牆的話，改用附近 2 格內最近的可走格當起點（給 Boss 用的「加粗牆壁」流場）
    void computeNear(int srcX, int srcY);
    // 把牆往外加粗一格：只要 8 個鄰格有牆，這格也當成牆。
    // 身體很大的 Boss 用這張表走路 → 會走在通道中間，不會卡在牆角
    static std::vector<bool> dilate(int w, int h, const std::vector<bool>& solid);

    int width() const { return w_; }
    int height() const { return h_; }
    bool walkable(int x, int y) const;
    int distance(int x, int y) const;   // -1 = 牆或走不到

    // 相鄰 8 格中 dist 最小／最大的格子；找不到更好的就回傳自己
    std::pair<int, int> nextStep(int x, int y) const { return bestNeighbor(x, y, true); }
    std::pair<int, int> fleeStep(int x, int y) const { return bestNeighbor(x, y, false); }

private:
    std::pair<int, int> bestNeighbor(int x, int y, bool toward) const;
    int idx(int x, int y) const { return y * w_ + x; }

    int w_ = 0, h_ = 0;
    std::vector<bool> solid_;
    std::vector<int> dist_;
};
