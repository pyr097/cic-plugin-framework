/* Draws the full-screen manager in every language at 1280 and 800 px. Fails if a text of the manager
 * does not fit its place or has a character the fonts lack. With a folder as argument it saves the screens as PPM. */
#include "cicfw/app.h"
#include "app/wire.h"
#include "runtime/lang.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

const CfwApp *cf_manager_query(void);
void cf_manager_item(CfAppMsg *m);

static lv_color_t pixels[1280 * 480], drawn[1280 * 16];
static int width, bad;
static unsigned sent;
static char sent_id[64];
static const char *folder;

int cf_manager_send(unsigned cmd, const char *id) { sent = cmd; snprintf(sent_id, sizeof sent_id, "%s", id); return 0; }
int cfw_hmi_fullscreen(int on) { sent = on ? 101 : 100; return 0; }

static void flush(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *c)
{
    int y, w = a->x2 - a->x1 + 1;
    for (y = a->y1; y <= a->y2; ++y, c += w) memcpy(pixels + y * width + a->x1, c, (size_t)w * sizeof *c);
    lv_disp_flush_ready(d);
}

static void check(lv_obj_t *o)
{
    unsigned i;
    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *s = lv_label_get_text(o);
        const lv_font_t *f = lv_obj_get_style_text_font(o, 0);
        lv_point_t size;
        lv_font_glyph_dsc_t g;
        uint32_t at;
        lv_txt_get_size(&size, s, f, lv_obj_get_style_text_letter_space(o, 0), 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (lv_label_get_long_mode(o) == LV_LABEL_LONG_WRAP) { /* as many lines as it needs, inside its panel */
            if (lv_obj_get_y(o) + lv_obj_get_height(o) > lv_obj_get_height(lv_obj_get_parent(o)))
                { printf("FAIL too long at %d px: %s\n", width, s); ++bad; }
        } else if (size.x > lv_obj_get_width(o)) { printf("FAIL clipped at %d px: %s\n", width, s); ++bad; }
        for (at = 0; s[at];) {
            unsigned c = _lv_txt_encoded_next(s, &at);
            if (!lv_font_get_glyph_dsc(f, &g, c, 0)) { printf("FAIL no letter U+%04X: %s\n", c, s); ++bad; }
        }
    }
    for (i = 0; i < lv_obj_get_child_cnt(o); ++i) check(lv_obj_get_child(o, i));
}

static void shot(const char *name, unsigned lang)
{
    char path[300];
    FILE *f;
    int i;
    lv_obj_update_layout(lv_scr_act());
    check(lv_scr_act());
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(0);
    if (!folder) return;
    snprintf(path, sizeof path, "%s/%s-%d-%u.ppm", folder, name, width, lang);
    f = fopen(path, "wb");
    assert(f);
    fprintf(f, "P6 %d 480 255\n", width);
    for (i = 0; i < width * 480; ++i) {
        lv_color32_t c;
        c.full = lv_color_to32(pixels[i]);
        fputc(c.ch.red, f); fputc(c.ch.green, f); fputc(c.ch.blue, f);
    }
    fclose(f);
}

static void item(unsigned kind, unsigned flags, const char *id, const char *name, const char *ver, const char *upd)
{
    const char *s[4];
    CfAppMsg m;
    memset(&m, 0, sizeof m);
    s[0] = id; s[1] = name; s[2] = ver; s[3] = upd;
    m.a = kind; m.c = flags;
    cf_app_pack(&m, s, 4);
    cf_manager_item(&m);
}

static void end(unsigned state, unsigned lang)
{
    CfAppMsg m;
    memset(&m, 0, sizeof m);
    m.c = state | lang << 8 | lang << 12 | 1u << 16;
    cf_manager_item(&m);
}

enum { MONITOR = 1, TOOLS = 2, XDRIVE = 4, OTHER = 8, ON_USB = 16, NEWER = 32, UPDATED = 64 };
static void list(unsigned state, unsigned lang, unsigned what)
{
    if (what & MONITOR) item(1, 16 | 32, "n57-monitor", "Performance", what & UPDATED ? "0.9.8" : "0.9.7.11", what & NEWER ? "0.9.8" : 0);
    if (what & TOOLS) {
        item(1, 16 | 8, "n57-diagnostics", "Diagnostics", "0.9.7.11", 0);
        item(1, 16 | 64, "n57-service", "Service", "0.9.7.11", 0);
    }
    if (what & XDRIVE) item(1, 16 | 8 | 32, "cic-xdrive", "xDrive", "0.8.7.3", 0);
    if (what & OTHER) item(1, 4 | 16, "trip", "Trip Log", "0.3.0", 0);
    if (what & ON_USB) item(2, 0, "trip", "Trip Log", "0.3.0", 0);
    end(state, lang);
}

