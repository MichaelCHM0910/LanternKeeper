#pragma once
// 直式選單：上下鍵／W S 移動，Enter／Space／E 確認，也可以用滑鼠
#include <allegro5/allegro_font.h>

#include <string>
#include <vector>

class Input;
class Audio;

class MenuList {
public:
    MenuList(std::vector<std::string> items, float centerX, float topY, float spacing = 56.0f)
        : items_(std::move(items)), x_(centerX), y_(topY), spacing_(spacing) {}

    // 回傳被選的項目索引，沒選回傳 -1；有給 audio 就播移動／確認的音效
    int update(const Input& in, Audio* audio = nullptr);
    void draw(ALLEGRO_FONT* font) const;

    int index() const { return index_; }
    void setIndex(int i) { index_ = i; }
    void setLabel(int i, std::string s) { items_[i] = std::move(s); }

private:
    bool hit(int i, float mx, float my) const;
    std::vector<std::string> items_;
    float x_, y_, spacing_;
    int index_ = 0;
};
