#pragma once
// 遊戲主程式：建立視窗、計時器、事件佇列，跑主迴圈。
#include "core/AutoShot.h"
#include "core/Audio.h"
#include "core/Input.h"
#include "core/Resources.h"
#include "core/Sprites.h"
#include "core/SceneManager.h"
#include "logic/Dialogue.h"
#include "logic/PlayOptions.h"
#include "logic/SaveData.h"

class Game {
public:
    static constexpr int kWidth = 1280;
    static constexpr int kHeight = 720;
    static constexpr float kDt = 1.0f / 60.0f;

    Game() = default;
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    bool init();
    void run();
    void quit() { running_ = false; }
    void enableAutoShot(int scenario);
    void enableKeyLog() { keyLog_ = true; }   // 除錯：把遊戲視窗收到的按鍵印到 stderr
    // 錄影、測試用：改用另一個存檔檔案，而且從新遊戲開始（不會動到 save.txt）
    void useFreshSave(const std::string& path);
    // 全螢幕：遊戲一律用 1280x720 的座標來畫，視窗變大時整個畫面等比例放大（上下或左右留黑邊）
    void toggleFullscreen();
    bool fullscreen() const { return fullscreen_; }

    Input& input() { return input_; }
    Audio& audio() { return audio_; }
    SceneManager& scenes() { return scenes_; }
    ALLEGRO_FONT* font(int size) { return res_.font(size); }
    ALLEGRO_FONT* boldFont(int size) { return res_.boldFont(size); }

    // ---- 存檔（金幣、已通過的關卡、鐵匠鋪等級、看過的劇情）----
    SaveData& save() { return save_; }
    void writeSave();                 // 寫到 save.txt
    void resetSave();                 // 新遊戲：清空存檔
    const DialogueScript& story() const { return story_; }   // 劇情對話（assets/story/dialogue.txt）
    // ---- 設定（音量、全螢幕、畫面震動）存在 settings.txt，和存檔分開 ----
    void writeSettings();
    bool screenShake() const;
    void setScreenShake(bool on);
    // ---- 遊玩輔助選項：無敵、加速 ----
    PlayOptions& options() { return options_; }
    int unlockedStage() const { return save_.unlockedStage(); }   // 告示板可以選到第幾關

private:
    // 成員依宣告順序建構、反序解構：
    // scenes_ 最先被釋放（裡面可能有 bitmap），display_ 最後才關掉。
    DisplayPtr display_;
    TimerPtr timer_;
    QueuePtr queue_;
    Resources res_;
    SpriteBank sprites_;   // assets/images/*.png（沒有圖就用程式畫）
    Audio audio_;
    Input input_;
    SceneManager scenes_;
    void loadSettings();
    void updateView();   // 視窗大小改變 → 重新計算縮放比例與黑邊
    void drawFrame();

    bool running_ = true;
    bool fullscreen_ = false;
    bool keyLog_ = false;
    float viewScale_ = 1.0f, viewX_ = 0.0f, viewY_ = 0.0f;
    int frame_ = 0;
    std::unique_ptr<AutoShot> autoShot_;   // 只有 --autoshot 時才有
    PlayOptions options_;
    float speedAcc_ = 0.0f;   // 加速用：累積還要跑幾次 update
    SaveData save_;
    std::string savePath_ = "save.txt";
    DialogueScript story_;
};
