#pragma once
// 視覺特效：粒子、發光粒子、火花、閃電、光柱、傷害數字、擴散光環、畫面震動
//
// 分成兩層畫：
//   drawParticles()  在黑幕「下面」：碎片、灰塵，會被黑夜蓋暗
//   drawGlow()       在黑幕「上面」：用加法混色（越疊越亮），在黑夜裡會真的發光
#include "core/Resources.h"
#include "core/Vec2.h"

#include <allegro5/allegro.h>
#include <allegro5/allegro_font.h>

#include <algorithm>
#include <random>
#include <vector>

struct Camera;

// 所有「只影響畫面、不影響遊戲規則」的特效都在這裡
class Effects {
public:
    // ---- 一般粒子（黑幕下面）----
    void burst(Vec2 p, ALLEGRO_COLOR c, int n, float speed, float life, float size);
    // 單一顆有初速度的粒子（Boss 光環、往上飄的火星）
    void emit(Vec2 p, Vec2 v, ALLEGRO_COLOR c, float life, float size);
    void number(Vec2 p, int value, ALLEGRO_COLOR c);
    void ring(Vec2 p, float r0, float r1, float life, ALLEGRO_COLOR c, float thick = 4.0f);

    // ---- 發光特效（黑幕上面）----
    void glowBurst(Vec2 p, ALLEGRO_COLOR c, int n, float speed, float life, float size);
    void emitGlow(Vec2 p, Vec2 v, ALLEGRO_COLOR c, float life, float size, float drag = 3.0f);
    void sparks(Vec2 p, Vec2 dir, ALLEGRO_COLOR c, int n, float speed);   // 朝 dir 噴出的火花（一條條亮線）
    void glowRing(Vec2 p, float r0, float r1, float life, ALLEGRO_COLOR c, float thick = 4.0f);
    void lightning(Vec2 a, Vec2 b, ALLEGRO_COLOR c, float life = 0.22f);
    void pillar(Vec2 p, ALLEGRO_COLOR c, float width, float life);        // 從地面往上的光柱

    void shake(float amount) { trauma_ = std::min(1.0f, trauma_ + amount * shakeScale); }
    static inline float shakeScale = 1.0f;   // 設定裡的「畫面震動」：1 = 開、0 = 關（所有關卡共用）

    // 打開後，接下來產生的傷害數字會用「爆擊」的大字（Level::strike 使用）
    void setCrit(bool on) { crit_ = on; }

    void update(float dt);
    Vec2 shakeOffset() const { return shakeOff_; }
    void drawParticles(const Camera& cam) const;
    void drawGlow(const Camera& cam);
    void drawNumbers(const Camera& cam, ALLEGRO_FONT* font, ALLEGRO_FONT* critFont, ALLEGRO_FONT* critPopFont) const;
    // 在螢幕座標 s 畫一團柔和的光（呼叫前要先 beginAdditive）
    void halo(Vec2 s, float radius, ALLEGRO_COLOR c) const;
    void ensureGlowSprite();
    static void beginAdditive();   // 加法混色：顏色直接加上去，重疊的地方更亮
    static void endAdditive();     // 還原預設混色

private:
    struct Particle { Vec2 p, v; float life, maxLife, size, drag; ALLEGRO_COLOR c; };
    struct Number   { Vec2 p; int value; float life, maxLife; bool crit; ALLEGRO_COLOR c; };
    struct Ring     { Vec2 p; float r0, r1, life, maxLife, thick; ALLEGRO_COLOR c; };
    struct Bolt     { Vec2 a, b; float life, maxLife; ALLEGRO_COLOR c; };
    struct Pillar   { Vec2 p; float width, life, maxLife; ALLEGRO_COLOR c; };

    static constexpr size_t kMaxParticles = 1500;

    float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }

    std::vector<Particle> parts_;
    std::vector<Particle> glows_;
    std::vector<Particle> sparks_;
    std::vector<Number> nums_;
    std::vector<Ring> rings_, glowRings_;
    std::vector<Bolt> bolts_;
    std::vector<Pillar> pillars_;
    BitmapPtr glowSprite_;   // 預先畫好的一團光，放大縮小、染色重複使用（比每次畫很多圓快）
    bool crit_ = false;
    float trauma_ = 0.0f;
    Vec2 shakeOff_;
    std::mt19937 rng_{20261208u};
};
