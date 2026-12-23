#include "scenes/TownScene.h"

#include "core/Game.h"
#include "core/Input.h"
#include "scenes/GameScene.h"
#include "scenes/MenuScenes.h"
#include "town/Npc.h"
#include "ui/Draw.h"
#include "world/Level.h"

#include <allegro5/allegro_primitives.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <queue>

using draw::col;
using draw::fade;

namespace {
constexpr float kTile = TileMap::kTile;
}

TownScene::TownScene(Game& game) : Scene(game), menu_({"繼續", "設定", "回主選單"}, Game::kWidth / 2.0f, 290), settings_(game, false, 50) {
    loadFailed_ = !map_.load("assets/maps/town.txt");
    if (loadFailed_) {
        std::fprintf(stderr, "[Town] 無法讀取 assets/maps/town.txt\n");
        return;
    }
    map_.setTheme(0);
    light_.init(Game::kWidth, Game::kHeight);
    player_.pos = map_.playerStart();
    player_.speed = 200.0f;   // 小鎮裡走快一點
    player_.facing = {0.0f, -1.0f};

    Vec2 p;
    if (map_.marker('G', p)) npcs_.push_back(std::make_unique<Granny>(p));
    if (map_.marker('B', p)) npcs_.push_back(std::make_unique<Smith>(p));
    if (map_.marker('N', p)) npcs_.push_back(std::make_unique<NoticeBoard>(p));
    findBuildings();
    addTownsfolk();
    cam_.snap(player_.pos, map_.pixelW(), map_.pixelH());
}

// 兩間民宅：門口各站一位村民、門可以敲；幾個木桶裡藏了金幣
void TownScene::addTownsfolk() {
    std::vector<const Building*> houses;
    for (const Building& b : buildings_)
        if (b.style == Building::Style::House) houses.push_back(&b);
    std::sort(houses.begin(), houses.end(), [](const Building* x, const Building* y) { return x->x0 < y->x0; });
    if (houses.size() >= 2) {
        const Building& l = *houses[0];
        const Building& r = *houses[1];
        auto door = [](const Building& b) { return Vec2{(b.x0 + b.x1 + 1) * kTile / 2, (b.y1 + 1) * kTile + 8}; };
        npcs_.push_back(std::make_unique<HouseDoor>(door(l), "福嬸家", "door_fu", 15));
        npcs_.push_back(std::make_unique<HouseDoor>(door(r), "小蓮家", "door_lian", 20));
        npcs_.push_back(std::make_unique<Villager>(Vec2{(l.x0 + 1.0f) * kTile, (l.y1 + 1.5f) * kTile}, "阿福伯", "npc_farmer", "fu", 40.0f));
        npcs_.push_back(std::make_unique<Villager>(Vec2{(r.x1 + 1.5f) * kTile, (r.y1 + 1.5f) * kTile}, "小蓮", "npc_girl", "lian", 40.0f));
    }
    struct Spot { int tx, ty, coins; };
    static const Spot kStash[] = {{5, 9, 10}, {19, 22, 15}, {41, 8, 20}};   // 不要放在告示板旁邊（會搶走 E）
    for (const Spot& sp : kStash) {
        if (map_.at(sp.tx, sp.ty) != 'T') continue;   // 地圖改過、這格不是木桶就不放
        std::string id = "stash_" + std::to_string(sp.tx) + "_" + std::to_string(sp.ty);
        npcs_.push_back(std::make_unique<Stash>(TileMap::tileCenter(sp.tx, sp.ty), id, sp.coins, game_.save().seen.count(id) > 0));
    }
}

void TownScene::giveCoins(int n, const std::string& message) {
    game_.save().coins += n;
    game_.writeSave();
    game_.audio().playSfx("coin");
    showBanner(message, "金幣可以在鐵匠鋪買永久強化", 3.0f);
}

TownScene::~TownScene() = default;   // Npc 在這裡是完整型別

void TownScene::onEnter() {
    game_.audio().playMusic("town");
    if (loadFailed_) return;
    const SaveData& s = game_.save();
    // 自動播放的劇情：第一次來小鎮 → 開場；剛過關回來 → 那一關的「關卡後」對話
    if (!s.seen.count("intro")) {
        playDialogue("intro", [this] {
            game_.save().seen.insert("task1");   // 開場已經交代了第一個任務
            game_.writeSave();
            showBanner("到南邊路口的告示板出發", "靠近村民或告示板按 E 互動；鐵匠鋪可以用金幣買永久強化");
        });
        return;
    }
    for (int n = 1; n <= std::min(2, s.cleared); ++n) {
        std::string id = "after" + std::to_string(n);
        if (s.seen.count(id)) continue;
        playDialogue(id, [this, n] {
            game_.save().seen.insert("task" + std::to_string(n + 1));   // 關卡後的對話也交代了下一個任務
            game_.writeSave();
            showBanner(std::string("第 ") + std::to_string(n + 1) + " 夜．" + Level::stageName(n + 1) + " 已解鎖",
                       "先去鐵匠鋪看看，準備好了就到告示板出發");
        });
        return;
    }
}

