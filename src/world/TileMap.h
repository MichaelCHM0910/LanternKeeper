#pragma once
// 格子地圖：從文字檔讀入。
//   .  草地      ,  泥土路
//   #  樹／圍牆（擋路）   T  墓碑（擋路，會依 y 座標排序繪製）
//   L  燈籠位置（擋路）   P  主角出生點
//   r  落石區地面（第 3 關，會落石）   V  岩漿（擋路、會發光）
// 小鎮（theme 0）另外有：H 房子地基、W 池塘、f 柵欄（都擋路），G／B／N 是 NPC 位置（marker）
// 同一個字元在不同關卡畫法不同（theme）：# 在墓園是樹、在竹林是竹叢、在礦坑是岩壁；T 是墓碑／石頭／礦車
#include "core/Vec2.h"

#include <cmath>
#include <string>
#include <utility>
#include <vector>

struct Camera;

class TileMap {
public:
    static constexpr int kTile = 32;

    bool load(const std::string& path);
    void setTheme(int stage) { theme_ = stage; }

    int width() const { return w_; }
    int height() const { return h_; }
    float pixelW() const { return static_cast<float>(w_ * kTile); }
    float pixelH() const { return static_cast<float>(h_ * kTile); }

    char at(int tx, int ty) const;
    bool solid(int tx, int ty) const;   // 出界也算 solid
    bool solidAt(Vec2 p) const { return solid(toTile(p.x), toTile(p.y)); }
    static int toTile(float v) { return static_cast<int>(std::floor(v / kTile)); }
    static Vec2 tileCenter(int tx, int ty) { return {(tx + 0.5f) * kTile, (ty + 0.5f) * kTile}; }

    bool circleHitsSolid(Vec2 p, float r) const;
    // 圓形移動 + 撞牆處理：分 x、y 兩軸各自移動，撞到的那一軸不動（可以貼牆滑動）
    Vec2 moveCircle(Vec2 pos, float r, Vec2 delta) const;
    std::vector<bool> solidGrid() const;   // 給 FlowField 用

    Vec2 playerStart() const { return playerStart_; }
    const std::vector<Vec2>& lanternSpots() const { return lanterns_; }
    // 地圖上標記的位置（小鎮的 NPC：G 婆婆、B 鐵匠、N 告示板）；沒有這個標記回傳 false
    bool marker(char c, Vec2& out) const;

    void drawGround(const Camera& cam) const;
    void visibleTombstones(const Camera& cam, std::vector<std::pair<int, int>>& out) const;
    void drawTombstone(const Camera& cam, int tx, int ty) const;
    void visibleTiles(const Camera& cam, char c, std::vector<std::pair<int, int>>& out) const;

private:
    void drawGroundTile(Vec2 s, int tx, int ty, char c, unsigned h) const;
    void drawWallTile(Vec2 s, int tx, int ty, unsigned h) const;
    int w_ = 0, h_ = 0;
    int theme_ = 1;
    std::vector<std::string> rows_;
    Vec2 playerStart_;
    std::vector<Vec2> lanterns_;
    std::vector<std::pair<char, Vec2>> markers_;
};
