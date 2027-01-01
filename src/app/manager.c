/* Built-in full-screen app manager, linked into cicfw-app. The runtime does the work.
 * Same look as Live Monitor: colours, rows, buttons and tabs. */
#include "cicfw/app.h"
#include "app/wire.h"
#include "runtime/lang.h"
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>

int cf_manager_send(unsigned cmd, const char *id);

LV_FONT_DECLARE(cf_font_16)
/* The font of LVGL, and the letters it lacks (letters.c). */
LV_FONT_DECLARE(cf_text_20)
#undef lv_font_montserrat_20
#define lv_font_montserrat_20 cf_text_20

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

#define VERSION "0.12.7" /* CF_VERSION_TEXT in runtime.c */
#ifndef CF_MANAGER_DISK
#define CF_MANAGER_DISK "/mnt/hbdebug"
#endif
/* Commands of the runtime (CF_CMD_* in runtime/menu.h). */
enum { REFRESH = 0, INSTALL = 2, REMOVE = 3, RESTART = 4, LOGGING = 6, LANGUAGE = 7, COPY_LOGS = 8, AUTOSTART = 9, ENABLE = 10 };
enum { BUSY = 1, PENDING = 2, LOGS = 4, COPIED = 8, NOT_COPIED = 16 }; /* bits of the state */
enum { NEEDS_FW = 2, DISABLED = 4, AUTO_ON = 8, AUTO_CAN = 16, RUNNING = 32, CRASHED = 64 }; /* of an app */
enum { BACK_BUTTON, MAIN_BUTTON, REMOVE_BUTTON, ENABLE_ROW, AUTO_ROW };
enum { S_LOGGING, S_LANGUAGE, S_LOGS, S_INFO, S_RESTART, S_ROWS };
enum { INSTALLED, USB, SETTINGS, TABS };