// 用 BFS 找出地圖上每一塊連在一起的 H（一塊 = 一棟房子），記錄範圍
void TownScene::findBuildings() {
    const int W = map_.width(), H = map_.height();
    std::vector<bool> seen(static_cast<size_t>(W) * H, false);
    Vec2 granny, smith;
    bool hasG = map_.marker('G', granny), hasB = map_.marker('B', smith);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            if (map_.at(x, y) != 'H' || seen[static_cast<size_t>(y) * W + x]) continue;
            Building b{x, y, x, y, Building::Style::House};
            std::queue<std::pair<int, int>> q;
            q.push({x, y});
            seen[static_cast<size_t>(y) * W + x] = true;
            while (!q.empty()) {
                auto [cx, cy] = q.front();
                q.pop();
                b.x0 = std::min(b.x0, cx); b.x1 = std::max(b.x1, cx);
                b.y0 = std::min(b.y0, cy); b.y1 = std::max(b.y1, cy);
                const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
                for (int k = 0; k < 4; ++k) {
                    int nx = cx + dx[k], ny = cy + dy[k];
                    if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                    if (map_.at(nx, ny) != 'H' || seen[static_cast<size_t>(ny) * W + nx]) continue;
                    seen[static_cast<size_t>(ny) * W + nx] = true;
                    q.push({nx, ny});
                }
            }
            // 門口前面站著誰 → 這是誰的房子
            auto inFront = [&b](Vec2 p) {
                int tx = TileMap::toTile(p.x), ty = TileMap::toTile(p.y);
                return tx >= b.x0 - 1 && tx <= b.x1 + 1 && ty > b.y1 && ty <= b.y1 + 3;
            };
            if (b.x1 - b.x0 <= 1 && b.y1 - b.y0 <= 1) b.style = Building::Style::Shrine;
            else if (hasG && inFront(granny)) b.style = Building::Style::Chief;
            else if (hasB && inFront(smith)) b.style = Building::Style::Smithy;
            buildings_.push_back(b);
        }
    }
}

void TownScene::showBanner(const std::string& text, const std::string& sub, float seconds) {
    banner_ = text;
    bannerSub_ = sub;
    bannerTime_ = seconds;
}

void TownScene::playDialogue(const std::string& id, std::function<void()> then) {
    const auto& lines = game_.story().get(id);
    game_.save().seen.insert(id);
    game_.writeSave();
    if (lines.empty()) {   // 劇情檔裡沒有這段：直接做後面的事
        if (then) then();
        return;
    }
    dialogueId_ = id;
    afterDialogue_ = std::move(then);
    dialogue_.start(lines);
    mode_ = Mode::Dialogue;
}

void TownScene::openShop() {
    mode_ = Mode::Shop;
    shopIndex_ = 0;
    shopMsg_.clear();
    shopMsgTime_ = 0;
}

void TownScene::openBoard() {
    mode_ = Mode::Board;
    boardIndex_ = std::min(game_.unlockedStage(), 3) - 1;   // 預設選最新的一關
}

void TownScene::startStage(int stage) {
    if (leaving_) return;
    std::string id = "before" + std::to_string(stage);
    auto go = [this, stage] {
        leaving_ = true;
        game_.scenes().request(std::make_unique<GameScene>(game_, stage));
    };
    if (!game_.save().seen.count(id)) playDialogue(id, go);   // 第一次出發前有一小段劇情
    else go();
}

std::string TownScene::currentGoal() const {
    const SaveData& s = game_.save();
    if (s.cleared >= 3) return "小鎮恢復了和平。告示板可以重玩任何一夜";
    int n = s.cleared + 1;
    if (!s.seen.count("task" + std::to_string(n))) return "去找村長婆婆說話";
    return std::string("到南邊路口的告示板，出發前往第 ") + std::to_string(n) + " 夜．" + Level::stageName(n);
}

// ============================================================
//  更新
// ============================================================
void TownScene::update(float dt) {
    Input& in = game_.input();
    t_ += dt;
    if (loadFailed_) {
        if (in.anyKeyPressed()) game_.scenes().request(std::make_unique<MenuScene>(game_));
        return;
    }
    if (bannerTime_ > 0) bannerTime_ -= dt;
    if (shopMsgTime_ > 0) shopMsgTime_ -= dt;
    if (shopFlash_ > 0) shopFlash_ -= dt;
    for (auto& n : npcs_) n->update(dt);

    switch (mode_) {
    case Mode::Walk:
        updateWalk(dt, in);
        break;
    case Mode::Dialogue:
        if (dialogue_.update(dt, in, &game_.audio())) {
            mode_ = Mode::Walk;
            // 先把 then 拿出來再清空：then 裡面可能又開一段新對話（會設定新的 afterDialogue_）
            std::function<void()> then = std::move(afterDialogue_);
            afterDialogue_ = nullptr;
            if (then) then();
        }
        break;
    case Mode::Shop:
        updateShop(in);
        break;
    case Mode::Board:
        updateBoard(in);
        break;
    case Mode::Menu:
        updateMenu(in);
        break;
    }
    cam_.follow(player_.pos, map_.pixelW(), map_.pixelH(), dt);
}

void TownScene::updateWalk(float dt, const Input& in) {
    if (in.pressed(ALLEGRO_KEY_ESCAPE)) {
        mode_ = Mode::Menu;
        menu_.setIndex(0);
        settingsOpen_ = false;
        return;
    }
    player_.handleInput(in);
    player_.walk(map_, dt);
    // NPC 擋路：重疊時把主角推出去
    for (auto& n : npcs_) {
        Vec2 c = n->center();
        Vec2 d = player_.pos - c;
        float minD = n->radius + player_.radius;
        float len = d.length();
        if (n->radius > 0 && len < minD && len > 0.001f) {
            Vec2 pushed = c + d / len * minD;
            if (!map_.circleHitsSolid(pushed, player_.radius)) player_.pos = pushed;
        }
    }
    // 找最近、在對話範圍內的 NPC
    near_ = nullptr;
    float best = 1e9f;
    for (auto& n : npcs_) {
        float d = distSq(player_.pos, n->center());
        if (d < n->talkRange * n->talkRange && d < best) {
            best = d;
            near_ = n.get();
        }
    }
    // E、Enter、空白鍵都可以互動（避免某個鍵被輸入法吃掉就卡住）
    if (near_ && (in.pressed(ALLEGRO_KEY_E) || in.pressed(ALLEGRO_KEY_ENTER) || in.pressed(ALLEGRO_KEY_SPACE))) {
        player_.moveDir = {};
        game_.audio().playSfx("select");
        near_->interact(*this);   // 多型：婆婆說話、鐵匠開店、告示板選關
        return;
    }
    // 走到南邊出口 → 提醒要從告示板出發，順便打開告示板
    if (player_.pos.y > map_.pixelH() - kTile * 1.2f) {
        player_.pos.y -= kTile * 0.8f;
        player_.moveDir = {};
        openBoard();
    }
}

