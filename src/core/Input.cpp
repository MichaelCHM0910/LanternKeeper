#include "core/Input.h"

namespace {
// 數字鍵盤當成主鍵盤：Enter、0~9 都一樣
int normalizeKey(int k) {
    if (k == ALLEGRO_KEY_PAD_ENTER) return ALLEGRO_KEY_ENTER;
    if (k >= ALLEGRO_KEY_PAD_0 && k <= ALLEGRO_KEY_PAD_9) return ALLEGRO_KEY_0 + (k - ALLEGRO_KEY_PAD_0);
    return k;
}
}  // namespace

void Input::handle(const ALLEGRO_EVENT& ev) {
    switch (ev.type) {
    case ALLEGRO_EVENT_KEY_DOWN: {
        int k = normalizeKey(ev.keyboard.keycode);
        if (k > 0 && k < ALLEGRO_KEY_MAX) {
            down_[k] = true;
            pressed_[k] = true;
            anyPressed_ = true;
        }
        break;
    }
    case ALLEGRO_EVENT_KEY_UP: {
        int k = normalizeKey(ev.keyboard.keycode);
        if (k > 0 && k < ALLEGRO_KEY_MAX) down_[k] = false;
        break;
    }
    case ALLEGRO_EVENT_MOUSE_AXES:
        mouse_ = toGame(ev.mouse.x, ev.mouse.y);
        mouseMoved_ = true;
        break;
    case ALLEGRO_EVENT_MOUSE_BUTTON_DOWN:
        mouse_ = toGame(ev.mouse.x, ev.mouse.y);
        if (ev.mouse.button == 1) mouseClicked_ = true;
        break;
    case ALLEGRO_EVENT_DISPLAY_SWITCH_OUT:
        reset();   // 視窗失焦時放開所有按鍵，避免角色一直往某方向走
        break;
    default:
        break;
    }
}

void Input::endFrame() {
    pressed_.fill(false);
    anyPressed_ = false;
    mouseClicked_ = false;
    mouseMoved_ = false;
}

void Input::reset() {
    down_.fill(false);
    endFrame();
}
