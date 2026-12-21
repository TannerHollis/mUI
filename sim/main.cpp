// SPDX-License-Identifier: Apache-2.0
// Desktop simulator. It behaves like a small MCU port:
//  - the panel only receives bands through an "interrupt driven" flush
//  - large assets live in a fake external flash read by a fake DMA
//  - the 2D hooks are implemented as a stand-in accelerator (fill only)
// "Interrupts" fire from the idle hooks, so completion is always asynchronous.
//
// Run with --shot file.bmp to render a few frames headless and save one.
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <mui/mui.hpp>

extern "C" const uint8_t sim_font[];
extern "C" const uint8_t sim_image[];
extern "C" const size_t sim_image_size;

using namespace mui;

namespace
{
    constexpr int kW = 480, kH = 320;

    uint8_t panel[kW * kH * 2];         // the display controller's own memory
    uint8_t ext_flash[64 * 1024];

    struct Transfer { bool active; mui_rect_t area; const uint8_t* src; uint32_t len; } flush_job;
    struct Read { bool active; uint32_t addr; void* dst; uint32_t len; } read_job;

    // ---- porting layer: replace these with your DMA code --------------------
    void flush(void*, const mui_rect_t* area, const uint8_t* pixels, uint32_t len)
    {
        flush_job = { true, *area, pixels, len };     // "start DMA"
    }
    void flush_irq()                                  // "DMA complete ISR"
    {
        if (!flush_job.active) return;
        const mui_rect_t a = flush_job.area;
        for (int y = 0; y < a.h; y++)
            std::memcpy(panel + ((a.y + y) * kW + a.x) * 2, flush_job.src + y * MUI_STRIDE(a.w), MUI_STRIDE(a.w));
        flush_job.active = false;
        mui_display_flush_done();
    }
    void read_async(void*, uint32_t addr, void* dst, uint32_t len) { read_job = { true, addr, dst, len }; }
    void read_irq()
    {
        if (!read_job.active) return;
        std::memcpy(read_job.dst, ext_flash + read_job.addr, read_job.len);
        read_job.active = false;
        mui_storage_read_done();
    }
    bool hw_fill(void*, const mui_surface_t* dst, const mui_rect_t* r, mui_color_t color, uint8_t alpha)
    {
        if (alpha != 255 || r->w * r->h < 64) return false;       // too small to be worth it
        const uint16_t v = static_cast<uint16_t>(((color >> 8) & 0xF800) | ((color >> 5) & 0x07E0) | ((color >> 3) & 0x1F));
        for (int y = 0; y < r->h; y++)
        {
            uint8_t* p = dst->pixels + (r->y + y) * dst->stride + r->x * 2;
            for (int x = 0; x < r->w; x++) std::memcpy(p + x * 2, &v, 2);
        }
        return true;
    }
    // -------------------------------------------------------------------------

    const mui_font_t font = MUI_FONT_MEM(sim_font);
    const mui_image_t picture = MUI_IMAGE_EXT(0);    // at address 0 in ext_flash

    const int16_t root_rows[] = { 30, MUI_FR(1) };
    const int16_t root_cols[] = { MUI_FR(1), MUI_FR(1), MUI_FR(1) };
    const int16_t col_rows[] = { 24, 24, 24, 24, 30, 24, MUI_FR(1) };
    const int16_t col_cols[] = { MUI_FR(1) };
    const char* const fruit[] = { "Apple", "Banana", "Cherry", "Damson", "Elderberry", "Fig", "Grape" };

    void build_ui()
    {
        mui_style()->font = &font;
        Grid root(screen(), root_rows, root_cols);
        root.gap(8);

        static Label title(root, "mUI C simulator");
        mui_grid_place_span(title.handle(), 0, 0, 1, 3, MUI_ALIGN_CENTER);

        Grid left(root, col_rows, col_cols), mid(root, col_rows, col_cols), right(root, col_rows, col_cols);
        left.place(1, 0);
        mid.place(1, 1);
        right.place(1, 2);
        left.gap(6);
        mid.gap(6);
        right.gap(6);

        static Progress progress(left);
        Button button(left, "Click me");
        Checkbox check(left, "Checkbox");
        check.value(true);
        Toggle toggle(left);
        Slider slider(left, 0, 100);
        TextField field(left, 32);
        progress.place(0, 0);
        button.place(1, 0);
        check.place(2, 0, MUI_ALIGN_LEFT);
        toggle.place(3, 0, MUI_ALIGN_LEFT);
        slider.place(4, 0);
        field.place(5, 0);
        field.text("type here");
        static auto on_slide = [](Obj o, mui_event_t) { progress.value(mui_slider_value(o.handle())); };
        slider.on(on_slide);
        slider.value(65);
        progress.value(65);
        Tooltip(button, "I am a tooltip");

        Radio(mid, "Radio A").select().place(0, 0, MUI_ALIGN_LEFT);
        Radio(mid, "Radio B").place(1, 0, MUI_ALIGN_LEFT);
        ComboBox combo(mid);
        combo.items(fruit).select(0).place(2, 0);
        Separator(mid).place(3, 0);
        ListBox list(mid);
        list.items(fruit).select(1);
        mui_grid_place_span(list.handle(), 4, 0, 3, 1, MUI_ALIGN_FILL);

        Image(right, picture).place(0, 0, MUI_ALIGN_TOP_LEFT);
        ScrollView view(right);
        mui_grid_place_span(view.handle(), 3, 0, 4, 1, MUI_ALIGN_LEFT);
        view.size(120, 120);
        for (int i = 0; i < 10; i++)
        {
            static const char* const names[] = { "Row 1", "Row 2", "Row 3", "Row 4", "Row 5",
                                                 "Row 6", "Row 7", "Row 8", "Row 9", "Row 10" };
            Button(view, names[i]).pos(0, static_cast<int16_t>(i * 30)).size(100, 24);
        }
        Scrollbar bar(screen());
        bar.pos(kW - 20, 150).size(16, 120);
        view.bar(bar);
    }

