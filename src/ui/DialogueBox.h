#pragma once
// 劇情對話框：畫面下方的對話框 + 角色立繪，文字一個字一個字出現。
//   E／Enter／Space／滑鼠：字還在跑 → 直接顯示整句；整句已顯示 → 下一句
//   ESC：略過整段對話
// 立繪先用基本圖形畫（之後換成 Piskel 圖），說話的人亮、沒說話的人變暗。
#include "logic/Dialogue.h"

#include <string>
#include <vector>

class Game;
class Input;
class Audio;

class DialogueBox {
public:
    void start(const std::vector<DialogueLine>& lines);
    // 回傳 true = 這一幀對話剛結束
    bool update(float dt, const Input& in, Audio* audio = nullptr);   // audio：逐字時的「嗶嗶」聲
    void draw(Game& game) const;
    bool active() const { return active_; }

    static constexpr float kCharsPerSec = 32.0f;

private:
    bool lineDone() const { return shown_ >= utf8Length(lines_[index_].text); }

    std::vector<DialogueLine> lines_;   // 自己複製一份（劇情檔物件被換掉也不會出事）
    int index_ = 0;
    float shown_ = 0.0f;   // 目前顯示到第幾個字（小數 → 每幀累加）
    float t_ = 0.0f;
    int lastBlip_ = 0;
    bool active_ = false;
    std::string left_, right_;   // 左右兩邊的立繪（小燈固定在右邊）
};

// 立繪：x = 中心、bottom = 下緣，scale 1 大約 300px 高；talking = 嘴巴在動；dim = 變暗（沒在說話）
void drawPortrait(const std::string& who, float x, float bottom, float scale, float t, bool talking, bool dim, bool flip);
// 說話者代號 → 顯示名稱（婆婆 → 村長婆婆）
const char* speakerName(const std::string& who);