void TownScene::updateShop(const Input& in) {
    const int rows = kSmithItems + 1;   // 最後一列是「離開」
    int before = shopIndex_;
    if (in.pressed(ALLEGRO_KEY_UP) || in.pressed(ALLEGRO_KEY_W)) shopIndex_ = (shopIndex_ + rows - 1) % rows;
    if (in.pressed(ALLEGRO_KEY_DOWN) || in.pressed(ALLEGRO_KEY_S)) shopIndex_ = (shopIndex_ + 1) % rows;
    // 滑鼠：移到哪一列就選哪一列
    const float top = 190, rowH = 66, left = 440, right = 1220;
    Vec2 m = in.mouse();
    int hover = -1;
    if (m.x > left && m.x < right && m.y > top && m.y < top + rows * rowH) hover = static_cast<int>((m.y - top) / rowH);
    if (hover >= 0 && in.mouseMoved()) shopIndex_ = hover;
    if (shopIndex_ != before) game_.audio().playSfx("button");

    bool confirm = in.pressed(ALLEGRO_KEY_ENTER) || in.pressed(ALLEGRO_KEY_SPACE) || in.pressed(ALLEGRO_KEY_E) ||
                   (in.mouseClicked() && hover >= 0);
    if (in.pressed(ALLEGRO_KEY_ESCAPE) || (confirm && shopIndex_ == kSmithItems)) {
        mode_ = Mode::Walk;
        return;
    }
    if (!confirm) return;
    SaveData& s = game_.save();
    SmithItem it = static_cast<SmithItem>(shopIndex_);
    int price = smithPrice(it, s.level(it));
    if (price < 0) {
        shopMsg_ = "這個已經強化到最高級了！";
        shopMsgOk_ = false;
        game_.audio().playSfx("denied");
    } else if (smithBuy(s, it)) {
        game_.writeSave();   // 買完馬上存檔
        game_.audio().playSfx("buy");
        shopMsg_ = std::string("「") + smithName(it) + "」強化到 Lv" + std::to_string(s.level(it)) + "！";
        shopMsgOk_ = true;
        shopFlash_ = 0.4f;
    } else {
        shopMsg_ = "金幣不夠……還差 " + std::to_string(price - s.coins) + " 枚。";
        shopMsgOk_ = false;
        game_.audio().playSfx("denied");
    }
    shopMsgTime_ = 2.5f;
}

namespace {
// 告示板上三個難度按鈕的位置（update 判斷滑鼠、draw 畫圖共用同一組數字）
constexpr float kDiffW = 120, kDiffH = 32, kDiffY = 170, kDiffGap = 14;
float difficultyX(int i) { return Game::kWidth / 2.0f - (kDifficulties * kDiffW + (kDifficulties - 1) * kDiffGap) / 2 + i * (kDiffW + kDiffGap); }
}  // namespace

void TownScene::updateBoard(const Input& in) {
    const int rows = 4;   // 三關 + 取消
    int before = boardIndex_;
    if (in.pressed(ALLEGRO_KEY_UP) || in.pressed(ALLEGRO_KEY_W)) boardIndex_ = (boardIndex_ + rows - 1) % rows;
    if (in.pressed(ALLEGRO_KEY_DOWN) || in.pressed(ALLEGRO_KEY_S)) boardIndex_ = (boardIndex_ + 1) % rows;
    const float top = 230, rowH = 92, left = 340, right = 940;
    Vec2 m = in.mouse();
    int hover = -1;
    if (m.x > left && m.x < right && m.y > top && m.y < top + rows * rowH) hover = static_cast<int>((m.y - top) / rowH);
    if (hover >= 0 && in.mouseMoved()) boardIndex_ = hover;
    if (boardIndex_ != before) game_.audio().playSfx("button");
    // 難度：← → 切換，或直接用滑鼠點
    Difficulty& diff = game_.options().difficulty;
    const Difficulty oldDiff = diff;
    if (in.pressed(ALLEGRO_KEY_LEFT) || in.pressed(ALLEGRO_KEY_A)) diff = cycleDifficulty(diff, -1);
    if (in.pressed(ALLEGRO_KEY_RIGHT) || in.pressed(ALLEGRO_KEY_D)) diff = cycleDifficulty(diff, 1);
    for (int i = 0; i < kDifficulties; ++i) {
        float x = difficultyX(i);
        if (in.mouseClicked() && m.x > x && m.x < x + kDiffW && m.y > kDiffY && m.y < kDiffY + kDiffH) diff = static_cast<Difficulty>(i);
    }
    if (diff != oldDiff) {
        game_.audio().playSfx("button");
        game_.writeSettings();   // 記住這次選的難度
    }
    // 數字鍵 1／2／3：直接選那一夜並出發（數字鍵盤也可以，Input 已經把 PAD_1 對應到 1）
    int hot = -1;
    for (int k = 0; k < 3; ++k)
        if (in.pressed(ALLEGRO_KEY_1 + k)) hot = k;
    if (hot >= 0) boardIndex_ = hot;
    bool confirm = hot >= 0 || in.pressed(ALLEGRO_KEY_ENTER) || in.pressed(ALLEGRO_KEY_SPACE) || in.pressed(ALLEGRO_KEY_E) ||
                   (in.mouseClicked() && hover >= 0);
    if (in.pressed(ALLEGRO_KEY_ESCAPE) || (confirm && boardIndex_ == 3)) {
        mode_ = Mode::Walk;
        return;
    }
    if (confirm && boardIndex_ + 1 > game_.unlockedStage()) game_.audio().playSfx("denied");
    if (confirm && boardIndex_ + 1 <= game_.unlockedStage()) {
        game_.audio().playSfx("select");
        mode_ = Mode::Walk;
        startStage(boardIndex_ + 1);
    }
}

