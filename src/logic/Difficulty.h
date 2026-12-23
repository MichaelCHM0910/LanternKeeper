#pragma once
// 難度：輕鬆／普通／惡夢。在小鎮的告示板出發前選，記在 settings.txt。
// 全部的倍率集中在一張表，要調整平衡只要改這裡；不依賴 Allegro，所以 make test 測得到。
#include <algorithm>

enum class Difficulty { Easy, Normal, Nightmare };
constexpr int kDifficulties = 3;

struct DifficultyRule {
    const char* name;
    const char* desc;       // 告示板上的一行說明
    float enemyHp;          // 妖靈和 Boss 的血量倍率
    float enemySpeed;       // 小怪的移動速度倍率
    float damageTaken;      // 主角受到的傷害倍率
    float spawn;            // 小怪數量倍率（出怪量和場上上限）
    float coins;            // 撿到金幣的倍率
};

// 普通的倍率全部是 1，也就是原本的遊戲
inline const DifficultyRule& difficultyRule(Difficulty d) {
    static const DifficultyRule kRules[kDifficulties] = {
        {"輕鬆", "妖靈比較弱、傷害減少 40%，適合第一次玩", 0.75f, 1.0f, 0.6f, 0.9f, 0.8f},
        {"普通", "原本的難度", 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
        {"惡夢", "妖靈更多、更快、更硬，受到的傷害 +50%；金幣 2 倍", 1.5f, 1.12f, 1.5f, 1.3f, 2.0f},
    };
    return kRules[std::clamp(static_cast<int>(d), 0, kDifficulties - 1)];
}

// 往右（+1）或往左（-1）換一個難度，到底會繞回另一邊
inline Difficulty cycleDifficulty(Difficulty d, int dir) {
    return static_cast<Difficulty>((static_cast<int>(d) + dir + kDifficulties) % kDifficulties);
}

// 倍率不是整數時的累加器：1.3 倍 = 大部分給 1、偶爾給 2，長期平均剛好 1.3。
// 餘數留到下一次，所以不會因為捨去小數而一直少給。
class FractionCounter {
public:
    int add(float amount) {
        rest_ += amount;
        int n = static_cast<int>(rest_ + 1e-4f);
        rest_ = std::max(0.0f, rest_ - n);
        return n;
    }

private:
    float rest_ = 0.0f;
};