/* The first five without accents, which the fonts of LVGL do not have; the rest is in letters.c. */
enum {
    T_TAB_INSTALLED, T_TAB_USB, T_TAB_SETTINGS, T_INSTALLED, T_USB, T_SETTINGS, T_WORKING, T_PENDING, T_READY,
    T_BACK, T_INSTALL, T_UPDATE, T_CURRENT, T_REMOVE, T_AGAIN, T_VERSION, T_ON_USB, T_NEEDS_FW,
    T_NONE_USB, T_NONE, T_LOGGING, T_ON, T_OFF, T_LANGUAGE, T_RESTART, T_RESTART_APPLY, T_RESTART_AGAIN,
    T_COPY_LOGS, T_COPIED, T_NOT_COPIED, T_INFO, T_START_WITH, T_APP_STATE, T_ENABLED, T_DISABLED, T_YES, T_NO,
    T_STATUS, T_IS_RUNNING, T_NOT_RUNNING, T_HAS_CRASHED, T_FREE, T_APPS_COUNT, T_APPS_RUNNING, T_APPS_CRASHED, T_NOBODY,
    T_INSTALLING, T_UPDATING, T_REMOVING, T_COPYING, T_WAIT, T_KEEP_USB, T_WAS_INSTALLED, T_WAS_REMOVED, T_FAILED,
    TEXTS
};
static const char *const texts[TEXTS][CF_LANGS - 1] = {
    {"INSTALLED", "INSTALADAS", "INSTALLIERT", "INSTALLEES", "INSTALLATE",
     "GEÏNSTALLEERD", "INSTALADAS", "ZAINSTALOWANE", "УСТАНОВЛЕНО"},
    {"USB", "USB", "USB", "USB", "USB",
     "USB", "USB", "USB", "USB"},
    {"SETTINGS", "AJUSTES", "EINSTELLUNGEN", "REGLAGES", "IMPOSTAZIONI",
     "INSTELLINGEN", "DEFINIÇÕES", "USTAWIENIA", "НАСТРОЙКИ"},
    {"Installed apps", "Apps instaladas", "Installierte Apps", "Apps installees", "App installate",
     "Geïnstalleerde apps", "Apps instaladas", "Zainstalowane aplikacje", "Установленные приложения"},
    {"New apps on USB", "Apps nuevas en el USB", "Neue Apps auf USB", "Nouvelles apps sur USB", "Nuove app su USB",
     "Nieuwe apps op USB", "Apps novas no USB", "Nowe aplikacje na USB", "Новые приложения на USB"},
    {"Settings", "Ajustes", "Einstellungen", "Reglages", "Impostazioni",
     "Instellingen", "Definições", "Ustawienia", "Настройки"},
    {"Working...", "En curso...", "Vorgang laeuft...", "En cours...", "In corso...",
     "Bezig...", "Em curso...", "Praca...", "Выполняется..."},
    {"Restart pending", "Reinicio pendiente", "Neustart ausstehend", "Redemarrage en attente", "Riavvio in sospeso",
     "Herstart nodig", "Reinício pendente", "Oczekuje na restart", "Нужен перезапуск"},
    {"Ready", "Listo", "Bereit", "Pret", "Pronto",
     "Gereed", "Pronto", "Gotowe", "Готово"},
    {"Back", "Volver", "Zurueck", "Retour", "Indietro",
     "Terug", "Voltar", "Wstecz", "Назад"},
    {"Install", "Instalar", "Installieren", "Installer", "Installa",
     "Installeren", "Instalar", "Zainstaluj", "Установить"},
    {"Update", "Actualizar", "Aktualisieren", "Mettre a jour", "Aggiorna",
     "Bijwerken", "Atualizar", "Aktualizuj", "Обновить"},
    {"Up to date", "Al dia", "Aktuell", "A jour", "Aggiornata",
     "Actueel", "Atualizada", "Aktualna", "Последняя"},
    {"Remove", "Borrar", "Entfernen", "Supprimer", "Rimuovi",
     "Verwijderen", "Remover", "Usuń", "Удалить"},
    {"Press again", "Pulsa otra vez", "Nochmal druecken", "Appuyer encore", "Premi ancora",
     "Druk nogmaals", "Prima outra vez", "Naciśnij ponownie", "Нажмите ещё раз"},
    {"Version", "Version", "Version", "Version", "Versione",
     "Versie", "Versão", "Wersja", "Версия"},
    {"Version on USB", "Version en el USB", "Version auf USB", "Version sur USB", "Versione su USB",
     "Versie op USB", "Versão no USB", "Wersja na USB", "Версия на USB"},
    {"Needs a newer CFW", "Necesita un CFW mas nuevo", "Braucht ein neueres CFW", "Necessite un CFW plus recent",
     "Richiede un CFW piu recente",
     "Heeft een nieuwere CFW nodig", "Precisa de um CFW mais recente", "Wymaga nowszego CFW", "Нужна более новая версия CFW"},
    {"No new apps on USB", "No hay apps nuevas en el USB", "Keine neuen Apps auf USB", "Aucune nouvelle app sur USB",
     "Nessuna nuova app su USB",
     "Geen nieuwe apps op USB", "Sem apps novas no USB", "Brak nowych aplikacji na USB", "На USB нет новых приложений"},
    {"No apps installed", "No hay apps instaladas", "Keine Apps installiert", "Aucune app installee",
     "Nessuna app installata",
     "Geen apps geïnstalleerd", "Sem apps instaladas", "Brak zainstalowanych aplikacji", "Приложения не установлены"},
    {"Logging", "Registros", "Protokoll", "Journal", "Registro",
     "Logboek", "Registos", "Zapis logów", "Журнал"},
    {"on", "activados", "an", "actif", "attivo",
     "aan", "ligados", "wł.", "вкл."},
    {"off", "desactivados", "aus", "inactif", "spento",
     "uit", "desligados", "wył.", "выкл."},
    {"Language", "Idioma", "Sprache", "Langue", "Lingua",
     "Taal", "Idioma", "Język", "Язык"},
    {"Restart CIC", "Reiniciar CIC", "CIC neu starten", "Redemarrer le CIC", "Riavvia CIC",
     "CIC herstarten", "Reiniciar CIC", "Uruchom ponownie CIC", "Перезапустить CIC"},
    {"Restart CIC to apply changes", "Reiniciar CIC para aplicar los cambios", "CIC neu starten, um Aenderungen anzuwenden",
     "Redemarrer le CIC pour appliquer", "Riavvia CIC per applicare le modifiche",
     "CIC herstarten om wijzigingen toe te passen", "Reiniciar CIC para aplicar as alterações", "Uruchom ponownie CIC, aby zastosować zmiany", "Перезапустить CIC для применения изменений"},
    {"Press again to restart the CIC", "Pulsa otra vez para reiniciar el CIC", "Nochmal druecken: CIC startet neu",
     "Appuyer encore pour redemarrer le CIC", "Premi ancora per riavviare il CIC",
     "Druk nogmaals om de CIC te herstarten", "Prima outra vez para reiniciar o CIC", "Naciśnij ponownie, aby uruchomić CIC od nowa", "Нажмите ещё раз для перезапуска CIC"},
    {"Copy logs to USB", "Copiar registros al USB", "Protokolle auf USB kopieren", "Copier les journaux sur USB",
     "Copia registri su USB",
     "Logs naar USB kopiëren", "Copiar registos para USB", "Kopiuj logi na USB", "Копировать журналы на USB"},
    {"Logs copied to USB", "Registros copiados al USB", "Protokolle auf USB kopiert", "Journaux copies sur USB",
     "Registri copiati su USB",
     "Logs naar USB gekopieerd", "Registos copiados para USB", "Logi skopiowane na USB", "Журналы скопированы на USB"},
    {"Could not copy the logs", "No se copiaron los registros", "Kopieren fehlgeschlagen", "Copie impossible",
     "Copia non riuscita",
     "Logs niet gekopieerd", "Registos não copiados", "Nie skopiowano logów", "Журналы не скопированы"},
    {"Information", "Informacion", "Information", "Informations", "Informazioni",
     "Informatie", "Informação", "Informacje", "Информация"},
    {"Start with the CIC", "Arrancar con el CIC", "Mit dem CIC starten", "Demarrer avec le CIC", "Avvia con il CIC",
     "Starten met de CIC", "Arrancar com o CIC", "Uruchamiaj z CIC", "Запускать вместе с CIC"},
    {"App", "App", "App", "App", "App",
     "App", "App", "Aplikacja", "Приложение"},
    {"Enabled", "Activada", "Aktiv", "Activee", "Attiva",
     "Ingeschakeld", "Ativada", "Włączona", "Включено"},
    {"Disabled", "Desactivada", "Deaktiviert", "Desactivee", "Disattivata",
     "Uitgeschakeld", "Desativada", "Wyłączona", "Отключено"},
    {"on", "si", "an", "oui", "si",
     "ja", "sim", "tak", "да"},
    {"off", "no", "aus", "non", "no",
     "nee", "não", "nie", "нет"},
    {"Status", "Estado", "Status", "Etat", "Stato",
     "Status", "Estado", "Stan", "Состояние"},
    {"Running", "En marcha", "Laeuft", "En marche", "In esecuzione",
     "Actief", "Em execução", "Działa", "Работает"},
    {"Not running", "Parada", "Gestoppt", "Arretee", "Ferma",
     "Niet actief", "Parada", "Nie działa", "Не запущено"},
    {"Closed after an error", "Cerrada por un error", "Nach Fehler beendet", "Fermee apres une erreur",
     "Chiusa per un errore",
     "Gesloten na een fout", "Fechada por um erro", "Zamknięta po błędzie", "Закрыто из-за ошибки"},
    {"Free space on the CIC", "Espacio libre en el CIC", "Freier Speicher im CIC", "Espace libre sur le CIC",
     "Spazio libero sul CIC",
     "Vrije ruimte op de CIC", "Espaço livre no CIC", "Wolne miejsce w CIC", "Свободно на CIC"},
    {"Apps installed", "Apps instaladas", "Installierte Apps", "Apps installees", "App installate",
     "Geïnstalleerde apps", "Apps instaladas", "Zainstalowane aplikacje", "Приложений"},
    {"Apps running", "Apps en marcha", "Laufende Apps", "Apps en marche", "App in esecuzione",
     "Actieve apps", "Apps em execução", "Działające aplikacje", "Запущено"},
    {"Closed by an error", "Cerradas por un error", "Durch Fehler beendet", "Fermees sur erreur", "Chiuse per errore",
     "Gesloten door een fout", "Fechadas por um erro", "Zamknięte przez błąd", "Закрыто из-за ошибки"},
    {"none", "ninguna", "keine", "aucune", "nessuna",
     "geen", "nenhuma", "brak", "нет"},
    {"Installing", "Instalando", "Wird installiert", "Installation en cours", "Installazione in corso",
     "Wordt geïnstalleerd", "A instalar", "Instalowanie", "Установка"},
    {"Updating", "Actualizando", "Wird aktualisiert", "Mise a jour en cours", "Aggiornamento in corso",
     "Wordt bijgewerkt", "A atualizar", "Aktualizowanie", "Обновление"},
    {"Removing", "Borrando", "Wird entfernt", "Suppression en cours", "Rimozione in corso",
     "Wordt verwijderd", "A remover", "Usuwanie", "Удаление"},
    {"Copying logs to USB", "Copiando registros al USB", "Protokolle werden kopiert", "Copie des journaux sur USB",
     "Copia dei registri su USB",
     "Logs worden gekopieerd", "A copiar registos para USB", "Kopiowanie logów na USB", "Копирование журналов на USB"},
    {"Please wait...", "Espera, por favor...", "Bitte warten...", "Veuillez patienter...", "Attendere prego...",
     "Even geduld...", "Aguarde, por favor...", "Proszę czekać...", "Подождите..."},
    {"Do not remove the USB stick", "No quites el USB", "USB-Stick nicht abziehen", "Ne pas retirer la cle USB",
     "Non rimuovere la chiavetta USB",
     "Verwijder de USB-stick niet", "Não retire a pen USB", "Nie wyjmuj pamięci USB", "Не вынимайте USB-накопитель"},
    {"Installed", "Instalada", "Installiert", "Installee", "Installata",
     "Geïnstalleerd", "Instalada", "Zainstalowano", "Установлено"},
    {"Removed", "Borrada", "Entfernt", "Supprimee", "Rimossa",
     "Verwijderd", "Removida", "Usunięto", "Удалено"},
    {"It did not work. Please try again.", "No ha funcionado. Intentalo otra vez.", "Nicht gelungen. Bitte nochmal versuchen.",
     "Echec. Veuillez reessayer.", "Non riuscito. Riprova.",
     "Niet gelukt. Probeer het opnieuw.", "Não funcionou. Tente outra vez.", "Nie udało się. Spróbuj ponownie.", "Не удалось. Попробуйте ещё раз."}
};

