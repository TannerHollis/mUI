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

#include <mui/mui_bundle.h>
#include <mui/mui_rt_ts.h>

extern const uint8_t sim_font[];

#define W 480
#define H 320

static uint8_t panel[W * H * 2];
static char ts_memory[4 * 1024];
static char page_text[16 * 1024];
static const char *pages_dir = PAGES_DIR;

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)len;
    for (int y = 0; y < area->h; y++)
        memcpy(panel + ((area->y + y) * W + area->x) * 2, pixels + y * MUI_STRIDE(area->w), MUI_STRIDE(area->w));
    mui_display_flush_done();
}

/* The page source: a page is the file `<name>.screen` in the pages folder. A
 * device loads only compiled screens, so the demo compiles each one first. */
static const void *page_source(const char *name, size_t *len, void *user)
{
    static uint8_t *screen;             /* valid until the next page */
    char path[512], why[96];
    uint32_t size = 0;
    (void)user;
    for (const char *p = name; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_')) return NULL;
    snprintf(path, sizeof path, "%s/%s.screen", pages_dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t n = fread(page_text, 1, sizeof page_text, f);
    fclose(f);
    free(screen);
    screen = NULL;
    if (!mui_bundle_compile_screen(page_text, n, &screen, &size, why)) { fprintf(stderr, "%s: %s\n", path, why); return NULL; }
    *len = size;
    return screen;
}

/* The templates that the pages add copies of. A bundle would hold them. */
static mui_rt_template_t templates[] = { { "Item", NULL, 0 } };

static bool load_templates(void)
{
    size_t len;
    const void *data = page_source("item", &len, NULL);
    void *copy = data ? malloc(len) : NULL;     /* `page_source()` reuses its buffer */
    if (!copy) return false;
    memcpy(copy, data, len);
    templates[0].data = copy;
    templates[0].size = (uint32_t)len;
    mui_rt_set_templates(templates, 1);
    return true;
}

static int32_t native_beep(const char *arg)
{
    printf("beep %s\n", arg);
    return 0;
}
static const mui_rt_native_t beep = { "beep", native_beep };

/* A store of numbers in RAM. A real firmware would keep it in flash. */
static struct { char key[16]; int32_t value; } g_store[8];
static bool store_get(const char *key, int32_t *value)
{
    for (int i = 0; i < 8; i++)
        if (g_store[i].key[0] && !strcmp(g_store[i].key, key)) { *value = g_store[i].value; return true; }
    return false;
}
static bool store_set(const char *key, int32_t value)
{
    int free_slot = -1;
    for (int i = 0; i < 8; i++) {
        if (g_store[i].key[0] && !strcmp(g_store[i].key, key)) { g_store[i].value = value; return true; }
        if (!g_store[i].key[0] && free_slot < 0) free_slot = i;
    }
    if (free_slot < 0 || strlen(key) >= sizeof g_store[0].key) return false;
    strcpy(g_store[free_slot].key, key);
    g_store[free_slot].value = value;
    return true;
}
static const mui_rt_ts_store_t store = { store_get, store_set };
static const mui_rt_native_t *const natives[] = { &beep };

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
    mui_rt_set_pages(page_source, NULL);
    mui_rt_set_natives(natives, 1);
    mui_rt_set_log(on_log);
    if (!mui_rt_ts_init(ts_memory, sizeof ts_memory)) return 1;
    mui_rt_ts_set_store(&store);
    if (!load_templates()) { fprintf(stderr, "can't load %s/item.screen\n", pages_dir); return 1; }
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
    mui_rt_ts_deinit();
    if (window) SDL_Quit();
    return 0;
}
