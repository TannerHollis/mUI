/* SPDX-License-Identifier: Apache-2.0 */
/* Runtime demo. It serves the pages in a folder, with their scripts, in an SDL
 * window:
 *
 *   mui_rt_demo [--pages folder] [--click x,y]... [--shot file.bmp]
 *
 * `home.screen` is the first page. With `--shot`, it runs without a window, taps
 * each `--click` position, and saves the screen as a BMP. */
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt_sc.h>

#include "../examples/runtime/bundle.h"

extern const uint8_t sim_font[];

#define W 480
#define H 320

static uint8_t panel[W * H * 2];
static uint32_t script_memory[1024];
static const char *pages_dir = PAGES_DIR;

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)len;
    for (int y = 0; y < area->h; y++)
        memcpy(panel + ((area->y + y) * W + area->x) * 2, pixels + y * MUI_STRIDE(area->w), MUI_STRIDE(area->w));
    mui_display_flush_done();
}

/* The board function that `settings.screen` calls: `board void beep(int on);` */
static mui_sc_value_t beep(mui_sc_vm_t *vm, const mui_sc_value_t *args, void *user)
{
    (void)vm; (void)user;
    printf("beep %d\n", (int)args[0].i);
    mui_sc_value_t none = { 0 };
    return none;
}
static const mui_sc_board_t beep_board = { "beep", "vi", beep };
static const mui_sc_board_t *const boards[] = { &beep_board };

/* `persist` variables, kept in RAM. A real firmware would keep them in flash. */
static struct { uint32_t key, value; } g_saved[8];
static int g_nsaved;
static bool load(uint32_t key, void *data, uint32_t size, void *user)
{
    (void)user;
    for (int i = 0; i < g_nsaved; i++)
        if (g_saved[i].key == key && size <= 4) { memcpy(data, &g_saved[i].value, size); return true; }
    return false;
}
static void save(uint32_t key, const void *data, uint32_t size, void *user)
{
    (void)user;
    int i = 0;
    while (i < g_nsaved && g_saved[i].key != key) i++;
    if (i == 8 || size > 4) return;
    g_saved[i].key = key;
    memcpy(&g_saved[i].value, data, size);
    if (i == g_nsaved) g_nsaved++;
}

/* Compiles the pages and the template into a bundle, and starts the scripts */
static bool start_app(void)
{
    static const char *const screens[] = { "home", "settings" };
    static const char *const templates[] = { "item" }, *const names[] = { "Item" };
    static mui_bundle_t bundle;
    uint32_t size = 0;
    const uint8_t *file = example_bundle(pages_dir, screens, 2, templates, names, 1, "board void beep(int on);", &size);
    if (!file) return false;
    const mui_asset_t asset = MUI_ASSET_MEM(file);
    if (!mui_bundle_open(&bundle, &asset) || !mui_rt_set_bundle(&bundle)) return false;
    mui_rt_sc_config_t config;
    memset(&config, 0, sizeof config);
    config.memory = script_memory;
    config.memory_size = sizeof script_memory;
    config.boards = boards;
    config.board_count = 1;
    config.load = load;
    config.save = save;
    const mui_sc_status_t status = mui_rt_sc_start(&bundle, &config);
    if (status != MUI_SC_OK) fprintf(stderr, "scripts: %s\n", mui_sc_status_text(status));
    return status == MUI_SC_OK;
}

static void on_log(const char *text) { printf("log: %s\n", text); }

static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_slider, &mui_rt_tag_progress,
    &mui_rt_tag_toggle, &mui_rt_tag_row, &mui_rt_tag_column, &mui_rt_tag_grid,
};

static void frame(uint32_t ms)
{
    mui_tick(ms);
    mui_rt_tick(ms);
    mui_refresh();
}

int main(int argc, char **argv)
{
    const char *shot = NULL;
    int clicks[16][2], nclicks = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--pages") && i + 1 < argc) pages_dir = argv[++i];
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--click") && i + 1 < argc && nclicks < 16 &&
                 sscanf(argv[++i], "%d,%d", &clicks[nclicks][0], &clicks[nclicks][1]) == 2) nclicks++;
    }

    static const mui_font_t font = MUI_FONT_MEM(sim_font);
    mui_display_t d = { 0 };
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    if (!mui_init(&d)) return 1;
    mui_style_dark();
    mui_style()->font = &font;
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_set_log(on_log);
    if (!start_app()) return 1;
    mui_rt_navigate("home");
    frame(0);
    if (!mui_rt_page()) { fprintf(stderr, "can't load %s/home.screen\n", pages_dir); return 1; }

    SDL_SetMainReady();
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *texture = NULL;
    if (!shot) {
        if (SDL_Init(SDL_INIT_VIDEO)) return 1;
        window = SDL_CreateWindow("mUI runtime demo", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W * 2, H * 2, 0);
        renderer = SDL_CreateRenderer(window, -1, 0);
        SDL_RenderSetLogicalSize(renderer, W, H);
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, W, H);
    }

    bool running = true;
    uint32_t last = shot ? 0 : SDL_GetTicks();
    while (running && !shot) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            else if (e.type == SDL_MOUSEMOTION)
                mui_input_pointer((int16_t)e.motion.x, (int16_t)e.motion.y, (e.motion.state & SDL_BUTTON_LMASK) != 0);
            else if ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) && e.button.button == SDL_BUTTON_LEFT)
                mui_input_pointer((int16_t)e.button.x, (int16_t)e.button.y, e.type == SDL_MOUSEBUTTONDOWN);
        }
        uint32_t now = SDL_GetTicks();
        frame(now - last);
        last = now;
        SDL_UpdateTexture(texture, NULL, panel, W * 2);
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
        SDL_Delay(10);
    }

    if (shot) {
        for (int i = 0; i < nclicks; i++) {
            mui_input_pointer((int16_t)clicks[i][0], (int16_t)clicks[i][1], true);
            frame(50);
            mui_input_pointer((int16_t)clicks[i][0], (int16_t)clicks[i][1], false);
            frame(50);
            frame(50);
        }
        for (int i = 0; i < 4; i++) frame(100);
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(panel, W, H, 16, W * 2, SDL_PIXELFORMAT_RGB565);
        if (!s || SDL_SaveBMP(s, shot)) return 1;
        SDL_FreeSurface(s);
        printf("saved %s\n", shot);
    }
    mui_rt_sc_stop();
    if (window) SDL_Quit();
    return 0;
}
