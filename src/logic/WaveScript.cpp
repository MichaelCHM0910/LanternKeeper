#include "logic/WaveScript.h"

#include <algorithm>
#include <fstream>
#include <sstream>

bool WaveScript::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    return parse(in);
}

bool WaveScript::parse(std::istream& in) {
    entries_.clear();
    running_.clear();
    next_ = 0;
    badLines_ = 0;

    std::string line;
    while (std::getline(in, line)) {
        size_t start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos || line[start] == '#') continue;   // 空行、註解
        std::istringstream ss(line);
        WaveEntry e;
        if (!(ss >> e.time >> e.kind >> e.count >> e.interval) || e.count <= 0 || e.interval < 0 || e.time < 0) {
            ++badLines_;   // 格式錯誤的行略過，不讓整個檔案失敗
            continue;
        }
        entries_.push_back(e);
    }
    std::stable_sort(entries_.begin(), entries_.end(),
                     [](const WaveEntry& a, const WaveEntry& b) { return a.time < b.time; });
    return !entries_.empty();
}

void WaveScript::update(float elapsed, std::vector<std::string>& out) {
    // 1. 時間到的 entry 開始生成
    while (next_ < entries_.size() && entries_[next_].time <= elapsed) {
        const WaveEntry& e = entries_[next_];
        running_.push_back({e.kind, e.count, e.interval, e.time});
        ++next_;
    }
    // 2. 每個進行中的 entry：時間到就生一隻
    for (Running& r : running_) {
        while (r.left > 0 && r.nextTime <= elapsed) {
            out.push_back(r.kind);
            --r.left;
            r.nextTime += r.interval;
        }
    }
    // 3. 生完的移除（erase-remove idiom）
    running_.erase(std::remove_if(running_.begin(), running_.end(), [](const Running& r) { return r.left <= 0; }),
                   running_.end());
}
