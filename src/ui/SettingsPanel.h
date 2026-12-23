#pragma once
// 設定面板：主選單的「設定」和兩個暫停選單（關卡、小鎮）共用同一個元件。
// 項目參考一般動作遊戲的設定頁：主音量、音樂、音效、全螢幕、畫面震動；
// 再加上兩個輔助選項：無敵、遊戲加速。
// 改了就套用，離開面板時寫進 settings.txt（下次開遊戲還在）。
#include "ui/MenuList.h"

class Game;
class Input;

class SettingsPanel {
public:
    // withReset = true：多一列「重置存檔」（只有主選單的設定頁有，遊戲中不給按）
    SettingsPanel(Game& game, bool withReset, float topY);

    void open();                       // 從第一列開始
    bool update(const Input& in);      // 回傳 true = 玩家選了「返回」或按 ESC
    void draw(bool withBackdrop) const;

private:
    enum Row { Master, Music, Sfx, Fullscreen, Shake, God, Speed, Reset, Back };
    Row rowAt(int index) const;        // 沒有重置存檔時，後面的列往前移
    int rowCount() const { return withReset_ ? Back + 1 : Back; }
    void refresh();

    Game& game_;
    bool withReset_;
    float top_;
    MenuList menu_;
    bool confirmReset_ = false;
    bool resetDone_ = false;
};