#define MAX_ITEMS 48
typedef struct { unsigned kind, flags; char id[64], name[64], ver[32], upd[32]; } Item;
typedef struct { const char *left; char right[80]; unsigned color; } Row;
static Item items[MAX_ITEMS], staged[MAX_ITEMS];
static unsigned count, staged_n, state;
static int W, H, tab, focus, detail = -1, info, armed, listed, map[MAX_ITEMS];
static uint32_t since;
/* The window over the page while something is copied or removed, and then its result. */
enum { NO_JOB, JOB_WAITS, JOB_RUNS, JOB_DONE, JOB_FAILED };
#define JOB_START_MS 6000u /* the runtime says "working" at once; without that for so long, nothing was begun */
static struct { int at; unsigned cmd; int update; uint32_t ms; char id[64], name[64], ver[32]; } job;
static lv_obj_t *job_bar; /* moves while it lasts */
static int job_w, job_x;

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

static const char *language_name(unsigned choice)
{
    return choice == CF_LANG_PT ? "Português" : choice == CF_LANG_RU ? "Русский" : cf_lang_name(choice, 1);
}

/* Rows of the current tab; returns how many. */
static int rows(Row *r)
{
    int n = 0;
    unsigned i;
    if (tab == SETTINGS) {
        memset(r, 0, S_ROWS * sizeof *r);
        r[S_LOGGING].left = t(T_LOGGING);
        snprintf(r[S_LOGGING].right, sizeof r[0].right, "%s", t(state & LOGS ? T_ON : T_OFF));
        r[S_LANGUAGE].left = t(T_LANGUAGE);
        snprintf(r[S_LANGUAGE].right, sizeof r[0].right, "%s", language_name(state >> 12 & 15u));
        r[S_LOGS].left = t(T_COPY_LOGS);
        r[S_INFO].left = t(T_INFO);
        r[S_RESTART].left = t(armed ? T_RESTART_AGAIN : state & PENDING ? T_RESTART_APPLY : T_RESTART);
        return S_ROWS;
    }
    for (i = 0; i < count; ++i) {
        const Item *p = &items[i];
        if (p->kind != (unsigned)tab + 1u) continue;
        map[n] = (int)i;
        r[n].left = p->name;
        r[n].color = p->upd[0] ? CAPTION : MUTED;
        if (p->flags & DISABLED) snprintf(r[n].right, sizeof r[n].right, "%s  -  %s", t(T_DISABLED), p->ver);
        else if (p->upd[0]) snprintf(r[n].right, sizeof r[n].right, "%s  >  %s", p->ver, p->upd);
        else snprintf(r[n].right, sizeof r[n].right, "%s", p->ver);
        ++n;
    }
    return n;
}

