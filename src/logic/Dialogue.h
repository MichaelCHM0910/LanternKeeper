#pragma once
// 劇情對話檔（assets/story/dialogue.txt）的讀取。純邏輯、不 include Allegro → make test 可以測。
//
// 格式：
//   # 註解
//   [intro]                 ← 開始一段對話，id = intro
//   婆婆|小燈，醒醒。         ← 說話者|台詞
//   小燈|……天黑了嗎？
// 改劇情只要改文字檔，不用重新編譯（和出怪檔同一個想法）。
#include <iosfwd>
#include <map>
#include <string>
#include <vector>

struct DialogueLine {
    std::string speaker;   // 說話者的代號（婆婆、鐵匠、小燈、旁白）
    std::string text;
};

class DialogueScript {
public:
    bool load(const std::string& path);
    bool parse(std::istream& in);
    // 找不到這段對話時回傳空的 vector（呼叫的人直接當作「沒有對話」）
    const std::vector<DialogueLine>& get(const std::string& id) const;
    bool has(const std::string& id) const { return scenes_.count(id) > 0; }
    int badLines() const { return badLines_; }

private:
    std::map<std::string, std::vector<DialogueLine>> scenes_;
    int badLines_ = 0;
};

// UTF-8 小工具：中文一個字佔 3 個 byte，逐字顯示時要以「字」為單位，不能直接切 byte
int utf8Length(const std::string& s);                 // 幾個字
std::string utf8Prefix(const std::string& s, int n);  // 前 n 個字
