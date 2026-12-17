/* Tests for packed documents: the encoder against the decoder, on the real
 * documents, from memory and from external storage, and with damaged data. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt.h>

#include "../rt/tools/mui_rt_pack.h"

extern const uint8_t test_font[];
static const mui_font_t font_mem = MUI_FONT_MEM(test_font);

#define W 160
#define H 120
static int failures, live;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void *count_alloc(size_t n, void *c) { (void)c; live++; return malloc(n); }
static void count_free(void *p, void *c) { (void)c; if (p) live--; free(p); }
static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    mui_display_flush_done();
}

/* External storage in RAM. The read finishes inside `read_async`. */
static uint8_t ext[16384];
static int ext_reads;
static void read_async(void *c, uint32_t addr, void *dst, uint32_t len)
{
    (void)c;
    memcpy(dst, ext + addr, len);
    ext_reads++;
    mui_storage_read_done();
}

static const mui_rt_tag_t *const all_tags[] = {
    &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_checkbox,
    &mui_rt_tag_toggle, &mui_rt_tag_slider, &mui_rt_tag_progress, &mui_rt_tag_separator,
    &mui_rt_tag_textfield, &mui_rt_tag_row, &mui_rt_tag_column, &mui_rt_tag_grid,
    &mui_rt_tag_tabview, &mui_rt_tag_tab, &mui_rt_tag_keyboard, &mui_rt_tag_dialog,
};

static void start(void)
{
    mui_display_t d = { 0 };
    mui_storage_t s = { .read_async = read_async };
    d.width = W; d.height = H; d.band_lines = 16; d.flush = flush;
    CHECK(mui_init(&d));
    CHECK(mui_storage_init(&s, 256));
    mui_rt_register(all_tags, sizeof all_tags / sizeof all_tags[0]);
    mui_style()->font = &font_mem;
}

static uint32_t digest(const mui_obj_t *o, uint32_t h)
{
    h = (h * 16777619u) ^ (uint32_t)(o->rect.x * 31 + o->rect.y * 17 + o->rect.w * 7 + o->rect.h);
    for (const mui_obj_t *c = o->child; c; c = c->next) h = digest(c, h * 3u + 1u);
    return h;
}

static const char *const files[] = {
    "examples/runtime/home.xml", "examples/runtime/settings.xml", "studio/examples/demo.xml",
    "studio/tests/export/main.xml", "studio/tests/export/settings.xml", "studio/tests/export/widgets.xml",
};

static uint8_t *slurp(const char *name, size_t *size)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", MUI_ROOT, name);
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    long n;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (uint8_t *)malloc((size_t)n + 1);
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); buf = NULL; }
    if (buf) buf[n] = 0;
    fclose(f);
    *size = (size_t)n;
    return buf;
}

/* Loads a plain document, and returns the status and a digest of the tree */
static mui_rt_status_t load_plain(const uint8_t *xml, size_t n, uint32_t *dg)
{
    mui_rt_error_t err;
    mui_rt_doc_t *doc = mui_rt_load(mui_screen(), (const char *)xml, n, &err);
    *dg = 0;
    if (doc) { mui_refresh(); *dg = digest(mui_rt_root(doc), 1); mui_rt_unload(doc); mui_refresh(); }
    return doc ? MUI_RT_OK : err.status;
}

static mui_rt_status_t load_packed(const mui_asset_t *a, size_t n, uint32_t *dg)
{
    mui_rt_error_t err;
    mui_rt_doc_t *doc = mui_rt_load_packed(mui_screen(), a, (uint32_t)n, &err);
    *dg = 0;
    if (doc) { mui_refresh(); *dg = digest(mui_rt_root(doc), 1); mui_rt_unload(doc); mui_refresh(); }
    return doc ? MUI_RT_OK : err.status;
}

static void test_documents(void)
{
    size_t raw_total = 0, packed_total = 0;
    for (size_t f = 0; f < sizeof files / sizeof files[0]; f++) {
        size_t n = 0;
        uint8_t *xml = slurp(files[f], &n);
        CHECK(xml != NULL);
        if (!xml) continue;
        uint8_t *packed = (uint8_t *)malloc(mui_rt_pack_bound(n));
        uint32_t want_dg, dg;
        mui_rt_status_t want = load_plain(xml, n, &want_dg);
        for (unsigned wlog = 8; wlog <= 10; wlog++) {       /* a window smaller than the document works */
            size_t pn = mui_rt_pack(xml, n, packed, wlog);
            mui_asset_t mem = MUI_ASSET_MEM(packed), ext_a = MUI_ASSET_EXT(100);
            CHECK(pn > 9 && pn < n + 9);
            CHECK(load_packed(&mem, pn, &dg) == want && dg == want_dg);
            memcpy(ext + 100, packed, pn);                  /* and from external storage */
            ext_reads = 0;
            CHECK(load_packed(&ext_a, pn, &dg) == want && dg == want_dg);
            CHECK(ext_reads > 0);
            if (wlog == 10) { raw_total += n; packed_total += pn; }
        }
        CHECK(mui_rt_pack(xml, n, packed, 12) > 0);         /* the device refuses a larger window */
        {
            mui_asset_t mem = MUI_ASSET_MEM(packed);
            size_t pn = mui_rt_pack(xml, n, packed, 12);
            CHECK(load_packed(&mem, pn, &dg) == MUI_RT_E_READ);
        }
        free(packed);
        free(xml);
    }
    printf("six documents: %zu bytes, %zu packed (%.2f)\n", raw_total, packed_total, (double)packed_total / (double)raw_total);
    CHECK(packed_total * 10 < raw_total * 8);
}

