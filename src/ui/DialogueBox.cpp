#include "ui/DialogueBox.h"

#include "core/Audio.h"
#include "core/Game.h"
#include "core/Input.h"
#include "core/Sprites.h"
#include "ui/Draw.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>

using draw::col;

// ============================================================
//  對話框
// ============================================================
void DialogueBox::start(const std::vector<DialogueLine>& lines) {
    lines_ = lines;
    index_ = 0;
    shown_ = 0;
    t_ = 0;
    active_ = !lines_.empty();
    left_.clear();
    right_.clear();
    for (const auto& l : lines_) {
        if (l.speaker == "小燈") right_ = "小燈";
        else if (l.speaker != "旁白" && left_.empty()) left_ = l.speaker;
    }
}

bool DialogueBox::update(float dt, const Input& in, Audio* audio) {
    if (!active_) return false;
    t_ += dt;
    shown_ += dt * kCharsPerSec;
    // 每打出 3 個字嗶一聲（旁白不嗶）
    if (audio && !lineDone() && lines_[index_].speaker != "旁白" && static_cast<int>(shown_) / 3 != lastBlip_) {
        lastBlip_ = static_cast<int>(shown_) / 3;
        audio->playSfx("talk");
    }
    if (in.pressed(ALLEGRO_KEY_ESCAPE)) {   // 略過整段
        active_ = false;
        return true;
    }
    bool next = in.pressed(ALLEGRO_KEY_E) || in.pressed(ALLEGRO_KEY_ENTER) || in.pressed(ALLEGRO_KEY_SPACE) || in.mouseClicked();
    if (!next) return false;
    if (!lineDone()) {   // 字還在跑：先把整句顯示出來
        shown_ = static_cast<float>(utf8Length(lines_[index_].text));
        return false;
    }
    ++index_;
    shown_ = 0;
    if (index_ >= static_cast<int>(lines_.size())) {
        active_ = false;
        return true;
    }
    // 有第三個人插話時（例如結局的鐵匠），左邊的立繪換成他
    const std::string& who = lines_[index_].speaker;
    if (who != "小燈" && who != "旁白") left_ = who;
    return false;
}

void DialogueBox::draw(Game& game) const {
    if (!active_) return;
    const float W = Game::kWidth, H = Game::kHeight;
    const DialogueLine& line = lines_[index_];
    const bool narrator = line.speaker == "旁白";
    const bool typing = !lineDone();

    al_draw_filled_rectangle(0, 0, W, H, col(0, 0, 10, 80));
    // 立繪：說話的人亮、比較大一點；嘴巴只有在字還在跑的時候動
    if (!left_.empty()) {
        bool speaking = line.speaker == left_;
        drawPortrait(left_, 250, 560, speaking ? 1.0f : 0.95f, t_, speaking && typing, !speaking, false);
    }
    if (!right_.empty()) {
        bool speaking = line.speaker == right_;
        drawPortrait(right_, 1030, 560, speaking ? 1.0f : 0.95f, t_, speaking && typing, !speaking, true);
    }

    // 對話框
    const float x1 = 40, y1 = 540, x2 = W - 40, y2 = H - 18;
    al_draw_filled_rounded_rectangle(x1, y1, x2, y2, 10, 10, col(16, 14, 24, 235));
    al_draw_rounded_rectangle(x1, y1, x2, y2, 10, 10, col(220, 180, 110, 200), 2.5f);
    al_draw_rounded_rectangle(x1 + 5, y1 + 5, x2 - 5, y2 - 5, 7, 7, col(220, 180, 110, 60), 1);

    // 名牌：小燈在右邊，其他人在左邊
    if (!narrator) {
        const char* name = speakerName(line.speaker);
        ALLEGRO_FONT* nf = game.boldFont(24);
        float nw = static_cast<float>(al_get_text_width(nf, name)) + 40;
        bool right = line.speaker == "小燈";
        float nx = right ? x2 - 30 - nw : x1 + 30;
        al_draw_filled_rounded_rectangle(nx, y1 - 22, nx + nw, y1 + 14, 6, 6, col(120, 70, 40));
        al_draw_rounded_rectangle(nx, y1 - 22, nx + nw, y1 + 14, 6, 6, col(240, 200, 130), 2);
        draw::text(nf, col(255, 235, 200), nx + nw / 2, y1 - 19, ALLEGRO_ALIGN_CENTRE, name);
    }

    // 文字：只畫已經「打出來」的字；中文逐字換行，前綴的換行位置和整句一樣，不會跳動
    std::string visible = utf8Prefix(line.text, static_cast<int>(shown_));
    ALLEGRO_COLOR tc = narrator ? col(225, 215, 195) : col(245, 242, 235);
    draw::wrapText(game.font(26), tc, x1 + 44, y1 + 32, x2 - x1 - 88, 40, visible, 0);

    // 提示
    if (!typing && std::fmod(t_, 0.8f) < 0.55f) {
        float ax = x2 - 40, ay = y2 - 30;
        al_draw_filled_triangle(ax - 9, ay - 6, ax + 9, ay - 6, ax, ay + 5, col(255, 210, 140));
    }
    draw::text(game.font(16), col(170, 165, 180), x1 + 24, y2 - 28, 0,
               "E／Enter 下一句　ESC 略過　（" + std::to_string(index_ + 1) + "/" + std::to_string(lines_.size()) + "）");
}

