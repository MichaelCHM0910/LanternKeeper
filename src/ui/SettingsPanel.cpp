#include "ui/SettingsPanel.h"

#include "core/Game.h"
#include "core/Input.h"
#include "ui/Draw.h"

#include <cmath>

namespace {
constexpr float kRowH = 48;

std::string percentLabel(const char* name, float v) {
    return std::string(name) + "  < " + std::to_string(static_cast<int>(std::round(v * 100))) + "% >";
}
}  // namespace

SettingsPanel::SettingsPanel(Game& game, bool withReset, float topY)
    : game_(game), withReset_(withReset), top_(topY), menu_(std::vector<std::string>(rowCount()), Game::kWidth / 2.0f, topY + 66, kRowH) {
    refresh();
}

void SettingsPanel::open() {
    menu_.setIndex(0);
    confirmReset_ = false;
    resetDone_ = false;
    refresh();
}

SettingsPanel::Row SettingsPanel::rowAt(int index) const {
    if (!withReset_ && index >= Reset) return static_cast<Row>(index + 1);
    return static_cast<Row>(index);
}

void SettingsPanel::refresh() {
    Audio& a = game_.audio();
    const PlayOptions& o = game_.options();
    for (int i = 0; i < rowCount(); ++i) {
        switch (rowAt(i)) {
        case Master: menu_.setLabel(i, percentLabel("主音量", a.volume())); break;
        case Music: menu_.setLabel(i, percentLabel("音樂", a.musicVolume())); break;
        case Sfx: menu_.setLabel(i, percentLabel("音效", a.sfxVolume())); break;
        case Fullscreen: menu_.setLabel(i, std::string("全螢幕  < ") + (game_.fullscreen() ? "開" : "關") + " >"); break;
        case Shake: menu_.setLabel(i, std::string("畫面震動  < ") + (game_.screenShake() ? "開" : "關") + " >"); break;
        case God: menu_.setLabel(i, std::string("無敵  < ") + (o.god ? "開" : "關") + " >"); break;
        case Speed: menu_.setLabel(i, "遊戲加速  < " + o.speedLabel() + " >"); break;
        case Reset:
            menu_.setLabel(i, confirmReset_ ? "確定要清除？再按一次 Enter" : (resetDone_ ? "存檔已清除" : "重置存檔（從頭開始）"));
            break;
        case Back: menu_.setLabel(i, "返回"); break;
        }
    }
}

bool SettingsPanel::update(const Input& in) {
    Audio& a = game_.audio();
    int dir = 0;   // ← → 調整數值
    if (in.pressed(ALLEGRO_KEY_LEFT) || in.pressed(ALLEGRO_KEY_A)) dir = -1;
    if (in.pressed(ALLEGRO_KEY_RIGHT) || in.pressed(ALLEGRO_KEY_D)) dir = 1;
    int pick = menu_.update(in, &a);
    Row row = rowAt(menu_.index());
    bool changed = dir != 0 || pick >= 0;
    switch (row) {
    case Master: if (dir) a.setVolume(a.volume() + 0.1f * dir); break;
    case Music: if (dir) a.setMusicVolume(a.musicVolume() + 0.1f * dir); break;
    case Sfx:
        if (dir) {
            a.setSfxVolume(a.sfxVolume() + 0.1f * dir);
            a.playSfx("coin");   // 調音效時馬上聽到大小
        }
        break;
    case Fullscreen: if (dir || pick >= 0) game_.toggleFullscreen(); break;
    case Shake: if (dir || pick >= 0) game_.setScreenShake(!game_.screenShake()); break;
    case God: if (dir || pick >= 0) game_.options().god = !game_.options().god; break;
    case Speed: if (dir || pick >= 0) game_.options().cycleSpeed(dir ? dir : 1); break;
    case Reset:
        if (pick >= 0) {   // 重置存檔要按兩次，避免誤按
            if (confirmReset_) {
                game_.resetSave();
                resetDone_ = true;
            }
            confirmReset_ = !confirmReset_;
        }
        break;
    case Back: break;
    }
    if (row != Reset) confirmReset_ = false;   // 移開就取消確認
    if (changed) refresh();
    if ((pick >= 0 && row == Back) || in.pressed(ALLEGRO_KEY_ESCAPE)) {
        game_.writeSettings();
        return true;
    }
    return false;
}

void SettingsPanel::draw(bool withBackdrop) const {
    const float cx = Game::kWidth / 2.0f;
    float bottom = top_ + 78 + rowCount() * kRowH;
    if (withBackdrop) draw::panel(cx - 300, top_, cx + 300, bottom + 40, 225);
    draw::text(game_.font(40), draw::col(255, 215, 140), cx, top_ + 14, ALLEGRO_ALIGN_CENTRE, "設定");
    menu_.draw(game_.font(28));
    // 最下面一行：選到輔助選項時說明效果，其他時候顯示操作方式
    const char* hint = "↑↓ 選擇　← → 調整　ESC 返回（F11 也能切全螢幕）";
    switch (rowAt(menu_.index())) {
    case God: hint = "不會受傷（關卡中按 F6 也能切換）"; break;
    case Speed: hint = "整個遊戲變快（關卡中按 F9 也能切換）"; break;
    default: break;
    }
    draw::text(game_.font(18), draw::col(190, 190, 200), cx, bottom, ALLEGRO_ALIGN_CENTRE, hint);
}