void TownScene::updateMenu(const Input& in) {
    if (settingsOpen_) {
        if (settings_.update(in)) settingsOpen_ = false;
        return;
    }
    int pick = menu_.update(in, &game_.audio());
    if (in.pressed(ALLEGRO_KEY_ESCAPE)) pick = 0;
    if (pick == 0) mode_ = Mode::Walk;
    if (pick == 1) {
        settingsOpen_ = true;
        settings_.open();
    }
    if (pick == 2 && !leaving_) {
        leaving_ = true;
        game_.scenes().request(std::make_unique<MenuScene>(game_));
    }
}

// ============================================================
//  繪製
// ============================================================
void TownScene::drawLamp(Vec2 w) const {
    Vec2 s = cam_.toScreen(w);
    float bottom = s.y + kTile / 2 - 2;
    al_draw_filled_ellipse(s.x, bottom, 9, 3, col(0, 0, 0, 90));
    al_draw_filled_rectangle(s.x - 2, bottom - 44, s.x + 2, bottom, col(60, 50, 44));
    al_draw_line(s.x, bottom - 44, s.x + 10, bottom - 44, col(60, 50, 44), 2);
    float flick = 0.85f + 0.15f * std::sin(t_ * 9 + w.x);
    al_draw_filled_circle(s.x + 10, bottom - 34, 12, col(255, 180, 90, static_cast<int>(60 * flick)));
    al_draw_filled_rounded_rectangle(s.x + 5, bottom - 42, s.x + 15, bottom - 28, 3, 3, col(230, 90, 60));
    al_draw_filled_rectangle(s.x + 8, bottom - 39, s.x + 12, bottom - 31, col(255, 230, 150));
}