const char* speakerName(const std::string& who) {
    if (who == "婆婆") return "村長婆婆";
    if (who == "鐵匠") return "鐵匠阿鋼";
    if (who == "小燈") return "小燈";
    return who.c_str();
}

// ============================================================
//  立繪（之後換成 Piskel 圖；現在用基本圖形組合）
//  座標以「下緣中心」為原點、往上是負的，scale = 1 時大約 300px 高
// ============================================================
namespace {
struct Painter {
    float x, bottom, sc;
    float dir;    // flip 時 x 方向相反（面向另一邊）
    float light;  // 1 = 正常，沒說話時變暗
    float px(float dx) const { return x + dx * sc * dir; }
    float py(float dy) const { return bottom + dy * sc; }
    ALLEGRO_COLOR c(int r, int g, int b, int a = 255) const {
        return col(static_cast<int>(r * light), static_cast<int>(g * light), static_cast<int>(b * light), a);
    }
    void circle(float dx, float dy, float r, ALLEGRO_COLOR k) const { al_draw_filled_circle(px(dx), py(dy), r * sc, k); }
    void ellipse(float dx, float dy, float rx, float ry, ALLEGRO_COLOR k) const {
        al_draw_filled_ellipse(px(dx), py(dy), rx * sc, ry * sc, k);
    }
    void rect(float ax, float ay, float bx, float by, ALLEGRO_COLOR k) const {
        al_draw_filled_rectangle(std::min(px(ax), px(bx)), py(ay), std::max(px(ax), px(bx)), py(by), k);
    }
    void tri(float ax, float ay, float bx, float by, float cx, float cy, ALLEGRO_COLOR k) const {
        al_draw_filled_triangle(px(ax), py(ay), px(bx), py(by), px(cx), py(cy), k);
    }
    void quad(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, ALLEGRO_COLOR k) const {
        tri(ax, ay, bx, by, cx, cy, k);
        tri(ax, ay, cx, cy, dx, dy, k);
    }
    void line(float ax, float ay, float bx, float by, ALLEGRO_COLOR k, float w) const {
        al_draw_line(px(ax), py(ay), px(bx), py(by), k, w * sc);
    }
    // 開口朝下的弧線（笑眼、微笑）
    void smile(float dx, float dy, float r, ALLEGRO_COLOR k, float w, bool up = false) const {
        float a0 = up ? static_cast<float>(ALLEGRO_PI) * 1.15f : static_cast<float>(ALLEGRO_PI) * 0.15f;
        al_draw_arc(px(dx), py(dy), r * sc, a0, static_cast<float>(ALLEGRO_PI) * 0.7f, k, w * sc);
    }
};

void drawEyes(const Painter& P, float y, float gap, float t, ALLEGRO_COLOR iris) {
    bool blink = std::fmod(t + 0.7f, 3.6f) < 0.12f;
    for (int s = -1; s <= 1; s += 2) {
        float ex = s * gap;
        if (blink) {
            P.line(ex - 9, y, ex + 9, y, P.c(50, 40, 40), 3);
            continue;
        }
        P.ellipse(ex, y, 9, 11, P.c(250, 250, 250));
        P.ellipse(ex + 1.5f, y + 1, 6.5f, 8.5f, iris);
        P.circle(ex + 3, y - 3, 2.5f, P.c(255, 255, 255));
    }
}

void drawMouth(const Painter& P, float y, float t, bool talking, float w) {
    if (talking) {
        float open = 2.5f + 4.0f * std::fabs(std::sin(t * 18));
        P.ellipse(0, y, w * 0.6f, open, P.c(150, 60, 60));
    } else {
        P.smile(0, y - 6, w, P.c(140, 70, 60), 2.5f);
    }
}

void drawKeeper(const Painter& P, float t, bool talking) {
    // 身體：藍色斗篷 + 米白內衣 + 紅色圍巾
    P.quad(-70, -112, 70, -112, 104, 0, -104, 0, P.c(52, 70, 120));
    P.tri(-26, -112, 26, -112, 0, -58, P.c(225, 215, 195));
    P.ellipse(0, -112, 46, 13, P.c(200, 90, 60));
    P.quad(18, -110, 34, -108, 40, -66, 24, -68, P.c(180, 76, 52));   // 圍巾尾巴
    // 手上的燈籠（另一隻手舉著）
    P.line(80, -96, 80, -76, P.c(70, 56, 44), 3);
    P.circle(80, -58, 34, P.c(255, 180, 80, 50));
    P.rect(66, -76, 94, -40, P.c(240, 150, 60));
    P.rect(72, -70, 88, -46, P.c(255, 235, 170));
    P.rect(64, -80, 96, -76, P.c(80, 60, 44));
    // 頭髮（後）、脖子、臉
    P.ellipse(0, -182, 58, 60, P.c(58, 40, 36));
    P.rect(-13, -132, 13, -106, P.c(225, 188, 155));
    P.ellipse(0, -172, 50, 54, P.c(242, 208, 174));
    // 瀏海
    P.tri(-50, -200, -10, -214, -40, -168, P.c(58, 40, 36));
    P.tri(-20, -214, 24, -214, 4, -182, P.c(58, 40, 36));
    P.tri(14, -214, 52, -200, 42, -170, P.c(58, 40, 36));
    // 斗笠
    P.ellipse(0, -206, 98, 14, P.c(140, 110, 60));
    P.tri(-104, -208, 104, -208, 0, -286, P.c(186, 152, 92));
    P.line(-72, -230, 72, -230, P.c(150, 116, 64), 3);
    P.line(0, -284, 0, -210, P.c(160, 126, 72), 2);
    // 五官
    drawEyes(P, -168, 20, t, P.c(70, 50, 40));
    P.line(-30, -186, -12, -188, P.c(70, 48, 40), 3);
    P.line(12, -188, 30, -186, P.c(70, 48, 40), 3);
    P.circle(-34, -150, 8, P.c(240, 160, 150, 120));
    P.circle(34, -150, 8, P.c(240, 160, 150, 120));
    drawMouth(P, -140, t, talking, 9);
}

void drawGranny(const Painter& P, float t, bool talking) {
    // 身體：紫褐色衣服 + 米色披肩（有點駝背）
    P.quad(-62, -100, 62, -100, 96, 0, -96, 0, P.c(106, 74, 104));
    P.quad(-70, -104, 70, -104, 82, -56, -82, -56, P.c(176, 146, 112));
    for (int i = -2; i <= 2; ++i) P.circle(i * 26.0f, -76, 4, P.c(140, 104, 80));   // 披肩花紋
    P.tri(-16, -104, 16, -104, 0, -70, P.c(150, 110, 130));
    // 頭髮（後）＋髮髻
    P.ellipse(0, -172, 54, 54, P.c(196, 196, 204));
    P.circle(0, -226, 26, P.c(206, 206, 214));
    P.line(-30, -236, 34, -218, P.c(120, 80, 50), 3);   // 髮簪
    P.circle(36, -217, 5, P.c(210, 60, 60));
    // 脖子、臉
    P.rect(-12, -124, 12, -100, P.c(220, 186, 156));
    P.ellipse(0, -164, 46, 50, P.c(234, 202, 172));
    P.tri(-46, -184, 0, -214, -44, -156, P.c(196, 196, 204));   // 兩側頭髮
    P.tri(46, -184, 0, -214, 44, -156, P.c(196, 196, 204));
    // 瞇瞇笑眼 + 皺紋 + 圓眼鏡
    ALLEGRO_COLOR line = P.c(90, 64, 56);
    P.smile(-18, -166, 9, line, 3, true);
    P.smile(18, -166, 9, line, 3, true);
    al_draw_circle(P.px(-18), P.py(-164), 15 * P.sc, P.c(120, 90, 60), 2 * P.sc);
    al_draw_circle(P.px(18), P.py(-164), 15 * P.sc, P.c(120, 90, 60), 2 * P.sc);
    P.line(-3, -164, 3, -164, P.c(120, 90, 60), 2);
    P.line(-40, -160, -34, -156, line, 1.5f);
    P.line(40, -160, 34, -156, line, 1.5f);
    P.line(-14, -194, 14, -194, P.c(200, 160, 140), 1.5f);
    P.circle(-30, -146, 7, P.c(240, 160, 150, 110));
    P.circle(30, -146, 7, P.c(240, 160, 150, 110));
    drawMouth(P, -134, t, talking, 10);
}

void drawSmith(const Painter& P, float t, bool talking) {
    // 壯碩的身體：深色背心 + 皮圍裙 + 手臂
    P.quad(-92, -118, 92, -118, 128, 0, -128, 0, P.c(206, 156, 116));   // 肩膀、手臂（膚色）
    P.quad(-60, -118, 60, -118, 76, 0, -76, 0, P.c(58, 58, 68));
    P.quad(-50, -84, 50, -84, 62, 0, -62, 0, P.c(134, 92, 58));          // 圍裙
    P.line(-50, -84, -38, -118, P.c(100, 66, 40), 5);
    P.line(50, -84, 38, -118, P.c(100, 66, 40), 5);
    P.circle(-96, -70, 4, P.c(60, 50, 50, 140));                         // 煤灰
    // 脖子、頭
    P.rect(-22, -140, 22, -112, P.c(196, 146, 108));
    P.ellipse(0, -182, 54, 56, P.c(212, 162, 122));
    // 刺刺的短髮 + 紅頭巾
    for (int i = -2; i <= 2; ++i) P.tri(i * 20.0f - 14, -222, i * 20.0f + 14, -222, i * 20.0f + 4, -246, P.c(40, 32, 30));
    P.ellipse(0, -224, 50, 16, P.c(40, 32, 30));
    P.rect(-54, -218, 54, -202, P.c(196, 60, 48));
    P.tri(50, -214, 78, -224, 74, -200, P.c(176, 50, 40));   // 頭巾結
    // 粗眉、小眼、鬍子
    P.line(-34, -190, -10, -186, P.c(40, 30, 28), 5);
    P.line(10, -186, 34, -190, P.c(40, 30, 28), 5);
    drawEyes(P, -174, 21, t, P.c(50, 40, 36));
    P.ellipse(0, -144, 46, 26, P.c(54, 38, 32));
    P.ellipse(0, -158, 24, 8, P.c(54, 38, 32));   // 八字鬍
    P.circle(34, -166, 5, P.c(80, 70, 70, 120));   // 臉上的煤灰
    if (talking) {
        drawMouth(P, -146, t, true, 10);
    } else {
        P.rect(-12, -150, 12, -142, P.c(245, 240, 230));   // 咧嘴笑
    }
}
}  // namespace

void drawPortrait(const std::string& who, float x, float bottom, float scale, float t, bool talking, bool dim, bool flip) {
    Painter P{x, bottom, scale, flip ? -1.0f : 1.0f, dim ? 0.45f : 1.0f};
    // 呼吸：輕輕上下
    P.bottom += std::sin(t * 2.2f) * 2.0f;
    // 有圖就畫圖：portrait_<名字>.png，1 列；說話時在各格之間切換（例如閉嘴、張嘴兩格）
    const char* file = who == "小燈" ? "portrait_keeper" : who == "婆婆" ? "portrait_granny"
                     : who == "鐵匠" ? "portrait_smith" : nullptr;
    if (file && sprite::draw(file, 1, 0, talking ? t : 0.0f, 8.0f, x, P.bottom, 320 * scale,
                             {1.0f, flip, false, P.light}))
        return;
    if (who == "小燈") drawKeeper(P, t, talking);
    else if (who == "婆婆") drawGranny(P, t, talking);
    else if (who == "鐵匠") drawSmith(P, t, talking);
}
