#pragma once
// 圖片替換機制：assets/images/<名字>.png 存在就畫圖，不存在就回傳 false，
// 呼叫的地方改用原本的 primitives 畫法。→ 用 Piskel 畫好一張就換一張，不用一次全部畫完。
//
// 圖片格式（Piskel「Export → PNG → Spritesheet」）：
//   每一格一樣大；橫向 = 動畫格（cols 由圖寬自動算出），縱向 = 方向或狀態（rows 由程式指定）。
//   例：player.png 4 列（下、左、右、上）× 4 格走路動畫，每格 32x32 → 整張 128x128。
// 名字與格式的完整清單在 README「圖片替換」。
//
// 擁有權：SpriteBank 擁有所有 bitmap（BitmapPtr，RAII），是 Game 的成員；
// 畫圖的函式只拿到 observer（SpriteBank::active()），不擁有、不釋放。
#include "core/Resources.h"

#include <map>
#include <memory>
#include <string>

struct SpriteSheet {
    BitmapPtr bmp;
    int frameW = 0, frameH = 0;
    int cols = 1, rows = 1;
};

class SpriteBank {
public:
    SpriteBank();
    ~SpriteBank();
    SpriteBank(const SpriteBank&) = delete;
    SpriteBank& operator=(const SpriteBank&) = delete;

    // 目前的 SpriteBank（Game 建立時設定）；沒有的話（例如單元測試）回傳 nullptr
    static SpriteBank* active() { return active_; }

    // 讀不到檔案回傳 nullptr；結果會記下來，不會每一幀重讀硬碟
    const SpriteSheet* get(const std::string& name, int rows);

private:
    static SpriteBank* active_;
    std::map<std::string, std::unique_ptr<SpriteSheet>> sheets_;   // nullptr = 找過了但沒有這張圖
};

namespace sprite {

struct Style {
    float alpha = 1.0f;     // 透明度（0~1）
    bool flip = false;      // 左右翻轉
    bool flash = false;     // 被打到：整個變亮
    float dim = 1.0f;       // 變暗（立繪沒說話時 0.45）
};

// 畫第 row 列的動畫：frame = (int)(t * fps) % cols；t 傳 0 = 固定第一格。
// (cx, bottom) = 圖的「腳底中心」；height = 畫出來的高度（寬度依比例）。
// 有圖 → 畫出來並回傳 true；沒有圖 → 什麼都不畫，回傳 false。
bool draw(const std::string& name, int rows, int row, float t, float fps,
          float cx, float bottom, float height, const Style& style = {});

// 這張圖存不存在（例如有圖時就不畫影子以外的東西）
bool has(const std::string& name, int rows = 1);

}  // namespace sprite