static void test_damage(void)
{
    size_t n = 0;
    uint8_t *xml = slurp(files[0], &n);
    uint8_t *packed = (uint8_t *)malloc(mui_rt_pack_bound(n)), *bad = (uint8_t *)malloc(mui_rt_pack_bound(n));
    uint32_t dg, plain_dg;
    size_t pn;
    mui_asset_t mem = MUI_ASSET_MEM(bad);
    CHECK(xml && packed && bad);
    if (!xml || !packed || !bad) return;
    pn = mui_rt_pack(xml, n, packed, 10);
    CHECK(pn > 0 && packed[2] == 0x11);

    memcpy(bad, packed, pn);                                /* a wrong checksum */
    bad[7] ^= 1;
    CHECK(load_packed(&mem, pn, &dg) == MUI_RT_E_READ);

    memcpy(bad, packed, pn);                                /* a damaged body */
    bad[pn / 2] ^= 0x40;
    CHECK(load_packed(&mem, pn, &dg) != MUI_RT_OK);

    memcpy(bad, packed, pn);                                /* a truncated body */
    CHECK(load_packed(&mem, pn - 5, &dg) == MUI_RT_E_READ);
    CHECK(load_packed(&mem, 9, &dg) == MUI_RT_E_READ);
    CHECK(load_packed(&mem, 4, &dg) == MUI_RT_E_READ);

    memcpy(bad, packed, pn);                                /* a body that is too long for the size */
    bad[4] = (uint8_t)(n / 2);
    bad[5] = (uint8_t)((n / 2) >> 8);
    CHECK(load_packed(&mem, pn, &dg) == MUI_RT_E_READ);

    memcpy(bad, packed, pn);                                /* a version and a method that we don't know */
    bad[2] = 0x21;
    CHECK(load_packed(&mem, pn, &dg) == MUI_RT_E_READ);
    bad[2] = 0x12;
    CHECK(load_packed(&mem, pn, &dg) == MUI_RT_E_READ);
    memcpy(bad, packed, pn);
    bad[3] = 7;                                             /* a window that is out of range */
    CHECK(load_packed(&mem, pn, &dg) == MUI_RT_E_READ);

    /* a wrong magic loads as plain XML */
    {
        mui_asset_t plain = MUI_ASSET_MEM(xml);
        CHECK(load_plain(xml, n, &plain_dg) == MUI_RT_OK);
        CHECK(load_packed(&plain, n, &dg) == MUI_RT_OK && dg == plain_dg);
    }

    /* a document that doesn't get smaller is stored, and still has a checksum */
    {
        static const uint8_t tiny[] = "<mui/>";
        size_t tn = mui_rt_pack(tiny, sizeof tiny - 1, bad, 10);
        mui_asset_t t = MUI_ASSET_MEM(bad);
        CHECK(tn == 9 + sizeof tiny - 1 && bad[2] == 0x10);
        CHECK(load_packed(&t, tn, &dg) == MUI_RT_OK);
        bad[7] ^= 1;
        CHECK(load_packed(&t, tn, &dg) == MUI_RT_E_READ);
    }
    free(xml); free(packed); free(bad);
}

/* Random and mutated input must never crash, overrun, or leak */
static uint32_t rng = 12345;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static void test_fuzz(int iters)
{
    size_t n = 0;
    uint8_t *xml = slurp(files[0], &n);
    uint8_t *packed = (uint8_t *)malloc(mui_rt_pack_bound(n)), *work = (uint8_t *)malloc(mui_rt_pack_bound(n) + 64);
    size_t pn;
    int base = live;
    CHECK(xml && packed && work);
    if (!xml || !packed || !work) return;
    pn = mui_rt_pack(xml, n, packed, 9);
    for (int it = 0; it < iters; it++) {
        size_t len = pn;
        uint32_t dg;
        mui_asset_t a = MUI_ASSET_MEM(work);
        memcpy(work, packed, pn);
        switch (rnd() % 4) {
        case 0: for (int k = (int)(rnd() % 4); k >= 0; k--) work[9 + rnd() % (pn - 9)] = (uint8_t)rnd(); break;
        case 1: len = rnd() % (pn + 1); break;
        case 2: for (int k = (int)(rnd() % 6); k >= 0; k--) work[rnd() % 9] = (uint8_t)rnd(); break;
        default:                                            /* random bytes after a good header */
            for (size_t k = 9; k < pn; k++) work[k] = (uint8_t)rnd();
            break;
        }
        load_packed(&a, len, &dg);
        CHECK(live == base);                                /* nothing leaks, whatever the input */
    }
    free(xml); free(packed); free(work);
}

int main(int argc, char **argv)
{
    int iters = argc > 1 ? atoi(argv[1]) : 3000;
    mui_set_allocator(count_alloc, count_free, NULL);
    start();
    test_documents();
    test_damage();
    test_fuzz(iters);
    mui_deinit();
    CHECK(live == 0);
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    puts("all packed document tests passed");
    return 0;
}
