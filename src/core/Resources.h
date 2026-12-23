#pragma once
// 用 unique_ptr + 自訂 deleter 管理 Allegro 資源（RAII）
// 物件離開作用域時自動呼叫 al_destroy_xxx，不需要手動釋放，也不會重複釋放。
#include <allegro5/allegro.h>
#include <allegro5/allegro_audio.h>
#include <allegro5/allegro_font.h>

#include <map>
#include <memory>
#include <string>

struct DisplayDeleter { void operator()(ALLEGRO_DISPLAY* p) const { if (p) al_destroy_display(p); } };
struct TimerDeleter   { void operator()(ALLEGRO_TIMER* p) const { if (p) al_destroy_timer(p); } };
struct QueueDeleter   { void operator()(ALLEGRO_EVENT_QUEUE* p) const { if (p) al_destroy_event_queue(p); } };
struct BitmapDeleter  { void operator()(ALLEGRO_BITMAP* p) const { if (p) al_destroy_bitmap(p); } };
struct FontDeleter    { void operator()(ALLEGRO_FONT* p) const { if (p) al_destroy_font(p); } };
struct SampleDeleter  { void operator()(ALLEGRO_SAMPLE* p) const { if (p) al_destroy_sample(p); } };
struct StreamDeleter  { void operator()(ALLEGRO_AUDIO_STREAM* p) const { if (p) al_destroy_audio_stream(p); } };

using DisplayPtr = std::unique_ptr<ALLEGRO_DISPLAY, DisplayDeleter>;
using TimerPtr   = std::unique_ptr<ALLEGRO_TIMER, TimerDeleter>;
using QueuePtr   = std::unique_ptr<ALLEGRO_EVENT_QUEUE, QueueDeleter>;
using BitmapPtr  = std::unique_ptr<ALLEGRO_BITMAP, BitmapDeleter>;
using FontPtr    = std::unique_ptr<ALLEGRO_FONT, FontDeleter>;
using SamplePtr  = std::unique_ptr<ALLEGRO_SAMPLE, SampleDeleter>;
using StreamPtr  = std::unique_ptr<ALLEGRO_AUDIO_STREAM, StreamDeleter>;

// 字型快取：同一個大小只載入一次。
// font() 回傳的是 observer pointer（不擁有），擁有權一直留在 Resources。
class Resources {
public:
    void setFontPath(std::string path) { fontPath_ = std::move(path); }
    ALLEGRO_FONT* font(int size);
    ALLEGRO_FONT* boldFont(int size);   // 標題、數字用的粗體

private:
    std::string fontPath_;
    std::map<int, FontPtr> fonts_;
    std::map<int, FontPtr> boldFonts_;
};
