/* Built-in full-screen app manager, linked into cicfw-app. The runtime does the work.
 * Same look as Live Monitor: colours, rows, buttons and tabs. */
#include "cicfw/app.h"
#include "app/wire.h"
#include "runtime/lang.h"
#include <stdio.h>
#include <string.h>

int cf_manager_send(unsigned cmd, const char *id);

LV_FONT_DECLARE(cf_font_16)

#define BG 0x071119
#define PANEL 0x0e2233
#define EDGE 0x1d4a66
#define SELECT 0x14384f
#define FOCUS 0x7fd4ff
#define HOT 0xff2a2a
#define CAPTION 0x5fc8f5
#define TEXT 0xeafaff
#define MUTED 0x8fb4c8
#define DANGER 0xff6a5c
#define DANGER_BG 0x2a1416

/* Commands of the runtime (CF_CMD_* in runtime/menu.h). */
enum { REFRESH = 0, INSTALL = 2, REMOVE = 3, RESTART = 4, LOGGING = 6, LANGUAGE = 7 };
enum { BUSY = 1, PENDING = 2, LOGS = 4 }; /* bits of the state */
enum { INSTALLED, USB, SETTINGS, TABS };

/* The fonts only have ASCII: no accents here. */
enum {
    T_TAB_INSTALLED, T_TAB_USB, T_TAB_SETTINGS, T_INSTALLED, T_USB, T_SETTINGS, T_WORKING, T_PENDING, T_READY,
    T_BACK, T_INSTALL, T_UPDATE, T_CURRENT, T_REMOVE, T_AGAIN, T_VERSION, T_ON_USB, T_NEEDS_FW,
    T_NONE_USB, T_NONE, T_LOGGING, T_ON, T_OFF, T_LANGUAGE, T_RESTART, T_RESTART_APPLY, T_RESTART_AGAIN, TEXTS
};
static const char *const texts[TEXTS][CF_LANGS - 1] = {
    {"INSTALLED", "INSTALADAS", "INSTALLIERT", "INSTALLEES", "INSTALLATE"},
    {"USB", "USB", "USB", "USB", "USB"},
    {"SETTINGS", "AJUSTES", "EINSTELLUNGEN", "REGLAGES", "IMPOSTAZIONI"},
    {"Installed apps", "Apps instaladas", "Installierte Apps", "Apps installees", "App installate"},
    {"New apps on USB", "Apps nuevas en el USB", "Neue Apps auf USB", "Nouvelles apps sur USB", "Nuove app su USB"},
    {"Settings", "Ajustes", "Einstellungen", "Reglages", "Impostazioni"},
    {"Working...", "En curso...", "Vorgang laeuft...", "En cours...", "In corso..."},
    {"Restart pending", "Reinicio pendiente", "Neustart ausstehend", "Redemarrage en attente", "Riavvio in sospeso"},
    {"Ready", "Listo", "Bereit", "Pret", "Pronto"},
    {"Back", "Volver", "Zurueck", "Retour", "Indietro"},
    {"Install", "Instalar", "Installieren", "Installer", "Installa"},
    {"Update", "Actualizar", "Aktualisieren", "Mettre a jour", "Aggiorna"},
    {"Up to date", "Al dia", "Aktuell", "A jour", "Aggiornata"},
    {"Remove", "Borrar", "Entfernen", "Supprimer", "Rimuovi"},
    {"Press again", "Pulsa otra vez", "Nochmal druecken", "Appuyer encore", "Premi ancora"},
    {"Version", "Version", "Version", "Version", "Versione"},
    {"Version on USB", "Version en el USB", "Version auf USB", "Version sur USB", "Versione su USB"},
    {"Needs a newer CFW", "Necesita un CFW mas nuevo", "Braucht ein neueres CFW", "Necessite un CFW plus recent",
     "Richiede un CFW piu recente"},
    {"No new apps on USB", "No hay apps nuevas en el USB", "Keine neuen Apps auf USB", "Aucune nouvelle app sur USB",
     "Nessuna nuova app su USB"},
    {"No apps installed", "No hay apps instaladas", "Keine Apps installiert", "Aucune app installee",
     "Nessuna app installata"},
    {"Logging", "Registros", "Protokoll", "Journal", "Registro"},
    {"on", "activados", "an", "actif", "attivo"},
    {"off", "desactivados", "aus", "inactif", "spento"},
    {"Language", "Idioma", "Sprache", "Langue", "Lingua"},
    {"Restart CIC", "Reiniciar CIC", "CIC neu starten", "Redemarrer le CIC", "Riavvia CIC"},
    {"Restart CIC to apply changes", "Reiniciar CIC para aplicar los cambios", "CIC neu starten, um Aenderungen anzuwenden",
     "Redemarrer le CIC pour appliquer", "Riavvia CIC per applicare le modifiche"},
    {"Press again to restart the CIC", "Pulsa otra vez para reiniciar el CIC", "Nochmal druecken: CIC startet neu",
     "Appuyer encore pour redemarrer le CIC", "Premi ancora per riavviare il CIC"}
};