static int shows(lv_obj_t *o, const char *text)
{
    unsigned i;
    if (lv_obj_check_type(o, &lv_label_class) && !strcmp(lv_label_get_text(o), text)) return 1;
    for (i = 0; i < lv_obj_get_child_cnt(o); ++i) if (shows(lv_obj_get_child(o, i), text)) return 1;
    return 0;
}
#define WINDOW_OK shows(lv_scr_act(), "OK")

static void press(const CfwApp *a, unsigned key)
{
    CicFwKeyEventV1 k;
    memset(&k, 0, sizeof k);
    k.struct_size = sizeof k; k.key = key; k.steps = 1; k.pressed = 1;
    a->key(&k);
}

int main(int argc, char **argv)
{
    static const char *const performance[] = {"Performance", "Prestaciones", "Leistung", "Performances", "Prestazioni",
                                              "Prestaties", "Desempenho", "Osiągi", "Показатели"};
    static lv_disp_draw_buf_t buffer;
    static lv_disp_drv_t driver;
    const CfwApp *a = cf_manager_query();
    lv_disp_t *display;
    int size;
    unsigned lang, i;
    if (argc > 1) folder = argv[1];
    lv_init();
    lv_disp_draw_buf_init(&buffer, drawn, 0, 1280 * 16);
    lv_disp_drv_init(&driver);
    driver.hor_res = width = 1280; driver.ver_res = 480; driver.flush_cb = flush; driver.draw_buf = &buffer;
    display = lv_disp_drv_register(&driver);
    for (size = 0; size < 2; ++size) {
        width = size ? 800 : 1280;
        driver.hor_res = (lv_coord_t)width;
        lv_disp_drv_update(display, &driver);
        a->open(0, width, 480);
        a->visible(1);
        assert(sent == 0);
        for (lang = CF_LANG_EN; lang < CF_LANGS; ++lang) {
            const unsigned all = MONITOR | TOOLS;
            /* Only what is there has a box. Without plugins: Plugins and Settings. */
            list(0, lang, 0); shot("home-empty", lang);
            assert(!shows(lv_scr_act(), performance[lang - 1]) && !shows(lv_scr_act(), "xDrive"));
            list(0, lang, MONITOR); shot("home-one", lang);
            list(0, lang, all); shot("home", lang);
            assert(shows(lv_scr_act(), performance[lang - 1]) && !shows(lv_scr_act(), "xDrive"));
            list(0, lang, all | XDRIVE | OTHER); shot("home-xdrive", lang);
            assert(shows(lv_scr_act(), "xDrive") && !shows(lv_scr_act(), "Trip Log"));
            /* A press opens; the window goes when the app has come over it, or tells that it did not. */
            for (i = 0; i < 9; ++i) press(a, CICFW_KEY_CCW);
            press(a, CICFW_KEY_CW); press(a, CICFW_KEY_PUSH);
            assert(sent == 1 && !strcmp(sent_id, "n57-diagnostics"));
            shot("opening", lang);
            list(32, lang, all | XDRIVE); assert(!WINDOW_OK);
            a->visible(0); a->visible(1);
            assert(sent == 0 && !WINDOW_OK && shows(lv_scr_act(), "xDrive"));
            press(a, CICFW_KEY_DOWN); press(a, CICFW_KEY_LEFT); press(a, CICFW_KEY_PUSH);
            assert(sent == 1 && !strcmp(sent_id, "cic-xdrive"));
            list(32, lang, all | XDRIVE); list(64, lang, all | XDRIVE); assert(WINDOW_OK);
            shot("not-opened", lang);
            press(a, CICFW_KEY_PUSH); assert(!WINDOW_OK);
            /* Plugins: the list, then the buttons of one. */
            press(a, CICFW_KEY_RIGHT); press(a, CICFW_KEY_PUSH);
            list(0, lang, all | ON_USB | NEWER);
            shot("plugins", lang);
            press(a, CICFW_KEY_PUSH); press(a, CICFW_KEY_CW);
            shot("plugin-update", lang);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 2 && !strcmp(sent_id, "n57-monitor"));
            /* The window: nothing else can be chosen until it has ended, and a list from before it began ends nothing. */
            shot("window-update", lang);
            list(0, lang, all | NEWER); assert(!WINDOW_OK);
            list(1, lang, all | NEWER); for (i = 0; i < 30; ++i) a->tick(20);
            sent = 99;
            press(a, CICFW_KEY_PUSH); press(a, CICFW_KEY_RIGHT); press(a, CICFW_KEY_CW);
            assert(sent == 99 && !WINDOW_OK);
            press(a, CICFW_KEY_BACK); assert(sent == 100); /* leaves; it goes on */
            list(2, lang, all | UPDATED); assert(WINDOW_OK);
            shot("window-updated", lang);
            press(a, CICFW_KEY_CW); assert(WINDOW_OK);
            press(a, CICFW_KEY_PUSH); assert(!WINDOW_OK);
            /* open from here too; enable, autostart, remove */
            list(0, lang, all);
            press(a, CICFW_KEY_CW); press(a, CICFW_KEY_PUSH); press(a, CICFW_KEY_PUSH);
            assert(sent == 1 && !strcmp(sent_id, "n57-diagnostics"));
            a->visible(1);
            press(a, CICFW_KEY_CW); press(a, CICFW_KEY_PUSH); assert(sent == 10);
            press(a, CICFW_KEY_CW); shot("plugin-autostart", lang); press(a, CICFW_KEY_PUSH); assert(sent == 9);
            press(a, CICFW_KEY_CW); sent = 0; press(a, CICFW_KEY_PUSH); assert(!sent); /* the first press only asks */
            shot("plugin-remove", lang);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 3 && !strcmp(sent_id, "n57-diagnostics"));
            list(1, lang, all); shot("window-remove", lang);
            list(0, lang, MONITOR); assert(WINDOW_OK);
            shot("window-removed", lang);
            press(a, CICFW_KEY_BACK); assert(!WINDOW_OK);
            /* from the stick: refused while busy, and it says so when nothing was begun */
            list(1, lang, MONITOR | ON_USB);
            press(a, CICFW_KEY_CW); shot("plugin-new", lang); press(a, CICFW_KEY_PUSH);
            sent = 0; press(a, CICFW_KEY_PUSH); assert(!sent);
            list(0, lang, MONITOR | ON_USB); press(a, CICFW_KEY_PUSH);
            assert(sent == 2 && !strcmp(sent_id, "trip"));
            shot("window-install", lang);
            for (i = 0; i < 290; ++i) a->tick(20);
            list(0, lang, MONITOR | ON_USB); assert(!WINDOW_OK);
            for (i = 0; i < 20; ++i) a->tick(20);
            list(0, lang, MONITOR | ON_USB); assert(WINDOW_OK);
            shot("window-failed", lang);
            press(a, CICFW_KEY_PUSH);
            list(0, lang, MONITOR | OTHER | TOOLS);
            for (i = 0; i < 9; ++i) press(a, CICFW_KEY_CW);
            shot("plugin-off", lang);
            press(a, CICFW_KEY_BACK);
            /* Settings */
            press(a, CICFW_KEY_RIGHT); shot("home-settings", lang); press(a, CICFW_KEY_PUSH); shot("settings", lang);
            press(a, CICFW_KEY_PUSH); assert(sent == 7);
            press(a, CICFW_KEY_CW); shot("settings-menus", lang); press(a, CICFW_KEY_PUSH); assert(sent == 11);
            list(128, lang, all); shot("settings-no-menus", lang);
            press(a, CICFW_KEY_CW); shot("settings-logging", lang); press(a, CICFW_KEY_PUSH); assert(sent == 6);
            press(a, CICFW_KEY_CW); shot("settings-logs", lang); press(a, CICFW_KEY_PUSH); assert(sent == 8);
            list(8, lang, all); assert(!WINDOW_OK); /* of the copy before */
            list(1, lang, all); shot("window-logs", lang);
            list(8, lang, all); assert(WINDOW_OK); shot("window-copied", lang);
            press(a, CICFW_KEY_PUSH);
            list(2 | 4 | 16, lang, all);
            press(a, CICFW_KEY_CW); shot("settings-restart", lang);
            sent = 0; press(a, CICFW_KEY_PUSH); assert(!sent);
            shot("settings-restart-ask", lang);
            press(a, CICFW_KEY_PUSH); assert(sent == 4);
            press(a, CICFW_KEY_CW); shot("about", lang);
            press(a, CICFW_KEY_BACK);
            for (i = 0; i < 9; ++i) press(a, CICFW_KEY_CCW);
        }
        {
            char name[16];
            list(0, 1, MONITOR | TOOLS);
            for (i = 0; i < 3; ++i) press(a, CICFW_KEY_CW);
            press(a, CICFW_KEY_PUSH);
            for (i = 0; i < 14; ++i) { snprintf(name, sizeof name, "app-%u", i + 1); item(1, 0, name, name, "1.0", 0); }
            end(0, 1);
            for (i = 0; i < 20; ++i) press(a, CICFW_KEY_CW);
            shot("many", 1);
            end(0, 1);
            shot("none", 1);
            press(a, CICFW_KEY_BACK);
        }
        press(a, CICFW_KEY_BACK);
        assert(sent == 100);
    }
    if (!bad) puts("manager OK");
    return bad != 0;
}
