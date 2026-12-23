#include "logic/Dialogue.h"

#include <fstream>
#include <istream>

namespace {
// UTF-8 的「接續 byte」長得像 10xxxxxx；一個字的第一個 byte 不會是這個樣子
bool isContinuation(unsigned char c) { return (c & 0xC0) == 0x80; }

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r");
    return s.substr(a, b - a + 1);
}
}  // namespace

bool DialogueScript::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    return parse(in);
}

bool DialogueScript::parse(std::istream& in) {
    scenes_.clear();
    badLines_ = 0;
    std::string line, current;
    while (std::getline(in, line)) {
        // 檔案開頭可能有 UTF-8 BOM（記事本存檔會加）
        if (line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (line.front() == '[' && line.back() == ']') {
            current = trim(line.substr(1, line.size() - 2));
            scenes_[current];   // 建立空的段落
            continue;
        }
        size_t bar = line.find('|');
        if (current.empty() || bar == std::string::npos) {   // 不在任何段落裡，或沒有說話者
            ++badLines_;
            continue;
        }
        scenes_[current].push_back({trim(line.substr(0, bar)), trim(line.substr(bar + 1))});
    }
    return !scenes_.empty();
}

const std::vector<DialogueLine>& DialogueScript::get(const std::string& id) const {
    static const std::vector<DialogueLine> kEmpty;
    auto it = scenes_.find(id);
    return it == scenes_.end() ? kEmpty : it->second;
}

int utf8Length(const std::string& s) {
    int n = 0;
    for (unsigned char c : s)
        if (!isContinuation(c)) ++n;
    return n;
}

std::string utf8Prefix(const std::string& s, int n) {
    if (n <= 0) return "";
    int count = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        if (!isContinuation(static_cast<unsigned char>(s[i]))) {
            if (count == n) return s.substr(0, i);   // 第 n+1 個字從這裡開始
            ++count;
        }
    }
    return s;
}