/* What can be chosen on the page of an app, in order. */
static int choices(int *what)
{
    const Item *p = &items[detail];
    int n = 0;
    what[n++] = BACK_BUTTON;
    what[n++] = MAIN_BUTTON;
    if (p->kind == 2) return n;
    what[n++] = REMOVE_BUTTON;
    what[n++] = ENABLE_ROW;
    if ((p->flags & AUTO_CAN) && !(p->flags & DISABLED)) what[n++] = AUTO_ROW;
    return n;
}

static int buttons(void) { int what[5]; return choices(what); }

static void info_line(int y, const char *name, const char *value, unsigned color)
{
    lv_obj_t *s = lv_scr_act();
    label(s, name, 42, y + 8, *value ? W / 3 : W - 84, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_LEFT);
    if (*value) label(s, value, W / 3 + 50, y + 8, W * 2 / 3 - 92, &lv_font_montserrat_20, color, LV_TEXT_ALIGN_RIGHT);
    bar(s, 24, y + 40, W - 48, 1, PANEL);
}

/* A setting of the app: name left, value right. */
static void choice_row(int y, const char *name, const char *value, int on)
{
    lv_obj_t *o = card(24, y, W - 48, 38, on, PANEL);
    int wide = (W - 48) * 3 / 5;
    label(o, name, 18, 7, wide, &lv_font_montserrat_20, TEXT, LV_TEXT_ALIGN_LEFT);
    label(o, value, 22 + wide, 7, W - 48 - wide - 42, &lv_font_montserrat_20, CAPTION, LV_TEXT_ALIGN_RIGHT);
}

