#pragma once
// 出怪檔：每行「出現時間(秒) 敵人種類 數量 間隔(秒)」，# 開頭是註解。
// 例：  60 elite 1 0      → 第 60 秒出 1 隻精英怪
//       30 wisp 20 0.5    → 第 30 秒起每 0.5 秒出 1 隻鬼火，共 20 隻
// 只用 STL，可以單獨測試。
#include <istream>
#include <string>
#include <vector>

struct WaveEntry {
    float time = 0;
    std::string kind;
    int count = 0;
    float interval = 0;
};

class WaveScript {
public:
    bool load(const std::string& path);
    bool parse(std::istream& in);

    // 時間推進到 elapsed；這段時間該生成的敵人種類依序放進 out
    void update(float elapsed, std::vector<std::string>& out);

    const std::vector<WaveEntry>& entries() const { return entries_; }
    int badLines() const { return badLines_; }

private:
    struct Running {
        std::string kind;
        int left;
        float interval;
        float nextTime;
    };
    std::vector<WaveEntry> entries_;   // 依時間排序
    size_t next_ = 0;                  // 下一筆還沒開始的 entry
    std::vector<Running> running_;     // 正在陸續生成的 entry
    int badLines_ = 0;
};
