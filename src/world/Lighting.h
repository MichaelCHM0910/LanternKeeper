#pragma once
// 黑夜光照：
// 1. 準備一張和畫面一樣大的「黑幕」bitmap（半透明黑）
// 2. 每個光源在黑幕上「扣掉」透明度（由外到內畫很多同心圓，越內圈扣越多 → 邊緣柔和）
// 3. 把黑幕蓋到畫面上，再用加法混色畫一層暖色光暈
#include "core/Resources.h"
#include "core/Vec2.h"

#include <vector>

class Lighting {
public:
    bool init(int w, int h);
    void begin(float darkness) {
        darkness_ = darkness;
        lights_.clear();
    }
    void add(Vec2 screenPos, float radius, float strength = 1.0f, bool warm = true);
    void render();

private:
    struct Light { Vec2 p; float r, s; bool warm; };
    BitmapPtr dark_;
    float darkness_ = 0.85f;
    std::vector<Light> lights_;
};