static void draw_detail(void)
{
    const Item *p = &items[detail];
    int what[5], i, n = choices(what), w = (W - 48 - 16) / 3, y = 100, buttons_n = p->kind == 2 ? 2 : 3;
    const char *b[3];
    b[0] = t(T_BACK);
    b[1] = t(p->kind == 2 ? T_INSTALL : p->upd[0] ? T_UPDATE : T_CURRENT);
    b[2] = t(armed ? T_AGAIN : T_REMOVE);
    for (i = 0; i < buttons_n; ++i) {
        int off = i == 1 && p->kind == 1 && !p->upd[0];
        label(card(24 + i * (w + 8), 50, w, 42, focus == i, i == 2 ? DANGER_BG : PANEL), b[i], 8, 9, w - 18,
              &lv_font_montserrat_20, i == 2 ? DANGER : off ? MUTED : TEXT, LV_TEXT_ALIGN_CENTER);
    }
    for (i = buttons_n; i < n; ++i, y += 42) {
        if (what[i] == ENABLE_ROW) choice_row(y, t(T_APP_STATE), t(p->flags & DISABLED ? T_DISABLED : T_ENABLED), focus == i);
        else choice_row(y, t(T_START_WITH), t(p->flags & AUTO_ON ? T_YES : T_NO), focus == i);
    }
    y += p->kind == 2 ? 12 : 0;
    info_line(y, t(T_VERSION), p->ver, TEXT);
    if (p->upd[0]) info_line(y += 42, t(T_ON_USB), p->upd, CAPTION);
    if (p->kind == 1)
        info_line(y += 42, t(T_STATUS), t(p->flags & CRASHED ? T_HAS_CRASHED : p->flags & RUNNING ? T_IS_RUNNING : T_NOT_RUNNING),
                  p->flags & CRASHED ? DANGER : TEXT);
    if (p->flags & NEEDS_FW) info_line(y += 42, t(T_NEEDS_FW), "", TEXT);
}