void TownScene::drawBuilding(const Building& b) const {
    const float X0 = b.x0 * kTile, Y0 = b.y0 * kTile, X1 = (b.x1 + 1) * kTile, Y1 = (b.y1 + 1) * kTile;
    Vec2 a = cam_.toScreen({X0, Y0}), c = cam_.toScreen({X1, Y1});
    const float cx = (a.x + c.x) / 2;

    if (b.style == Building::Style::Shrine) {   // 廣場中央的守護石燈籠
        float bottom = c.y - 4;
        al_draw_filled_ellipse(cx, bottom, 36, 9, col(0, 0, 0, 100));
        al_draw_filled_rectangle(cx - 30, bottom - 14, cx + 30, bottom, col(120, 116, 110));
        al_draw_filled_rectangle(cx - 12, bottom - 66, cx + 12, bottom - 14, col(140, 136, 128));
        al_draw_filled_rectangle(cx - 26, bottom - 100, cx + 26, bottom - 66, col(130, 126, 120));
        float flick = 0.8f + 0.2f * std::sin(t_ * 7);
        al_draw_filled_rectangle(cx - 14, bottom - 94, cx + 14, bottom - 72, col(255, 200, 110, static_cast<int>(255 * flick)));
        al_draw_filled_rectangle(cx - 6, bottom - 90, cx + 6, bottom - 76, col(255, 245, 210));
        al_draw_filled_triangle(cx - 40, bottom - 100, cx + 40, bottom - 100, cx, bottom - 132, col(110, 106, 100));
        al_draw_filled_circle(cx, bottom - 134, 6, col(120, 116, 110));
        return;
    }

    // 牆壁的高度（地基下半部是牆的正面，上面是屋頂）
    const float wallTop = c.y - kTile * 2.2f;
    ALLEGRO_COLOR wall = col(222, 204, 164), beam = col(110, 76, 50), roof = col(150, 72, 54), roofLine = col(110, 50, 40);
    if (b.style == Building::Style::Chief) { roof = col(70, 82, 116); roofLine = col(48, 56, 84); }
    if (b.style == Building::Style::Smithy) { wall = col(170, 150, 130); roof = col(84, 74, 74); roofLine = col(56, 48, 48); }

    al_draw_filled_rectangle(a.x - 4, c.y - 6, c.x + 4, c.y + 4, col(0, 0, 0, 70));   // 影子
    // 牆
    al_draw_filled_rectangle(a.x, wallTop, c.x, c.y, wall);
    al_draw_rectangle(a.x, wallTop, c.x, c.y, beam, 3);
    for (float x = a.x + kTile * 2; x < c.x - 8; x += kTile * 2) al_draw_line(x, wallTop, x, c.y, beam, 3);   // 木樑
    // 門
    al_draw_filled_rectangle(cx - 16, c.y - 50, cx + 16, c.y, col(92, 60, 40));
    al_draw_filled_circle(cx + 9, c.y - 24, 2.5f, col(220, 190, 110));
    // 窗戶（亮著溫暖的燈光）
    for (int s = -1; s <= 1; s += 2) {
        float wx = cx + s * (c.x - a.x) * 0.3f;
        if (b.style == Building::Style::Smithy && s < 0) {   // 鐵匠鋪左邊是火爐口
            float f = 0.7f + 0.3f * std::sin(t_ * 11);
            al_draw_filled_rectangle(wx - 18, c.y - 34, wx + 18, c.y - 4, col(40, 30, 30));
            al_draw_filled_rectangle(wx - 14, c.y - 28, wx + 14, c.y - 4, col(255, 120 + static_cast<int>(60 * f), 50));
            continue;
        }
        al_draw_filled_rectangle(wx - 14, c.y - 52, wx + 14, c.y - 26, col(255, 214, 140));
        al_draw_rectangle(wx - 14, c.y - 52, wx + 14, c.y - 26, beam, 3);
        al_draw_line(wx, c.y - 52, wx, c.y - 26, beam, 2);
    }
    // 屋頂：梯形（從上面斜斜看下去），橫線是瓦片
    float ridge = a.y - kTile * 1.1f, eave = wallTop + 10;
    al_draw_filled_triangle(a.x - 12, eave, c.x + 12, eave, c.x - 26, ridge, roof);
    al_draw_filled_triangle(a.x - 12, eave, c.x - 26, ridge, a.x + 26, ridge, roof);
    for (int i = 1; i < 6; ++i) {
        float k = i / 6.0f;
        float y = ridge + (eave - ridge) * k;
        float inset = 26 - 38 * k;
        al_draw_line(a.x + inset, y, c.x - inset, y, roofLine, 2);
    }
    al_draw_filled_rectangle(a.x + 22, ridge - 5, c.x - 22, ridge + 3, roofLine);   // 屋脊
    al_draw_line(a.x - 12, eave, c.x + 12, eave, roofLine, 4);

    if (b.style == Building::Style::Chief) {   // 村長家：門口兩盞紅燈籠 + 屋脊的金色裝飾
        for (int s = -1; s <= 1; s += 2) {
            float lx = cx + s * 28, ly = c.y - 52 + std::sin(t_ * 2 + s) * 1.5f;
            al_draw_line(lx, wallTop + 12, lx, ly - 10, col(60, 40, 30), 1.5f);
            al_draw_filled_ellipse(lx, ly, 8, 10, col(210, 60, 50));
            al_draw_filled_ellipse(lx, ly, 4, 7, col(255, 170, 110));
        }
        al_draw_filled_circle(a.x + 24, ridge - 2, 6, col(220, 180, 80));
        al_draw_filled_circle(c.x - 24, ridge - 2, 6, col(220, 180, 80));
    }
    if (b.style == Building::Style::Smithy) {   // 鐵匠鋪：煙囪 + 冒煙、門上的鐵鎚招牌
        float chx = c.x - 50;
        al_draw_filled_rectangle(chx - 12, ridge - 34, chx + 12, ridge + 20, col(110, 70, 60));
        al_draw_filled_rectangle(chx - 15, ridge - 38, chx + 15, ridge - 30, col(80, 52, 46));
        for (int i = 0; i < 5; ++i) {
            float k = std::fmod(t_ * 0.35f + i * 0.2f, 1.0f);
            float sx = chx + std::sin(t_ + i * 1.7f) * 8 + k * 24, sy = ridge - 40 - k * 90;
            al_draw_filled_circle(sx, sy, 7 + k * 12, col(120, 120, 130, static_cast<int>(120 * (1 - k))));
        }
        float sy = wallTop - 2;
        al_draw_filled_rectangle(cx - 30, sy - 4, cx + 30, sy + 22, col(120, 84, 52));
        al_draw_rectangle(cx - 30, sy - 4, cx + 30, sy + 22, col(70, 48, 30), 2);
        al_draw_line(cx - 10, sy + 16, cx + 6, sy + 2, col(70, 60, 56), 3);
        al_draw_filled_rectangle(cx + 2, sy - 1, cx + 14, sy + 7, col(90, 90, 100));
    }
}