#define MAX_ITEMS 48
typedef struct { unsigned kind, flags; char id[64], name[64], ver[32], upd[32]; } Item;
typedef struct { const char *left; char right[80]; unsigned color; } Row;
static Item items[MAX_ITEMS], staged[MAX_ITEMS];
static unsigned count, staged_n, state;
static int W, H, tab, focus, detail = -1, armed, listed, map[MAX_ITEMS];
static uint32_t since;

static const char *t(unsigned id)
{
    unsigned lang = state >> 8 & 15u;
    return texts[id][lang > CF_LANG_AUTO && lang < CF_LANGS ? lang - CF_LANG_EN : 0];
}

static lv_obj_t *label(lv_obj_t *p, const char *text, int x, int y, int w, const lv_font_t *font, unsigned color, int align)
{
    lv_obj_t *o = lv_label_create(p);
    lv_label_set_long_mode(o, LV_LABEL_LONG_CLIP);
    lv_label_set_text(o, text);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_width(o, w);
    lv_obj_set_style_text_font(o, font, 0);
    lv_obj_set_style_text_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(o, align, 0);
    return o;
}

static lv_obj_t *bar(lv_obj_t *p, int x, int y, int w, int h, unsigned color)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

/* A row or a button; the chosen one has the red mark. */
static lv_obj_t *card(int x, int y, int w, int h, int on, unsigned fill)
{
    lv_obj_t *o = bar(lv_scr_act(), x, y, w, h, on ? SELECT : fill);
    lv_obj_set_style_radius(o, 4, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(on ? FOCUS : EDGE), 0);
    if (on) bar(o, 0, 0, 5, h - 2, HOT);
    return o;
}

/* Rows of the current tab; returns how many. */
static int rows(Row *r)
{
    int n = 0;
    unsigned i;
    if (tab == SETTINGS) {
        memset(r, 0, 3 * sizeof *r);
        r[0].left = t(T_LOGGING);
        snprintf(r[0].right, sizeof r[0].right, "%s", t(state & LOGS ? T_ON : T_OFF));
        r[1].left = t(T_LANGUAGE);
        snprintf(r[1].right, sizeof r[1].right, "%s", cf_lang_name(state >> 12 & 15u, 1));
        r[2].left = t(armed ? T_RESTART_AGAIN : state & PENDING ? T_RESTART_APPLY : T_RESTART);
        return 3;
    }
    for (i = 0; i < count; ++i) {
        const Item *p = &items[i];
        if (p->kind != (unsigned)tab + 1u) continue;
        map[n] = (int)i;
        r[n].left = p->name;
        r[n].color = p->upd[0] ? CAPTION : MUTED;
        if (p->upd[0]) snprintf(r[n].right, sizeof r[n].right, "%s  >  %s", p->ver, p->upd);
        else snprintf(r[n].right, sizeof r[n].right, "%s", p->ver);
        ++n;
    }
    return n;
}

static int buttons(void) { return items[detail].kind == 2 ? 2 : 3; }

static void info_line(int y, const char *name, const char *value, unsigned color)
{
    lv_obj_t *s = lv_scr_act();
    label(s, name, 42, y + 8, *value ? W / 3 : W - 84, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_LEFT);
    if (*value) label(s, value, W / 3 + 50, y + 8, W * 2 / 3 - 92, &lv_font_montserrat_20, color, LV_TEXT_ALIGN_RIGHT);
    bar(s, 24, y + 40, W - 48, 1, PANEL);
}