static void draw_info(void)
{
    char value[200], number[32];
    struct statvfs disk;
    unsigned i, installed = 0, running = 0;
    int y = 100, w = (W - 48 - 16) / 3;
    size_t n = 0;
    label(card(24, 50, w, 42, 1, PANEL), t(T_BACK), 8, 9, w - 18, &lv_font_montserrat_20, TEXT, LV_TEXT_ALIGN_CENTER);
    info_line(y, "CIC Plugin Framework", VERSION, TEXT);
    if (!statvfs(CF_MANAGER_DISK, &disk))
        snprintf(number, sizeof number, "%lu MB",
                 (unsigned long)((double)disk.f_bavail * (double)disk.f_frsize / 1048576.0));
    else snprintf(number, sizeof number, "--");
    info_line(y += 42, t(T_FREE), number, TEXT);
    value[0] = 0;
    for (i = 0; i < count; ++i) {
        const Item *p = &items[i];
        if (p->kind != 1) continue;
        ++installed;
        if (p->flags & RUNNING) ++running;
        if ((p->flags & CRASHED) && n < sizeof value - 2)
            n += (size_t)snprintf(value + n, sizeof value - n, "%s%s", n ? ", " : "", p->name);
    }
    snprintf(number, sizeof number, "%u", installed);
    info_line(y += 42, t(T_APPS_COUNT), number, TEXT);
    snprintf(number, sizeof number, "%u", running);
    info_line(y += 42, t(T_APPS_RUNNING), number, TEXT);
    info_line(y += 42, t(T_APPS_CRASHED), value[0] ? value : t(T_NOBODY), value[0] ? DANGER : TEXT);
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
              tab == SETTINGS && i == S_RESTART && armed ? DANGER : TEXT, LV_TEXT_ALIGN_LEFT);
        label(o, r[i].right, 22 + wide, 7, w - wide - 42, &lv_font_montserrat_20,
              r[i].color ? r[i].color : MUTED, LV_TEXT_ALIGN_RIGHT);
    }
    if (n > fit) { /* where the list is */
        int track = fit * 42 - 4, thumb = track * fit / n;
        bar(lv_scr_act(), W - 14, 50 + (track - thumb) * first / (n - fit), 4, thumb, FOCUS);
    }
    if (!n) label(lv_scr_act(), t(tab == USB ? T_NONE_USB : T_NONE), 42, 58, w - 36, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_LEFT);
}

/* Where the moving part of the bar is: to the right end and back in 2.4 s. */
static int job_place(void)
{
    int range = job_w - job_w / 4, p = (int)(job.ms % 2400u);
    return range * (p < 1200 ? p : 2400 - p) / 1200;
}

