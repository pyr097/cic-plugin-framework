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
        if (size.x > lv_obj_get_width(o)) { printf("FAIL clipped at %d px: %s\n", width, s); ++bad; }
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

static void list(unsigned state, unsigned lang)
{
    CfAppMsg m;
    item(1, 0, "e90-n57-monitor", "Live Monitor", "0.9.1", "0.9.2");
    item(1, 2, "diag", "BMW Diagnostics", "1.0.0", 0);
    item(1, 0, "alerts", "BMW Alerts", "1.0.0", 0);
    item(1, 0, "xdrive", "xDrive", "1.0.0", 0);
    item(2, 0, "trip", "Trip Log", "0.3.0", 0);
    memset(&m, 0, sizeof m);
    m.c = state | lang << 8 | lang << 12;
    cf_manager_item(&m);
}

/* The same with "Live Monitor" and "Trip Log" as given (0: not installed), and without "BMW Diagnostics" if asked. */
static void after(unsigned state, unsigned lang, const char *live, const char *trip, int diag)
{
    CfAppMsg m;
    item(1, 0, "e90-n57-monitor", "Live Monitor", live, 0);
    if (diag) item(1, 2, "diag", "BMW Diagnostics", "1.0.0", 0);
    item(1, 0, "alerts", "BMW Alerts", "1.0.0", 0);
    item(1, 0, "xdrive", "xDrive", "1.0.0", 0);
    if (trip) item(1, 0, "trip", "Trip Log", trip, 0);
    memset(&m, 0, sizeof m);
    m.c = state | lang << 8 | lang << 12;
    cf_manager_item(&m);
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
            list(0, lang);
            shot("installed", lang);
            press(a, CICFW_KEY_PUSH);
            press(a, CICFW_KEY_CW);
            shot("detail", lang);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 2 && !strcmp(sent_id, "e90-n57-monitor"));
            /* The window: nothing else can be chosen until it has ended, and a list from before it began ends nothing. */
            shot("window-update", lang);
            list(0, lang); assert(!WINDOW_OK);
            list(1, lang); for (i = 0; i < 30; ++i) a->tick(20);
            sent = 99;
            press(a, CICFW_KEY_PUSH); press(a, CICFW_KEY_RIGHT); press(a, CICFW_KEY_CW);
            assert(sent == 99 && !WINDOW_OK);
            press(a, CICFW_KEY_BACK); assert(sent == 100); /* leaves the manager; it goes on */
            after(2, lang, "0.9.2", 0, 1); assert(WINDOW_OK);
            shot("window-updated", lang);
            press(a, CICFW_KEY_CW); assert(WINDOW_OK);
            press(a, CICFW_KEY_PUSH); assert(!WINDOW_OK);
            list(0, lang);
            press(a, CICFW_KEY_CW);
            press(a, CICFW_KEY_PUSH);
            press(a, CICFW_KEY_CW); press(a, CICFW_KEY_CW);
            sent = 0;
            press(a, CICFW_KEY_PUSH);
            assert(!sent); /* the first press only asks */
            shot("remove", lang);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 3 && !strcmp(sent_id, "diag"));
            list(1, lang);
            shot("window-remove", lang);
            after(0, lang, "0.9.2", 0, 0); assert(WINDOW_OK);
            shot("window-removed", lang);
            press(a, CICFW_KEY_BACK); assert(!WINDOW_OK);
            list(1, lang);
            press(a, CICFW_KEY_RIGHT);
            shot("usb", lang);
            press(a, CICFW_KEY_PUSH);
            press(a, CICFW_KEY_CW); press(a, CICFW_KEY_CW);
            shot("install", lang);
            sent = 0;
            press(a, CICFW_KEY_PUSH);
            assert(!sent); /* busy */
            list(0, lang);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 2 && !strcmp(sent_id, "trip"));
            shot("window-install", lang);
            list(1, lang);
            if (lang & 1) { after(0, lang, "0.9.1", "0.3.0", 1); shot("window-installed", lang); }
            else { list(0, lang); shot("window-failed", lang); }
            assert(WINDOW_OK);
            press(a, CICFW_KEY_PUSH);
            list(0, lang);
            /* never begun: it says so after a few seconds */
            press(a, CICFW_KEY_PUSH); press(a, CICFW_KEY_CW); press(a, CICFW_KEY_PUSH);
            for (i = 0; i < 290; ++i) a->tick(20);
            list(0, lang); assert(!WINDOW_OK);
            for (i = 0; i < 20; ++i) a->tick(20);
            list(0, lang); assert(WINDOW_OK);
            press(a, CICFW_KEY_PUSH);
            /* the page of an app: enable, autostart and status */
            press(a, CICFW_KEY_LEFT);
            item(1, 16 | 8 | 32, "e90-n57-monitor", "Live Monitor", "0.9.1", 0);
            item(1, 16 | 64, "diag", "BMW Diagnostics", "1.0.0", 0);
            item(1, 4 | 16, "xdrive", "xDrive", "1.0.0", 0);
            { CfAppMsg m; memset(&m, 0, sizeof m); m.c = lang << 8 | lang << 12; cf_manager_item(&m); }
            shot("flags", lang);
            press(a, CICFW_KEY_PUSH);
            for (i = 0; i < 10; ++i) press(a, CICFW_KEY_CW);
            shot("app", lang);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 9);
            press(a, CICFW_KEY_CCW);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 10);
            press(a, CICFW_KEY_BACK);
            press(a, CICFW_KEY_CW); press(a, CICFW_KEY_CW);
            press(a, CICFW_KEY_PUSH);
            shot("disabled", lang);
            press(a, CICFW_KEY_BACK);
            press(a, CICFW_KEY_RIGHT); press(a, CICFW_KEY_RIGHT);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 6);
            press(a, CICFW_KEY_CW);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 7);
            press(a, CICFW_KEY_CW);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 8);
            list(8, lang); assert(!WINDOW_OK); /* of the copy before */
            list(1, lang);
            shot("window-logs", lang);
            list(8, lang); assert(WINDOW_OK);
            shot("window-copied", lang);
            press(a, CICFW_KEY_PUSH);
            shot("copied", lang);
            press(a, CICFW_KEY_CW);
            press(a, CICFW_KEY_PUSH);
            shot("info", lang);
            press(a, CICFW_KEY_BACK);
            list(2 | 4 | 16, lang);
            shot("settings", lang);
            press(a, CICFW_KEY_CW);
            sent = 0;
            press(a, CICFW_KEY_PUSH);
            assert(!sent);
            shot("restart", lang);
            press(a, CICFW_KEY_PUSH);
            assert(sent == 4);
            press(a, CICFW_KEY_RIGHT);
        }
        {
            CfAppMsg m;
            char name[16];
            for (i = 0; i < 14; ++i) { snprintf(name, sizeof name, "App %u", i + 1); item(1, 0, name, name, "1.0", 0); }
            memset(&m, 0, sizeof m); m.c = 1u << 8; cf_manager_item(&m);
            for (i = 0; i < 20; ++i) press(a, CICFW_KEY_CW);
            shot("many", 1);
            press(a, CICFW_KEY_RIGHT);
            shot("empty", 1);
            press(a, CICFW_KEY_LEFT);
        }
        press(a, CICFW_KEY_BACK);
        assert(sent == 100);
    }
    if (!bad) puts("manager OK");
    return bad != 0;
}
