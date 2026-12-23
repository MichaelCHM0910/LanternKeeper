#include "core/Resources.h"

#include <allegro5/allegro_ttf.h>

#include <cstdio>

ALLEGRO_FONT* Resources::font(int size) {
    auto it = fonts_.find(size);
    if (it != fonts_.end()) return it->second.get();

    ALLEGRO_FONT* f = al_load_ttf_font(fontPath_.c_str(), size, 0);
    if (!f) f = al_load_ttf_font("C:/Windows/Fonts/msjh.ttc", size, 0);   // 備用：微軟正黑體（開發用）
    if (!f) {
        std::fprintf(stderr, "[Resources] 無法載入字型 %s，改用內建字型\n", fontPath_.c_str());
        f = al_create_builtin_font();
    }
    fonts_.emplace(size, FontPtr(f));
    return f;
}

ALLEGRO_FONT* Resources::boldFont(int size) {
    auto it = boldFonts_.find(size);
    if (it != boldFonts_.end()) return it->second.get();

    ALLEGRO_FONT* f = al_load_ttf_font("assets/fonts/NotoSansTC-Bold.ttf", size, 0);
    if (!f) f = al_load_ttf_font("C:/Windows/Fonts/msjhbd.ttc", size, 0);   // 備用：微軟正黑體粗體
    if (!f) return font(size);                                               // 沒有粗體就用一般字型
    boldFonts_.emplace(size, FontPtr(f));
    return f;
}
