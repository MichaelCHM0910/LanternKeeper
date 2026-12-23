#include "logic/FlowField.h"

#include <climits>
#include <queue>

void FlowField::reset(int w, int h, std::vector<bool> solid) {
    w_ = w;
    h_ = h;
    solid_ = std::move(solid);
    dist_.assign(static_cast<size_t>(w_) * h_, -1);
}

bool FlowField::walkable(int x, int y) const {
    return x >= 0 && y >= 0 && x < w_ && y < h_ && !solid_[idx(x, y)];
}

int FlowField::distance(int x, int y) const {
    if (x < 0 || y < 0 || x >= w_ || y >= h_) return -1;
    return dist_[idx(x, y)];
}

void FlowField::compute(int srcX, int srcY) {
    dist_.assign(static_cast<size_t>(w_) * h_, -1);
    if (!walkable(srcX, srcY)) return;

    static const int dx[4] = {1, -1, 0, 0};
    static const int dy[4] = {0, 0, 1, -1};
    std::queue<int> q;
    dist_[idx(srcX, srcY)] = 0;
    q.push(idx(srcX, srcY));
    while (!q.empty()) {
        int cur = q.front();
        q.pop();
        int cx = cur % w_, cy = cur / w_;
        for (int k = 0; k < 4; ++k) {
            int nx = cx + dx[k], ny = cy + dy[k];
            if (!walkable(nx, ny) || dist_[idx(nx, ny)] != -1) continue;   // 牆或已拜訪
            dist_[idx(nx, ny)] = dist_[cur] + 1;
            q.push(idx(nx, ny));
        }
    }
}

void FlowField::computeNear(int srcX, int srcY) {
    for (int r = 0; r <= 2; ++r) {
        for (int oy = -r; oy <= r; ++oy) {
            for (int ox = -r; ox <= r; ++ox) {
                if (walkable(srcX + ox, srcY + oy)) {
                    compute(srcX + ox, srcY + oy);
                    return;
                }
            }
        }
    }
    dist_.assign(static_cast<size_t>(w_) * h_, -1);   // 附近都是牆：整張表都走不到
}

std::vector<bool> FlowField::dilate(int w, int h, const std::vector<bool>& solid) {
    std::vector<bool> out(solid);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            for (int oy = -1; oy <= 1; ++oy) {
                for (int ox = -1; ox <= 1; ++ox) {
                    int nx = x + ox, ny = y + oy;
                    bool wall = nx < 0 || ny < 0 || nx >= w || ny >= h || solid[static_cast<size_t>(ny) * w + nx];
                    if (wall) out[static_cast<size_t>(y) * w + x] = true;
                }
            }
        }
    }
    return out;
}

std::pair<int, int> FlowField::bestNeighbor(int x, int y, bool toward) const {
    int best = distance(x, y);
    if (best < 0) best = toward ? INT_MAX : -1;   // 自己這格走不到：任何可走的鄰格都比較好
    std::pair<int, int> result{x, y};
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            if (ox == 0 && oy == 0) continue;
            int nx = x + ox, ny = y + oy;
            int d = distance(nx, ny);
            if (d < 0) continue;
            // 斜走時，兩側的格子都要能走，才不會切過牆角
            if (ox != 0 && oy != 0 && (!walkable(x + ox, y) || !walkable(x, y + oy))) continue;
            if (toward ? d < best : d > best) {
                best = d;
                result = {nx, ny};
            }
        }
    }
    return result;
}