static void draw_detail(void)
{
    const Item *p = &items[detail];
    int i, n = buttons(), w = (W - 48 - 16) / 3, y = 112;
    const char *b[3];
    b[0] = t(T_BACK);
    b[1] = t(p->kind == 2 ? T_INSTALL : p->upd[0] ? T_UPDATE : T_CURRENT);
    b[2] = t(armed ? T_AGAIN : T_REMOVE);
    for (i = 0; i < n; ++i) {
        int off = i == 1 && p->kind == 1 && !p->upd[0];
        label(card(24 + i * (w + 8), 50, w, 42, focus == i, i == 2 ? DANGER_BG : PANEL), b[i], 8, 9, w - 18,
              &lv_font_montserrat_20, i == 2 ? DANGER : off ? MUTED : TEXT, LV_TEXT_ALIGN_CENTER);
    }
    info_line(y, t(T_VERSION), p->ver, TEXT);
    if (p->upd[0]) info_line(y += 42, t(T_ON_USB), p->upd, CAPTION);
    if (p->flags & 2u) info_line(y += 42, t(T_NEEDS_FW), "", TEXT);
}

static void draw_list(void)
{
    static Row r[MAX_ITEMS];
    int i, first, n = rows(r), fit = (H - 43 - 54) / 42, w = W - 48;
    if (focus >= n) focus = n ? n - 1 : 0;
    first = focus >= fit ? focus - fit + 1 : 0;
    for (i = first; i < n && i < first + fit; ++i) {
        lv_obj_t *o = card(24, 50 + (i - first) * 42, w, 38, i == focus, PANEL);
        int wide = r[i].right[0] ? w * 3 / 5 : w - 36;
        label(o, r[i].left, 18, 7, wide, &lv_font_montserrat_20,
              tab == SETTINGS && i == 2 && armed ? DANGER : TEXT, LV_TEXT_ALIGN_LEFT);
        label(o, r[i].right, 22 + wide, 7, w - wide - 42, &lv_font_montserrat_20,
              r[i].color ? r[i].color : MUTED, LV_TEXT_ALIGN_RIGHT);
    }
    if (n > fit) { /* where the list is */
        int track = fit * 42 - 4, thumb = track * fit / n;
        bar(lv_scr_act(), W - 14, 50 + (track - thumb) * first / (n - fit), 4, thumb, FOCUS);
    }
    if (!n) label(lv_scr_act(), t(tab == USB ? T_NONE_USB : T_NONE), 42, 58, w - 36, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_LEFT);
}