void TownScene::drawWorld() {
    map_.drawGround(cam_);

    // y 排序：房子、雜物、路燈、NPC、主角依「腳底的 y」由上往下畫 → 主角走到房子後面會被屋頂擋住
    std::vector<std::pair<float, std::function<void()>>> items;
    for (const Building& b : buildings_)
        if (cam_.visible({(b.x0 + b.x1 + 1) * kTile / 2, (b.y0 + b.y1 + 1) * kTile / 2}, 400))
            items.push_back({(b.y1 + 1) * kTile, [this, &b] { drawBuilding(b); }});
    std::vector<std::pair<int, int>> props;
    map_.visibleTombstones(cam_, props);
    for (auto [tx, ty] : props) items.push_back({(ty + 1) * kTile, [this, tx = tx, ty = ty] { map_.drawTombstone(cam_, tx, ty); }});
    for (Vec2 l : map_.lanternSpots())
        if (cam_.visible(l, 80)) items.push_back({l.y + kTile / 2, [this, l] { drawLamp(l); }});
    for (auto& n : npcs_) items.push_back({n->pos.y + 14.0f, [&n, this] { n->draw(cam_); }});
    items.push_back({player_.pos.y + player_.radius, [this] { player_.draw(cam_); }});
    std::stable_sort(items.begin(), items.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    for (auto& it : items) it.second();

    // 黃昏的光照：比關卡亮很多，路燈、窗戶、石燈籠和主角的燈籠是光源
    light_.begin(0.42f);
    for (Vec2 l : map_.lanternSpots())
        if (cam_.visible(l, 200)) light_.add(cam_.toScreen(l + Vec2{10, -20}), 150, 0.9f);
    for (const Building& b : buildings_) {
        Vec2 c = cam_.toScreen({(b.x0 + b.x1 + 1) * kTile / 2, (b.y1 + 1) * kTile - 30});
        light_.add(c, b.style == Building::Style::Shrine ? 260.0f : 130.0f, b.style == Building::Style::Shrine ? 1.0f : 0.7f);
    }
    light_.add(cam_.toScreen(player_.pos), 170, 0.9f);
    light_.render();
    // 黃昏的橘紫色調
    al_draw_filled_rectangle(0, 0, Game::kWidth, Game::kHeight, col(255, 150, 100, 16));

    // 螢火蟲
    for (int i = 0; i < 26; ++i) {
        float wx = std::fmod(i * 397.0f + std::sin(t_ * 0.4f + i) * 60, map_.pixelW());
        float wy = std::fmod(i * 233.0f + std::cos(t_ * 0.3f + i * 2) * 50, map_.pixelH());
        Vec2 s = cam_.toScreen({wx, wy});
        float a = 0.5f + 0.5f * std::sin(t_ * 3 + i);
        al_draw_filled_circle(s.x, s.y, 6, col(220, 255, 140, static_cast<int>(40 * a)));
        al_draw_filled_circle(s.x, s.y, 1.8f, col(240, 255, 190, static_cast<int>(220 * a)));
    }

    // NPC 頭上的圖示（! = 有事要說、$ = 買得起東西）和名字
    for (auto& n : npcs_) {
        Vec2 s = cam_.toScreen(n->pos);
        char badge = n->badge(game_.save());
        float by = s.y - 52 + std::sin(t_ * 4) * 4;
        if (badge == '!') {
            al_draw_filled_circle(s.x, by, 13, col(255, 210, 80));
            al_draw_circle(s.x, by, 13, col(120, 70, 20), 2);
            draw::text(game_.boldFont(20), col(90, 50, 10), s.x, by - 13, ALLEGRO_ALIGN_CENTRE, "!");
        } else if (badge == '$') {
            al_draw_filled_circle(s.x, by, 11, col(250, 210, 90));
            al_draw_circle(s.x, by, 11, col(170, 120, 30), 2);
            draw::text(game_.boldFont(16), col(140, 90, 20), s.x, by - 10, ALLEGRO_ALIGN_CENTRE, "$");
        }
        if (n.get() == near_ && mode_ == Mode::Walk) {
            std::string tip = std::string("E  ") + n->action();
            ALLEGRO_FONT* f = game_.font(18);
            float w = static_cast<float>(al_get_text_width(f, tip.c_str())) + 24;
            float ty = s.y + 22;
            draw::panel(s.x - w / 2, ty, s.x + w / 2, ty + 30, 210);
            draw::text(f, col(255, 225, 160), s.x, ty + 4, ALLEGRO_ALIGN_CENTRE, tip);
            draw::text(game_.boldFont(18), col(255, 255, 255), s.x, s.y - 80 + (badge ? -22 : 0), ALLEGRO_ALIGN_CENTRE, n->label());
        }
    }
}

void TownScene::drawHud() {
    const SaveData& s = game_.save();
    // 左上：地點、目前目標
    draw::panel(16, 14, 520, 92, 190);
    draw::text(game_.boldFont(22), col(255, 215, 140), 32, 22, 0, "燈火小鎮．黃昏");
    draw::text(game_.font(18), col(230, 230, 240), 32, 56, 0, "目標：" + currentGoal());
    // 右上：金幣、已通過
    draw::panel(Game::kWidth - 250, 14, Game::kWidth - 16, 92, 190);
    al_draw_filled_circle(Game::kWidth - 222, 38, 10, col(250, 210, 90));
    al_draw_circle(Game::kWidth - 222, 38, 10, col(170, 120, 30), 2);
    draw::text(game_.boldFont(22), col(255, 230, 150), Game::kWidth - 202, 24, 0, "金幣 " + std::to_string(s.coins));
    draw::text(game_.font(16), col(200, 200, 210), Game::kWidth - 234, 60, 0,
               "已通過 " + std::to_string(s.cleared) + " / 3 夜");
    // 右下：操作提示
    draw::text(game_.font(16), col(200, 200, 210, 200), Game::kWidth - 20, Game::kHeight - 30, ALLEGRO_ALIGN_RIGHT,
               "WASD 移動　E 互動　ESC 選單");

    if (bannerTime_ > 0) {
        float a = std::min(1.0f, bannerTime_ / 0.5f);
        draw::text(game_.boldFont(34), fade(col(255, 225, 150), a), Game::kWidth / 2.0f, 130, ALLEGRO_ALIGN_CENTRE, banner_);
        draw::text(game_.font(20), fade(col(235, 235, 240), a), Game::kWidth / 2.0f, 178, ALLEGRO_ALIGN_CENTRE, bannerSub_);
    }
}

namespace {
// 商店的小圖示
void drawShopIcon(SmithItem it, float x, float y) {
    switch (it) {
    case SmithItem::MaxHp:   // 斗篷 + 愛心
        al_draw_filled_triangle(x - 14, y + 14, x + 14, y + 14, x, y - 14, col(52, 70, 120));
        al_draw_filled_circle(x - 4, y + 2, 5, col(230, 70, 80));
        al_draw_filled_circle(x + 4, y + 2, 5, col(230, 70, 80));
        al_draw_filled_triangle(x - 9, y + 4, x + 9, y + 4, x, y + 13, col(230, 70, 80));
        break;
    case SmithItem::Attack:   // 火焰
        al_draw_filled_ellipse(x, y + 4, 10, 11, col(255, 130, 50));
        al_draw_filled_triangle(x - 10, y + 2, x + 10, y + 2, x + 2, y - 16, col(255, 130, 50));
        al_draw_filled_ellipse(x, y + 6, 5, 6, col(255, 230, 140));
        break;
    case SmithItem::Speed:   // 草鞋 + 速度線
        al_draw_filled_ellipse(x + 2, y + 6, 13, 7, col(200, 170, 100));
        al_draw_line(x - 8, y + 2, x + 8, y + 2, col(140, 100, 60), 2);
        for (int i = 0; i < 3; ++i) al_draw_line(x - 18, y - 8 + i * 6, x - 6, y - 8 + i * 6, col(220, 230, 255), 2);
        break;
    case SmithItem::Pickup:   // 磁鐵
        al_draw_arc(x, y, 11, 3.14159f, 3.14159f, col(210, 60, 60), 7);
        al_draw_filled_rectangle(x - 14.5f, y, x - 7.5f, y + 12, col(210, 60, 60));
        al_draw_filled_rectangle(x + 7.5f, y, x + 14.5f, y + 12, col(210, 60, 60));
        al_draw_filled_rectangle(x - 14.5f, y + 8, x - 7.5f, y + 12, col(230, 230, 240));
        al_draw_filled_rectangle(x + 7.5f, y + 8, x + 14.5f, y + 12, col(230, 230, 240));
        break;
    case SmithItem::Revive:   // 油燈
        al_draw_filled_ellipse(x, y + 8, 14, 6, col(200, 160, 70));
        al_draw_filled_ellipse(x, y - 4, 6, 9, col(255, 190, 80, 160));
        al_draw_filled_ellipse(x, y - 2, 3, 5, col(255, 245, 200));
        break;
    }
}
}  // namespace

void TownScene::drawShop() {
    const float W = Game::kWidth, H = Game::kHeight;
    const SaveData& s = game_.save();
    al_draw_filled_rectangle(0, 0, W, H, col(0, 0, 10, 140));
    drawPortrait("鐵匠", 230, 640, 1.0f, t_, false, false, false);
    const float left = 440, right = 1220, top = 190, rowH = 66;
    draw::panel(left - 20, 60, right + 20, 670, 235);
    draw::text(game_.boldFont(36), col(255, 215, 140), left, 76, 0, "鐵匠鋪．永久強化");
    draw::text(game_.font(18), col(200, 200, 210), left, 128, 0, "買了以後每一夜都有效，強化會一直保留");
    draw::text(game_.boldFont(24), col(255, 230, 150), right, 84, ALLEGRO_ALIGN_RIGHT, "金幣 " + std::to_string(s.coins));

    for (int i = 0; i <= kSmithItems; ++i) {
        float y = top + i * rowH;
        bool sel = i == shopIndex_;
        if (sel) {
            ALLEGRO_COLOR hl = shopFlash_ > 0 ? col(255, 220, 140, 120) : col(255, 200, 120, 45);
            al_draw_filled_rounded_rectangle(left - 8, y + 2, right + 8, y + rowH - 4, 6, 6, hl);
            al_draw_rounded_rectangle(left - 8, y + 2, right + 8, y + rowH - 4, 6, 6, col(255, 210, 140, 200), 2);
        }
        if (i == kSmithItems) {
            draw::text(game_.font(24), sel ? col(255, 235, 190) : col(200, 200, 210), left + 20, y + 16, 0, "離開");
            continue;
        }
        SmithItem it = static_cast<SmithItem>(i);
        int lv = s.level(it), maxLv = smithMaxLevel(it), price = smithPrice(it, lv);
        drawShopIcon(it, left + 24, y + rowH / 2);
        draw::text(game_.boldFont(22), col(250, 240, 225), left + 58, y + 6, 0, smithName(it));
        draw::text(game_.font(17), col(200, 200, 215), left + 58, y + 36, 0, smithDesc(it));
        // 等級格子
        for (int k = 0; k < maxLv; ++k) {
            float px = left + 470 + k * 22;
            if (k < lv) al_draw_filled_rectangle(px, y + 14, px + 16, y + 30, col(255, 200, 100));
            al_draw_rectangle(px, y + 14, px + 16, y + 30, col(200, 170, 110), 1.5f);
        }
        std::string priceText = price < 0 ? "已滿級" : std::to_string(price) + " 金幣";
        ALLEGRO_COLOR pc = price < 0 ? col(160, 220, 160) : (s.coins >= price ? col(255, 230, 150) : col(220, 120, 110));
        draw::text(game_.boldFont(20), pc, right, y + 12, ALLEGRO_ALIGN_RIGHT, priceText);
    }
    if (shopMsgTime_ > 0) {
        float a = std::min(1.0f, shopMsgTime_ / 0.4f);
        draw::text(game_.boldFont(22), fade(shopMsgOk_ ? col(160, 240, 160) : col(255, 140, 120), a), (left + right) / 2, 610,
                   ALLEGRO_ALIGN_CENTRE, shopMsg_);
    } else {
        draw::text(game_.font(17), col(170, 170, 185), (left + right) / 2, 614, ALLEGRO_ALIGN_CENTRE, "↑↓ 選擇　Enter 購買　ESC 離開");
    }
}

void TownScene::drawBoard() {
    const float W = Game::kWidth, H = Game::kHeight;
    const SaveData& s = game_.save();
    al_draw_filled_rectangle(0, 0, W, H, col(0, 0, 10, 140));
    const float left = 340, right = 940, top = 230, rowH = 92;
    // 木頭告示板
    al_draw_filled_rounded_rectangle(left - 40, 100, right + 40, 640, 10, 10, col(126, 90, 58));
    al_draw_rounded_rectangle(left - 40, 100, right + 40, 640, 10, 10, col(70, 48, 30), 4);
    draw::text(game_.boldFont(36), col(255, 235, 190), W / 2, 120, ALLEGRO_ALIGN_CENTRE, "告示板．夜巡任務");
    // 難度按鈕：綠、橘、紅
    const int cur = static_cast<int>(game_.options().difficulty);
    static const ALLEGRO_COLOR kDiffCol[kDifficulties] = {col(96, 150, 84), col(200, 130, 50), col(176, 50, 60)};
    for (int i = 0; i < kDifficulties; ++i) {
        float x = difficultyX(i);
        bool on = i == cur;
        al_draw_filled_rounded_rectangle(x, kDiffY, x + kDiffW, kDiffY + kDiffH, 6, 6, on ? kDiffCol[i] : col(88, 62, 40));
        if (on) al_draw_rounded_rectangle(x, kDiffY, x + kDiffW, kDiffY + kDiffH, 6, 6, col(255, 230, 170), 2.5f);
        draw::plainText(game_.boldFont(20), on ? col(255, 250, 235) : col(196, 172, 140), x + kDiffW / 2, kDiffY + 3, ALLEGRO_ALIGN_CENTRE,
                        difficultyRule(static_cast<Difficulty>(i)).name);
    }
    draw::text(game_.font(17), col(240, 220, 190), W / 2, 207, ALLEGRO_ALIGN_CENTRE, difficultyRule(game_.options().difficulty).desc);
    static const int kLanterns[3] = {5, 6, 7};
    for (int i = 0; i < 4; ++i) {
        float y = top + i * rowH;
        bool sel = i == boardIndex_;
        if (i == 3) {
            if (sel) al_draw_filled_rounded_rectangle(left, y + 20, right, y + 64, 6, 6, col(255, 230, 180, 60));
            draw::text(game_.font(24), sel ? col(255, 245, 220) : col(230, 210, 180), W / 2, y + 24, ALLEGRO_ALIGN_CENTRE, "回小鎮");
            continue;
        }
        int stage = i + 1;
        bool unlocked = stage <= game_.unlockedStage();
        // 貼在板子上的紙（淺色底 → 字不加陰影，才不會有殘影）
        ALLEGRO_COLOR paper = unlocked ? col(244, 236, 214) : col(112, 98, 84);
        al_draw_filled_rectangle(left, y + 6, right, y + rowH - 6, paper);
        if (sel) al_draw_rectangle(left - 4, y + 2, right + 4, y + rowH - 2, col(255, 210, 120), 4);
        al_draw_filled_circle(left + 14, y + 16, 5, col(200, 60, 60));
        // 快捷鍵提示：按 1／2／3 直接選這一夜
        al_draw_filled_rounded_rectangle(left + 28, y + 16, left + 58, y + 46, 5, 5, unlocked ? col(70, 50, 36) : col(80, 70, 60));
        draw::plainText(game_.boldFont(22), unlocked ? col(255, 230, 180) : col(170, 160, 150), left + 43, y + 17, ALLEGRO_ALIGN_CENTRE,
                        std::to_string(stage));
        std::string title = std::string("第 ") + std::to_string(stage) + " 夜．" + (unlocked ? Level::stageName(stage) : "尚未解鎖");
        draw::plainText(game_.boldFont(24), unlocked ? col(46, 30, 22) : col(225, 215, 200), left + 72, y + 14, 0, title);
        std::string desc = unlocked ? "點亮 " + std::to_string(kLanterns[i]) + " 盞石燈籠，打倒" + Level::bossName(stage)
                                    : std::string("通過前一夜後解鎖");
        draw::plainText(game_.font(18), unlocked ? col(80, 60, 48) : col(205, 195, 180), left + 72, y + 50, 0, desc);
        if (s.cleared >= stage) {
            // 有紀錄就寫出通過過的最高難度（舊存檔沒有紀錄，只寫「已通過」）
            const int b = s.best[i];
            std::string star = b > 0 ? std::string("★ ") + difficultyRule(static_cast<Difficulty>(b - 1)).name + "通過" : "★ 已通過";
            draw::plainText(game_.boldFont(20), b == 3 ? col(176, 30, 50) : col(190, 100, 30), right - 16, y + 16, ALLEGRO_ALIGN_RIGHT, star);
        }
    }
    draw::text(game_.font(18), col(240, 220, 190), W / 2, 604, ALLEGRO_ALIGN_CENTRE, "↑↓ 選擇　←→ 難度　Enter 出發　1／2／3 直接選　ESC 回小鎮");
}

void TownScene::draw() {
    if (loadFailed_) {
        draw::text(game_.font(24), col(255, 120, 120), Game::kWidth / 2.0f, 330, ALLEGRO_ALIGN_CENTRE,
                   "讀取小鎮地圖失敗：請確認 assets/maps/town.txt 存在（按任意鍵回主選單）");
        return;
    }
    drawWorld();
    switch (mode_) {
    case Mode::Walk:
        drawHud();
        break;
    case Mode::Dialogue:
        dialogue_.draw(game_);
        break;
    case Mode::Shop:
        drawShop();
        break;
    case Mode::Board:
        drawBoard();
        break;
    case Mode::Menu:
        al_draw_filled_rectangle(0, 0, Game::kWidth, Game::kHeight, col(0, 0, 10, 160));
        if (settingsOpen_) {
            settings_.draw(true);
            break;
        }
        draw::text(game_.font(48), col(255, 215, 140), Game::kWidth / 2.0f, 180, ALLEGRO_ALIGN_CENTRE, "暫停");
        menu_.draw(game_.font(28));
        break;
    }
}
