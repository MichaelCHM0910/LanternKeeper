#include "core/Game.h"

#ifdef _WIN32
#include <allegro5/allegro_windows.h>
#include <imm.h>
#endif

#include "scenes/MenuScenes.h"
#include "world/Effects.h"

#include <fstream>

#include <allegro5/allegro_font.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_ttf.h>

#include <algorithm>
#include <cstdio>

bool Game::init() {
#ifdef _WIN32
    // 停用整個程式的中文輸入法。注音開著時，E、W、數字鍵會先被輸入法攔走，遊戲只收到「不明按鍵」。
    // 一定要在建立任何視窗「之前」呼叫；(DWORD)-1 = 這個程式的所有執行緒（Allegro 的視窗在另一條執行緒）
    ImmDisableIME(static_cast<DWORD>(-1));
#endif
    if (!al_init()) {
        std::fprintf(stderr, "al_init 失敗\n");
        return false;
    }
    al_install_keyboard();
    al_install_mouse();
    al_init_font_addon();
    al_init_ttf_addon();
    al_init_primitives_addon();
    al_init_image_addon();

    // 讓 assets/ 的相對路徑以執行檔所在資料夾為準
    if (ALLEGRO_PATH* p = al_get_standard_path(ALLEGRO_RESOURCES_PATH)) {
        al_change_directory(al_path_cstr(p, ALLEGRO_NATIVE_PATH_SEP));
        al_destroy_path(p);
    }

    // 這台電腦上 MSYS2 版 Allegro 的 Direct3D 會在建立視窗時當掉，改用 OpenGL
    al_set_new_display_flags(ALLEGRO_OPENGL | ALLEGRO_RESIZABLE);
    display_.reset(al_create_display(kWidth, kHeight));
    if (!display_) {
        std::fprintf(stderr, "無法建立視窗\n");
        return false;
    }
    al_set_window_title(display_.get(), "燈火守夜人 Lantern Keeper");

    timer_.reset(al_create_timer(kDt));
    queue_.reset(al_create_event_queue());
    if (!timer_ || !queue_) return false;
    al_register_event_source(queue_.get(), al_get_display_event_source(display_.get()));
    al_register_event_source(queue_.get(), al_get_timer_event_source(timer_.get()));
    al_register_event_source(queue_.get(), al_get_keyboard_event_source());
    al_register_event_source(queue_.get(), al_get_mouse_event_source());

    res_.setFontPath("assets/fonts/NotoSansTC-Regular.ttf");
    audio_.init();   // 失敗也沒關係，只是沒有聲音
    // 讀取玩家資料：設定（音量、無敵、加速…）→ 存檔（金幣、過關進度）→ 劇情對話
    loadSettings();
    save_.loadFile(savePath_);   // 沒有存檔 = 新遊戲
    if (!story_.load("assets/story/dialogue.txt")) std::fprintf(stderr, "[Game] 讀不到劇情檔 assets/story/dialogue.txt\n");
    if (story_.badLines() > 0) std::fprintf(stderr, "[Game] 劇情檔有 %d 行格式錯誤，已略過\n", story_.badLines());

    updateView();
    scenes_.request(std::make_unique<TitleScene>(*this));
    return true;
}

void Game::enableAutoShot(int scenario) {
    autoShot_ = std::make_unique<AutoShot>(scenario);
    // 自動截圖不能動到玩家真正的存檔：改用另一個檔案，而且每次都從新遊戲開始
    al_make_directory("shots");
    savePath_ = "shots/save_autoshot.txt";
    save_ = SaveData{};
    options_ = PlayOptions{};   // 腳本是照正常速度寫的
    if (scenario == 4) save_.coins = 300;   // 小鎮腳本：有錢才能拍鐵匠鋪買東西
    if (scenario == 2) save_.smith[static_cast<int>(SmithItem::Revive)] = 1;   // 死亡腳本：先看一次復活
}

void Game::useFreshSave(const std::string& path) {
    savePath_ = path;
    save_ = SaveData{};
    writeSave();
}

void Game::writeSave() {
    if (!save_.saveFile(savePath_)) std::fprintf(stderr, "[Game] 存檔失敗 %s\n", savePath_.c_str());
}

// settings.txt：一行一個「名稱 數值」，讀不到或格式不對就用預設值
void Game::loadSettings() {
    std::ifstream in("settings.txt");
    std::string key;
    float v;
    while (in >> key >> v) {
        if (key == "master") audio_.setVolume(v);
        else if (key == "music") audio_.setMusicVolume(v);
        else if (key == "sfx") audio_.setSfxVolume(v);
        else if (key == "shake") Effects::shakeScale = v > 0.5f ? 1.0f : 0.0f;
        else if (key == "god") options_.god = v > 0.5f;
        else if (key == "speed") options_.speedStep = std::clamp(static_cast<int>(v), 0, PlayOptions::kSpeedSteps - 1);
        else if (key == "difficulty") options_.difficulty = static_cast<Difficulty>(std::clamp(static_cast<int>(v), 0, kDifficulties - 1));
        else if (key == "fullscreen" && (v > 0.5f) != fullscreen_) toggleFullscreen();
    }
}