static void draw(void)
{
    int i, w = W / TABS;
    lv_obj_t *s = lv_scr_act();
    lv_obj_clean(s);
    lv_obj_set_style_bg_color(s, lv_color_hex(BG), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    if (!listed) return; /* the list comes at once, with the language */
    label(s, detail >= 0 ? items[detail].name : t(T_INSTALLED + (unsigned)tab), 24, 10, W / 2, &lv_font_montserrat_20, CAPTION, LV_TEXT_ALIGN_LEFT);
    label(s, t(state & BUSY ? T_WORKING : state & PENDING ? T_PENDING : T_READY), W - 316, 13, 300,
          &lv_font_montserrat_14, TEXT, LV_TEXT_ALIGN_RIGHT);
    if (detail >= 0) draw_detail();
    else draw_list();
    for (i = 0; i < TABS; ++i) {
        lv_obj_t *o = bar(s, i * W / TABS + 3, H - 43, w - 6, 39, i == tab ? SELECT : BG), *l;
        lv_obj_set_style_radius(o, 4, 0);
        if (i == tab) {
            lv_obj_set_style_border_width(o, 1, 0);
            lv_obj_set_style_border_color(o, lv_color_hex(EDGE), 0);
            bar(o, 0, 35, w - 8, 3, HOT);
        }
        l = label(o, t(T_TAB_INSTALLED + (unsigned)i), 2, 9, w - 10, &cf_font_16, i == tab ? TEXT : MUTED, LV_TEXT_ALIGN_CENTER);
        lv_obj_set_style_text_letter_space(l, 1, 0);
    }
}

static void leave_detail(void) { detail = -1; focus = 0; armed = 0; }

static void push(void)
{
    static Row r[MAX_ITEMS];
    if (detail >= 0) {
        const Item *p = &items[detail];
        if (focus == 0) leave_detail();
        else if (state & BUSY) return;
        else if (focus == 1 && (p->kind == 2 || p->upd[0])) {
            cf_manager_send(INSTALL, p->id);
            leave_detail();
        } else if (focus == 2) {
            if (!armed) { armed = 1; return; }
            cf_manager_send(REMOVE, p->id);
            leave_detail();
        }
        return;
    }
    if (focus >= rows(r)) return;
    if (tab != SETTINGS) { detail = map[focus]; focus = 0; }
    else if (focus == 0) cf_manager_send(LOGGING, "");
    else if (focus == 1) cf_manager_send(LANGUAGE, "");
    else if (!armed) armed = 1;
    else { armed = 0; cf_manager_send(RESTART, ""); }
}

static int key(const CicFwKeyEventV1 *k)
{
    int step = 0;
    if (!k->pressed) return 1;
    if (k->key == CICFW_KEY_CW || k->key == CICFW_KEY_DOWN) step = 1;
    if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) step = -1;
    if (step) {
        focus += step;
        if (focus < 0) focus = 0;
        if (detail >= 0 && focus >= buttons()) focus = buttons() - 1;
        armed = 0;
    } else if (k->key == CICFW_KEY_PUSH) push();
    else if (k->key == CICFW_KEY_LEFT || k->key == CICFW_KEY_RIGHT) {
        tab = (tab + (k->key == CICFW_KEY_RIGHT ? 1 : TABS - 1)) % TABS;
        leave_detail();
    } else if (k->key == CICFW_KEY_BACK) {
        if (detail >= 0) leave_detail();
        else { cfw_hmi_fullscreen(0); return 1; }
    }
    draw();
    return 1;
}

void cf_manager_item(CfAppMsg *m)
{
    const char *s[4];
    unsigned i;
    if (m->a) { /* one app */
        Item *p;
        if (staged_n >= MAX_ITEMS) return;
        p = &staged[staged_n++];
        memset(p, 0, sizeof *p);
        cf_app_unpack(m, s, 4);
        p->kind = m->a; p->flags = m->c;
        snprintf(p->id, sizeof p->id, "%s", s[0] ? s[0] : "");
        snprintf(p->name, sizeof p->name, "%s", s[1] ? s[1] : "");
        snprintf(p->ver, sizeof p->ver, "%s", s[2] ? s[2] : "");
        snprintf(p->upd, sizeof p->upd, "%s", s[3] ? s[3] : "");
        return;
    }
    /* end of the list: m->c = state bits, language in use and chosen */
    i = staged_n; staged_n = 0;
    if (listed && i == count && m->c == state && !memcmp(items, staged, i * sizeof *items)) return;
    if (detail >= 0 && (detail >= (int)i || strcmp(items[detail].id, staged[detail].id))) leave_detail();
    memcpy(items, staged, i * sizeof *items);
    count = i; state = m->c; listed = 1;
    if (detail >= 0 && focus >= buttons()) focus = buttons() - 1;
    if (W) draw();
}

static int open_screen(CicFwUi *ui, int w, int h)
{
    (void)ui; W = w; H = h; draw();
    return 0;
}

static void visible(int on)
{
    armed = 0;
    if (on) cf_manager_send(REFRESH, "");
}

static void tick(uint32_t ms)
{
    since += ms;
    if (since >= 2000u) { since = 0; cf_manager_send(REFRESH, ""); }
}

static const CfwApp app = {
    .abi = CFW_APP_ABI, .struct_size = sizeof(CfwApp), .flags = CFW_APP_OWN_UI,
    .contract = CICFW_UI_CONTRACT, .open = open_screen, .visible = visible, .key = key, .tick = tick,
};
const CfwApp *cf_manager_query(void) { return &app; }