static void draw_job(void)
{
    int w = W >= 1100 ? 720 : W - 80, h = 232, in = w - 48;
    int runs = job.at == JOB_WAITS || job.at == JOB_RUNS, restart = job.at == JOB_DONE && job.cmd != COPY_LOGS && (state & PENDING);
    lv_obj_t *o, *s = lv_scr_act();
    o = bar(s, 0, 0, W, H, BG); /* the page behind it is darker */
    lv_obj_set_style_bg_opa(o, LV_OPA_70, 0);
    o = bar(s, (W - w) / 2, (H - h) / 2 - 10, w, h, PANEL);
    lv_obj_set_style_radius(o, 6, 0);
    lv_obj_set_style_border_width(o, 2, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(job.at == JOB_FAILED ? DANGER : FOCUS), 0);
    if (job.name[0]) label(o, job.name, 22, 20, in, &lv_font_montserrat_20, CAPTION, LV_TEXT_ALIGN_CENTER);
    label(o, t(job.at == JOB_FAILED ? job.cmd == COPY_LOGS ? T_NOT_COPIED : T_FAILED :
               job.at == JOB_DONE ? job.cmd == COPY_LOGS ? T_COPIED : job.cmd == REMOVE ? T_WAS_REMOVED : T_WAS_INSTALLED :
               job.cmd == COPY_LOGS ? T_COPYING : job.cmd == REMOVE ? T_REMOVING : job.update ? T_UPDATING : T_INSTALLING),
          22, 58, in, &lv_font_montserrat_20, job.at == JOB_FAILED ? DANGER : TEXT, LV_TEXT_ALIGN_CENTER);
    if (runs) {
        job_w = in - 80;
        lv_obj_t *track = bar(o, 62, 104, job_w, 12, SELECT);
        lv_obj_set_style_radius(track, 6, 0);
        job_bar = bar(track, job_x = job_place(), 0, job_w / 4, 12, HOT);
        lv_obj_set_style_radius(job_bar, 6, 0);
        label(o, t(T_WAIT), 22, 138, in, &lv_font_montserrat_20, TEXT, LV_TEXT_ALIGN_CENTER);
        if (job.cmd != REMOVE) label(o, t(T_KEEP_USB), 22, 178, in, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_CENTER);
        return;
    }
    if (restart) label(o, t(T_RESTART_APPLY), 22, 102, in, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_CENTER);
    s = bar(o, (w - 180) / 2 - 2, 162, 180, 42, SELECT);
    lv_obj_set_style_radius(s, 4, 0);
    lv_obj_set_style_border_width(s, 1, 0);
    lv_obj_set_style_border_color(s, lv_color_hex(FOCUS), 0);
    bar(s, 0, 0, 5, 40, HOT);
    label(s, "OK", 8, 9, 162, &lv_font_montserrat_20, TEXT, LV_TEXT_ALIGN_CENTER);
}

static void begin_job(unsigned cmd, const Item *p)
{
    memset(&job, 0, sizeof job);
    job.at = JOB_WAITS; job.cmd = cmd;
    if (p) {
        strcpy(job.id, p->id); strcpy(job.name, p->name);
        job.update = p->kind == 1;
        strcpy(job.ver, p->kind == 1 ? p->upd : p->ver);
    }
    if (cf_manager_send(cmd, job.id)) job.at = JOB_FAILED;
}

/* A new list came: has it ended, and how? */
static int follow_job(void)
{
    unsigned i;
    int there = 0, ok;
    if (job.at != JOB_WAITS && job.at != JOB_RUNS) return 0;
    if (state & BUSY) { job.at = JOB_RUNS; return 0; }
    for (i = 0; i < count; ++i)
        if (items[i].kind == 1 && !strcmp(items[i].id, job.id)) there = !strcmp(items[i].ver, job.ver) ? 2 : 1;
    ok = job.cmd == COPY_LOGS ? (state & COPIED) != 0 : job.cmd == REMOVE ? !there : there == 2;
    if (job.at == JOB_WAITS) { /* perhaps a list from before it began, which can still tell how the last copy of the logs went */
        if (job.cmd == COPY_LOGS && job.ms < 1000u) return 0;
        if (!ok && !(job.cmd == COPY_LOGS && (state & NOT_COPIED)) && job.ms < JOB_START_MS) return 0;
    }
    job.at = ok ? JOB_DONE : JOB_FAILED;
    return 1;
}