    uint32_t decode_utf8(const char* s)
    {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(s);
        if (p[0] < 0x80) return p[0];
        if (p[0] < 0xE0) return ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
        return ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
    }

    uint32_t key_of(SDL_Keycode k, bool shift)
    {
        switch (k)
        {
        case SDLK_BACKSPACE: return MUI_KEY_BACKSPACE;
        case SDLK_RETURN: return MUI_KEY_ENTER;
        case SDLK_ESCAPE: return MUI_KEY_ESC;
        case SDLK_TAB: return shift ? MUI_KEY_PREV : MUI_KEY_NEXT;
        case SDLK_LEFT: return MUI_KEY_LEFT;
        case SDLK_RIGHT: return MUI_KEY_RIGHT;
        case SDLK_UP: return MUI_KEY_UP;
        case SDLK_DOWN: return MUI_KEY_DOWN;
        default: return 0;
        }
    }
}

int main(int argc, char** argv)
{
    const char* shot = argc > 2 && !std::strcmp(argv[1], "--shot") ? argv[2] : nullptr;
    std::memcpy(ext_flash, sim_image, sim_image_size);

    mui_config_t config = {};
    config.width = kW;
    config.height = kH;
    config.band_lines = 16;
    config.double_buffer = true;
    config.flush = flush;
    config.idle = [](void*) { flush_irq(); };
    config.alloc = std::malloc;
    config.free = std::free;
    mui_storage_t storage = { read_async, [](void*) { read_irq(); }, nullptr };
    config.storage = &storage;
    mui_gfx_ops_t gfx = {};
    gfx.fill = hw_fill;

    if (!mui_begin(&config)) return 1;
    mui_set_gfx_ops(&gfx);
    build_ui();

    SDL_SetMainReady();
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    if (!shot)
    {
        if (SDL_Init(SDL_INIT_VIDEO)) return 1;
        window = SDL_CreateWindow("mUI simulator", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, kW * 2, kH * 2, 0);
        renderer = SDL_CreateRenderer(window, -1, 0);
        SDL_RenderSetLogicalSize(renderer, kW, kH);
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, kW, kH);
    }

    bool running = true;
    uint32_t last = SDL_GetTicks();
    int mx = 0, my = 0;
    while (running && !shot)
    {
        SDL_Event e;
        while (SDL_PollEvent(&e))
        {
            if (e.type == SDL_QUIT) running = false;
            else if (e.type == SDL_MOUSEMOTION)
                mui_input_pointer(mx = e.motion.x, my = e.motion.y, (e.motion.state & SDL_BUTTON_LMASK) != 0);
            else if ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) && e.button.button == SDL_BUTTON_LEFT)
                mui_input_pointer(mx = e.button.x, my = e.button.y, e.type == SDL_MOUSEBUTTONDOWN);
            else if (e.type == SDL_MOUSEWHEEL) mui_input_wheel(mx, my, static_cast<int16_t>(e.wheel.y));
            else if (e.type == SDL_TEXTINPUT) mui_input_key(decode_utf8(e.text.text));
            else if (e.type == SDL_KEYDOWN)
            {
                uint32_t k = key_of(e.key.keysym.sym, (e.key.keysym.mod & KMOD_SHIFT) != 0);
                if (k) mui_input_key(k);
            }
        }
        const uint32_t now = SDL_GetTicks();
        mui_tick(now - last);
        last = now;
        mui_refresh();
        SDL_UpdateTexture(texture, nullptr, panel, kW * 2);
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
        SDL_Delay(10);
    }

    if (shot)
    {
        mui_refresh();
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(panel, kW, kH, 16, kW * 2, SDL_PIXELFORMAT_RGB565);
        if (!s || SDL_SaveBMP(s, shot)) return 1;
        SDL_FreeSurface(s);
        std::printf("saved %s\n", shot);
    }
    mui_deinit();
    SDL_Quit();
    return 0;
}