void Game::writeSettings() {
    if (autoShot_) return;   // 自動截圖測試不要改到玩家的設定
    std::ofstream out("settings.txt");
    out << "master " << audio_.volume() << "\n"
        << "music " << audio_.musicVolume() << "\n"
        << "sfx " << audio_.sfxVolume() << "\n"
        << "shake " << Effects::shakeScale << "\n"
        << "fullscreen " << (fullscreen_ ? 1 : 0) << "\n"
        << "god " << (options_.god ? 1 : 0) << "\n"
        << "speed " << options_.speedStep << "\n"
        << "difficulty " << static_cast<int>(options_.difficulty) << "\n";
}

bool Game::screenShake() const { return Effects::shakeScale > 0.5f; }
void Game::setScreenShake(bool on) { Effects::shakeScale = on ? 1.0f : 0.0f; }

void Game::resetSave() {
    save_ = SaveData{};
    writeSave();
}

void Game::toggleFullscreen() {
    fullscreen_ = !fullscreen_;
    al_set_display_flag(display_.get(), ALLEGRO_FULLSCREEN_WINDOW, fullscreen_);
    updateView();
}

void Game::updateView() {
    float dw = static_cast<float>(al_get_display_width(display_.get()));
    float dh = static_cast<float>(al_get_display_height(display_.get()));
    viewScale_ = std::min(dw / kWidth, dh / kHeight);
    viewX_ = (dw - kWidth * viewScale_) / 2;
    viewY_ = (dh - kHeight * viewScale_) / 2;
    input_.setView(viewScale_, viewX_, viewY_);
}

void Game::drawFrame() {
    ALLEGRO_TRANSFORM t;
    al_set_target_backbuffer(display_.get());
    al_identity_transform(&t);
    al_use_transform(&t);
    al_reset_clipping_rectangle();
    al_clear_to_color(al_map_rgb(0, 0, 0));   // 黑邊

    // 之後所有繪圖都用 1280x720 的座標，由這個 transform 放大到實際視窗
    al_scale_transform(&t, viewScale_, viewScale_);
    al_translate_transform(&t, viewX_, viewY_);
    al_use_transform(&t);
    al_set_clipping_rectangle(static_cast<int>(viewX_), static_cast<int>(viewY_),
                              static_cast<int>(kWidth * viewScale_ + 0.5f), static_cast<int>(kHeight * viewScale_ + 0.5f));
    scenes_.draw();
    al_reset_clipping_rectangle();
}

void Game::run() {
    al_start_timer(timer_.get());
    bool redraw = false;
    while (running_) {
        ALLEGRO_EVENT ev;
        al_wait_for_event(queue_.get(), &ev);

        if (keyLog_ && ev.type == ALLEGRO_EVENT_KEY_DOWN)
            std::fprintf(stderr, "[Key] %d %s\n", ev.keyboard.keycode, al_keycode_to_name(ev.keyboard.keycode));
        if (ev.type == ALLEGRO_EVENT_TIMER) {
            if (autoShot_) autoShot_->beforeUpdate(*this, frame_);
            // 加速：多跑幾次 update，每次的 dt 還是 1/60 秒（不是把 dt 變大，才不會有東西一步穿過牆）
            for (speedAcc_ += options_.speed(); speedAcc_ >= 1.0f; speedAcc_ -= 1.0f) {
                scenes_.update(kDt);
                input_.endFrame();   // 「剛按下」只算一次，加速時不會重複觸發
            }
            redraw = true;
            if (autoShot_) {   // 自動截圖模式：每一幀都畫，畫完檢查要不要存檔
                drawFrame();
                if (!autoShot_->afterDraw(frame_)) running_ = false;
                al_flip_display();
                redraw = false;
            }
            ++frame_;
        } else if (ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) {
            running_ = false;
        } else if (ev.type == ALLEGRO_EVENT_DISPLAY_RESIZE) {
            al_acknowledge_resize(display_.get());
            updateView();
        } else if (ev.type == ALLEGRO_EVENT_KEY_DOWN && ev.keyboard.keycode == ALLEGRO_KEY_F11) {
            toggleFullscreen();
        } else {
            input_.handle(ev);
        }

        if (redraw && al_is_event_queue_empty(queue_.get())) {
            redraw = false;
            drawFrame();
            al_flip_display();
        }
    }
}
