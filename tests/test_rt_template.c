/* SPDX-License-Identifier: Apache-2.0 */
/* Templates: copies of one compiled element, each with its own part names. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "load_text.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int live;
static void *count_alloc(size_t n, uint8_t kind, void *c) { (void)kind; (void)c; live++; return malloc(n); }
static void count_free(void *p, uint8_t kind, void *c) { (void)kind; (void)c; if (p) live--; free(p); }
static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)a; (void)p; (void)len;
    mui_display_flush_done();
}

static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button, &mui_rt_tag_dialog };

int main(void)
{
    static const char screen_text[] = "<mui><panel id=\"list\" w=\"100\" h=\"100\"/></mui>";
    static const char row_text[] = "<mui><panel w=\"90\" h=\"20\"><label id=\"title\">Name</label><button id=\"del\">x</button></panel></mui>";
    static const char two_text[] = "<mui><label/><label/></mui>";
    uint8_t *row, *two;
    uint32_t row_size, two_size;
    char why[96];
    mui_display_t d = { 0 };
    d.width = 128; d.height = 128; d.band_lines = 8; d.flush = flush;
    mui_set_allocator(count_alloc, count_free, NULL);
    CHECK(mui_init(&d));
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    CHECK(mui_bundle_compile_screen(row_text, sizeof row_text - 1, &row, &row_size, why));
    CHECK(mui_bundle_compile_screen(two_text, sizeof two_text - 1, &two, &two_size, why));
    if (!row || !two) return 1;
    const mui_rt_template_t templates[] = { { "Row", row, row_size }, { "Two", two, two_size } };
    mui_rt_set_templates(templates, 2);
    mui_rt_error_t err;
    mui_rt_doc_t *doc = load_text(mui_screen(), screen_text, sizeof screen_text - 1, &err);
    CHECK(doc);
    if (!doc) return 1;
    mui_obj_t *list = mui_rt_find(doc, "list");

    mui_obj_t *a = mui_rt_add(list, "Row"), *b = mui_rt_add(list, "Row");
    CHECK(a && b && a != b);
    mui_obj_t *ta = mui_rt_part(a, "title"), *tb = mui_rt_part(b, "title");
    CHECK(ta && tb && ta != tb && ta->parent == a && tb->parent == b);
    CHECK(!mui_rt_find(doc, "title"));                  /* part names are local */
    CHECK(mui_rt_id(a) && mui_rt_id(a)[0] == '#' && mui_rt_find(doc, mui_rt_id(a)) == a);
    CHECK(mui_rt_copy_of(ta) == a && mui_rt_copy_of(b) == b && !mui_rt_copy_of(list));
    CHECK(!mui_rt_part(a, "nope") && !mui_rt_part(list, "title"));
    mui_refresh();

    int before = live;
    CHECK(!mui_rt_add(list, "Nope") && !mui_rt_add(list, "Two") && !mui_rt_add(NULL, "Nope"));
    CHECK(live == before);                              /* a failure changes nothing */
    CHECK(mui_rt_remove_obj(a));
    CHECK(!mui_rt_part(a, "title") && mui_rt_part(b, "title") == tb);

    /* a script opens a dialog by adding a template that holds an open one */
    static const char ask_text[] = "<mui><dialog title=\"Sure?\" open=\"true\" buttons=\"No,Yes\"/></mui>";
    uint8_t *ask;
    uint32_t ask_size;
    CHECK(mui_bundle_compile_screen(ask_text, sizeof ask_text - 1, &ask, &ask_size, why));
    const mui_rt_template_t asks[] = { { "Ask", ask, ask_size } };
    mui_rt_set_templates(asks, 1);
    mui_obj_t *dialog = mui_rt_add(list, "Ask");
    CHECK(dialog && mui_obj_valid(dialog) && !(dialog->flags & MUI_F_HIDDEN));
    mui_refresh();
    CHECK(mui_rt_remove_obj(dialog));
    free(ask);

    /* a copy can go into the screen itself, named by an `id` on `<mui>`, and can move there */
    static const char page_text[] = "<mui id=\"screen\"/>", card_text[] = "<mui><panel x=\"10\" y=\"20\" w=\"40\" h=\"30\"/></mui>";
    uint8_t *card;
    uint32_t card_size;
    CHECK(mui_bundle_compile_screen(card_text, sizeof card_text - 1, &card, &card_size, why));
    const mui_rt_template_t cards[] = { { "Card", card, card_size } };
    mui_rt_set_templates(cards, 1);
    mui_rt_doc_t *page = load_text(mui_screen(), page_text, sizeof page_text - 1, &err);
    mui_obj_t *whole = page ? mui_rt_find(page, "screen") : NULL;     /* the `<mui>` element */
    CHECK(whole && whole->parent == mui_rt_root(page));
    mui_obj_t *c = whole ? mui_rt_add(whole, "Card") : NULL;
    CHECK(c && c->rect.x == 10 && c->rect.y == 20);
    CHECK(c && mui_rt_prop_set_num(c, "x", 50) && mui_rt_prop_set_num(c, "y", 60));
    mui_refresh();
    CHECK(c && c->rect.x == 50 && c->rect.y == 60);
    mui_obj_t *top = mui_rt_add(NULL, "Card");          /* no parent: the current screen */
    CHECK(top && top->parent == whole && top->rect.x == 10);
    mui_rt_unload(page);
    free(card);

    mui_rt_unload(doc);
    mui_refresh();
    free(row);
    free(two);
    mui_deinit();
    CHECK(live == 0);
    printf(failures ? "rt_template: %d failures\n" : "rt_template: all passed\n", failures);
    return failures != 0;
}