static void draw(void)
{
    int i, w = W / TABS;
    lv_obj_t *s = lv_scr_act();
    lv_obj_clean(s);
    job_bar = 0;
    lv_obj_set_style_bg_color(s, lv_color_hex(BG), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    if (!listed) return; /* the list comes at once, with the language */
    label(s, info ? t(T_INFO) : detail >= 0 ? items[detail].name : t(T_INSTALLED + (unsigned)tab), 24, 10, W / 2,
          &lv_font_montserrat_20, CAPTION, LV_TEXT_ALIGN_LEFT);
    label(s, t(state & BUSY ? T_WORKING : state & COPIED ? T_COPIED : state & NOT_COPIED ? T_NOT_COPIED :
               state & PENDING ? T_PENDING : T_READY), W - 316, 12, 300,
          &cf_font_16, TEXT, LV_TEXT_ALIGN_RIGHT);
    if (info) draw_info();
    else if (detail >= 0) draw_detail();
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
    if (job.at) draw_job();
}

static void leave_detail(void) { detail = -1; info = 0; focus = 0; armed = 0; }

static void push(void)
{
    static Row r[MAX_ITEMS];
    if (info) { leave_detail(); focus = S_INFO; return; }
    if (detail >= 0) {
        const Item *p = &items[detail];
        int what[5], n = choices(what), on = focus < n ? what[focus] : BACK_BUTTON;
        if (on == BACK_BUTTON) leave_detail();
        else if (state & BUSY) return;
        else if (on == MAIN_BUTTON && (p->kind == 2 || p->upd[0])) {
            begin_job(INSTALL, p);
            leave_detail();
        } else if (on == REMOVE_BUTTON) {
            if (!armed) { armed = 1; return; }
            begin_job(REMOVE, p);
            leave_detail();
        } else if (on == ENABLE_ROW) cf_manager_send(ENABLE, p->id);
        else if (on == AUTO_ROW) cf_manager_send(AUTOSTART, p->id);
        return;
    }
    if (focus >= rows(r)) return;
    if (tab != SETTINGS) { detail = map[focus]; focus = 0; }
    else if (focus == S_LOGGING) cf_manager_send(LOGGING, "");
    else if (focus == S_LANGUAGE) cf_manager_send(LANGUAGE, "");
    else if (focus == S_LOGS) { if (!(state & BUSY)) begin_job(COPY_LOGS, 0); }
    else if (focus == S_INFO) { info = 1; focus = 0; armed = 0; }
    else if (!armed) armed = 1;
    else { armed = 0; cf_manager_send(RESTART, ""); }
}

static int key(const CicFwKeyEventV1 *k)
{
    int step = 0;
    if (!k->pressed) return 1;
    if (job.at == JOB_DONE || job.at == JOB_FAILED) { /* OK */
        if (k->key == CICFW_KEY_PUSH || k->key == CICFW_KEY_BACK) { job.at = NO_JOB; draw(); }
        return 1;
    }
    if (job.at) { /* it goes on without the manager, and the window is there again on return */
        if (k->key == CICFW_KEY_BACK) cfw_hmi_fullscreen(0);
        return 1;
    }
    if (k->key == CICFW_KEY_CW || k->key == CICFW_KEY_DOWN) step = 1;
    if (k->key == CICFW_KEY_CCW || k->key == CICFW_KEY_UP) step = -1;
    if (step && !info) {
        focus += step;
        if (focus < 0) focus = 0;
        if (detail >= 0 && focus >= buttons()) focus = buttons() - 1;
        armed = 0;
    } else if (k->key == CICFW_KEY_PUSH) push();
    else if (k->key == CICFW_KEY_LEFT || k->key == CICFW_KEY_RIGHT) {
        tab = (tab + (k->key == CICFW_KEY_RIGHT ? 1 : TABS - 1)) % TABS;
        leave_detail();
    } else if (k->key == CICFW_KEY_BACK) {
        if (info) { leave_detail(); focus = S_INFO; }
        else if (detail >= 0) leave_detail();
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
    if (listed && i == count && m->c == state && !memcmp(items, staged, i * sizeof *items)) {
        if (follow_job() && W) draw();
        return;
    }
    if (detail >= 0 && (detail >= (int)i || strcmp(items[detail].id, staged[detail].id))) leave_detail();
    memcpy(items, staged, i * sizeof *items);
    count = i; state = m->c; listed = 1;
    follow_job();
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
    if (job.at == JOB_WAITS || job.at == JOB_RUNS) {
        job.ms += ms;
        if (job_bar) {
            int x = job_place();
            if (x - job_x > 5 || job_x - x > 5) lv_obj_set_x(job_bar, (lv_coord_t)(job_x = x));
        }
    }
    if (since >= (job.at == JOB_WAITS || job.at == JOB_RUNS ? 500u : 2000u)) { since = 0; cf_manager_send(REFRESH, ""); }
}

static const CfwApp app = {
    .abi = CFW_APP_ABI, .struct_size = sizeof(CfwApp), .flags = CFW_APP_OWN_UI,
    .contract = CICFW_UI_CONTRACT, .open = open_screen, .visible = visible, .key = key, .tick = tick,
};
const CfwApp *cf_manager_query(void) { return &app; }
