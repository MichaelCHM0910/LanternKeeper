#pragma once
// 冷卻計時元件
// invariant: 0 <= remaining_ <= duration_
// 不依賴 Allegro，可以在 tests/ 裡單獨測試。

class Cooldown {
public:
    explicit Cooldown(float duration = 1.0f) : duration_(duration) {}

    void update(float dt) {
        if (remaining_ > 0.0f) {
            remaining_ -= dt;
            if (remaining_ < 0.0f) remaining_ = 0.0f;
        }
    }
    bool ready() const { return remaining_ <= 0.0f; }
    void trigger() { remaining_ = duration_; }
    // 冷卻好了就使用並回傳 true
    bool tryUse() {
        if (!ready()) return false;
        trigger();
        return true;
    }
    void reset() { remaining_ = 0.0f; }

    void setDuration(float d) {
        duration_ = d;
        if (remaining_ > duration_) remaining_ = duration_;   // 維持 invariant
    }
    float duration() const { return duration_; }
    float remaining() const { return remaining_; }
    // 0 = 剛用完，1 = 已就緒（畫冷卻圈用）
    float progress() const { return duration_ > 0.0f ? 1.0f - remaining_ / duration_ : 1.0f; }

private:
    float duration_;
    float remaining_ = 0.0f;
};
