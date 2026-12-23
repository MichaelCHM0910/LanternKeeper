#pragma once
// 鏡頭：pos 是畫面左上角在世界中的座標
#include "core/Vec2.h"

#include <algorithm>

struct Camera {
    Vec2 pos;
    Vec2 shake;          // 畫面震動的位移（由 Effects 算出）
    float w = 1280.0f;
    float h = 720.0f;

    void snap(Vec2 target, float mapW, float mapH) {
        pos = target - Vec2{w / 2, h / 2};
        clampTo(mapW, mapH);
    }
    // 平滑跟隨主角
    void follow(Vec2 target, float mapW, float mapH, float dt) {
        Vec2 want = target - Vec2{w / 2, h / 2};
        float k = std::min(1.0f, dt * 8.0f);
        pos += (want - pos) * k;
        clampTo(mapW, mapH);
    }
    void clampTo(float mapW, float mapH) {
        pos.x = std::clamp(pos.x, 0.0f, std::max(0.0f, mapW - w));
        pos.y = std::clamp(pos.y, 0.0f, std::max(0.0f, mapH - h));
    }
    Vec2 toScreen(Vec2 world) const { return world - pos + shake; }
    bool visible(Vec2 p, float margin) const {
        return p.x > pos.x - margin && p.x < pos.x + w + margin &&
               p.y > pos.y - margin && p.y < pos.y + h + margin;
    }
};
