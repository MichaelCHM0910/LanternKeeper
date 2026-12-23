#include "core/Sprites.h"

#include "ui/Draw.h"

#include <cmath>
#include <cstdio>

SpriteBank* SpriteBank::active_ = nullptr;

SpriteBank::SpriteBank() { active_ = this; }

SpriteBank::~SpriteBank() {
    if (active_ == this) active_ = nullptr;
}

const SpriteSheet* SpriteBank::get(const std::string& name, int rows) {
    auto it = sheets_.find(name);
    if (it != sheets_.end()) return it->second.get();

    std::unique_ptr<SpriteSheet> sheet;
    std::string path = "assets/images/" + name + ".png";
    if (al_filename_exists(path.c_str())) {
        BitmapPtr bmp(al_load_bitmap(path.c_str()));
        int w = bmp ? al_get_bitmap_width(bmp.get()) : 0;
        int h = bmp ? al_get_bitmap_height(bmp.get()) : 0;
        if (!bmp || rows <= 0 || h % rows != 0 || w < h / rows) {
            std::fprintf(stderr, "[Sprites] %s 讀不到或大小不對（高 %d 要能被 %d 列整除），改用程式畫的\n",
                         path.c_str(), h, rows);
        } else {
            sheet = std::make_unique<SpriteSheet>();
            sheet->frameH = h / rows;
            sheet->frameW = sheet->frameH;   // 每一格是正方形
            sheet->cols = w / sheet->frameW;
            sheet->rows = rows;
            sheet->bmp = std::move(bmp);
        }
    }
    const SpriteSheet* result = sheet.get();
    sheets_.emplace(name, std::move(sheet));
    return result;
}

namespace sprite {

bool has(const std::string& name, int rows) {
    SpriteBank* bank = SpriteBank::active();
    return bank && bank->get(name, rows);
}

bool draw(const std::string& name, int rows, int row, float t, float fps,
          float cx, float bottom, float height, const Style& st) {
    SpriteBank* bank = SpriteBank::active();
    if (!bank) return false;
    const SpriteSheet* sh = bank->get(name, rows);
    if (!sh) return false;

    int frame = static_cast<int>(std::floor(t * fps)) % sh->cols;
    if (frame < 0) frame += sh->cols;
    if (row < 0 || row >= sh->rows) row = 0;
    float scale = height / sh->frameH;
    float w = sh->frameW * scale;
    float sx = static_cast<float>(frame * sh->frameW), sy = static_cast<float>(row * sh->frameH);

    float v = st.dim;
    ALLEGRO_COLOR tint = draw::col(static_cast<int>(255 * v), static_cast<int>(255 * v), static_cast<int>(255 * v),
                                   static_cast<int>(255 * st.alpha));
    int flags = st.flip ? ALLEGRO_FLIP_HORIZONTAL : 0;
    al_draw_tinted_scaled_bitmap(sh->bmp.get(), tint, sx, sy, sh->frameW, sh->frameH,
                                 cx - w / 2, bottom - height, w, height, flags);
    if (st.flash) {   // 被打到：用「相加」混色再畫一次 → 整張變亮
        int op, src, dst;
        al_get_blender(&op, &src, &dst);
        al_set_blender(ALLEGRO_ADD, ALLEGRO_ONE, ALLEGRO_ONE);
        al_draw_tinted_scaled_bitmap(sh->bmp.get(), draw::col(255, 255, 255, static_cast<int>(200 * st.alpha)),
                                     sx, sy, sh->frameW, sh->frameH, cx - w / 2, bottom - height, w, height, flags);
        al_set_blender(op, src, dst);
    }
    return true;
}

}  // namespace sprite
