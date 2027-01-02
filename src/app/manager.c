/* Built-in full screen of CFW, linked into cicfw-app: the boxes that open the apps, the plugins and the settings.
 * The runtime does the work. Same look as the plugins: colours, boxes, lists and buttons. */
#include "cicfw/app.h"
#include "app/wire.h"
#include "runtime/lang.h"
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>

int cf_manager_send(unsigned cmd, const char *id);

LV_FONT_DECLARE(cf_font_16)
/* The fonts of LVGL, and the letters they lack (letters.c). */
LV_FONT_DECLARE(cf_text_20)
LV_FONT_DECLARE(cf_text_28)
LV_FONT_DECLARE(cf_icons) /* icons.c */
#undef lv_font_montserrat_20
#define lv_font_montserrat_20 cf_text_20
#undef lv_font_montserrat_28
#define lv_font_montserrat_28 cf_text_28

#define BG 0x071119
#define PANEL 0x0e2233
#define EDGE 0x1d4a66
#define TOP_EDGE 0xa5423a
#define SELECT 0x14384f
#define FOCUS 0x5fc8f5
#define HOT 0xff5a3c
#define CAPTION 0x5fc8f5
#define TEXT 0xeafaff
#define MUTED 0xa9cbdc
#define DANGER 0xff8a70
#define DANGER_BG 0x3a1210
#define DANGER_ON 0x6e2018

#define VERSION "0.12.7 Release 6" /* the first part: CF_VERSION_TEXT in runtime.c */
#ifndef CF_MANAGER_DISK
#define CF_MANAGER_DISK "/mnt/hbdebug"
#endif
/* Commands of the runtime (CF_CMD_* in runtime/menu.h). */
enum { REFRESH = 0, OPEN = 1, INSTALL = 2, REMOVE = 3, RESTART = 4, LOGGING = 6, LANGUAGE = 7, COPY_LOGS = 8, AUTOSTART = 9, ENABLE = 10, MENUS = 11 };
enum { BUSY = 1, PENDING = 2, LOGS = 4, COPIED = 8, NOT_COPIED = 16, IS_OPENING = 32, NOT_OPENED = 64, NO_MENUS = 128, USB_THERE = 1 << 16 }; /* bits of the state */
enum { NEEDS_FW = 2, DISABLED = 4, AUTO_ON = 8, AUTO_CAN = 16, RUNNING = 32, CRASHED = 64 }; /* of an app */
enum { OPEN_BUTTON, INSTALL_BUTTON, ENABLE_BUTTON, AUTO_BUTTON, REMOVE_BUTTON, BUTTONS };
enum { S_LANGUAGE, S_MENUS, S_LOGGING, S_LOGS, S_RESTART, S_ABOUT, S_ROWS };
enum { HOME, PLUGINS, SETTINGS };

/* The first five without accents, which the fonts of LVGL do not have; the rest is in letters.c. */
enum {
    T_PERFORMANCE, T_DIAGNOSTICS, T_SERVICE, T_PLUGINS, T_SETTINGS, T_BMW_MENU,
    T_TURN, T_PRESS_OPEN, T_PRESS_SELECT, T_PRESS_CHANGE, T_BACK_TO,
    T_OPEN, T_INSTALL, T_UPDATE, T_REMOVE, T_AGAIN, T_VERSION, T_ON_USB, T_NEEDS_FW, T_NEW_ON_USB, T_UPDATE_READY, T_USB_THERE,
    T_NONE, T_LOGGING, T_ON, T_OFF, T_LANGUAGE, T_MENUS, T_RESTART, T_RESTART_APPLY, T_RESTART_AGAIN,
    T_COPY_LOGS, T_COPIED, T_NOT_COPIED, T_ABOUT, T_TURN_ON, T_TURN_OFF, T_AUTOSTART, T_DISABLED, T_YES, T_NO,
    T_STATUS, T_IS_RUNNING, T_NOT_RUNNING, T_HAS_CRASHED, T_FREE, T_APPS_COUNT, T_APPS_RUNNING, T_APPS_CRASHED, T_NOBODY,
    T_INSTALLING, T_UPDATING, T_REMOVING, T_COPYING, T_OPENING, T_WAIT, T_KEEP_USB, T_WAS_INSTALLED, T_WAS_REMOVED, T_FAILED,
    T_HOW_LANGUAGE, T_HOW_MENUS, T_HOW_LOGGING, T_HOW_LOGS, T_HOW_RESTART,
    TEXTS
};
static const char *const texts[TEXTS][CF_LANGS - 1] = {
    {"Performance", "Prestaciones", "Leistung", "Performances", "Prestazioni",
     "Prestaties", "Desempenho", "Osiągi", "Показатели"},
    {"Diagnostics", "Diagnosis", "Diagnose", "Diagnostic", "Diagnosi",
     "Diagnose", "Diagnóstico", "Diagnostyka", "Диагностика"},
    {"Service", "Mantenimiento", "Service", "Entretien", "Manutenzione",
     "Service", "Manutenção", "Serwis", "Сервис"},
    {"Plugins", "Plugins", "Plugins", "Plugins", "Plugin",
     "Plugins", "Plugins", "Wtyczki", "Плагины"},
    {"Settings", "Ajustes", "Einstellungen", "Reglages", "Impostazioni",
     "Instellingen", "Definições", "Ustawienia", "Настройки"},
    {"BMW menu", "menu BMW", "BMW Menue", "menu BMW", "menu BMW",
     "BMW-menu", "menu BMW", "menu BMW", "меню BMW"},
    {"Turn: choose", "Girar: elegir", "Drehen: waehlen", "Tourner : choisir", "Gira: scegli",
     "Draaien: kiezen", "Rodar: escolher", "Obróć: wybierz", "Поворот: выбор"},
    {"Press: open", "Pulsar: abrir", "Druecken: oeffnen", "Appuyer : ouvrir", "Premi: apri",
     "Drukken: openen", "Premir: abrir", "Naciśnij: otwórz", "Нажать: открыть"},
    {"Press: select", "Pulsar: elegir", "Druecken: auswaehlen", "Appuyer : valider", "Premi: conferma",
     "Drukken: kiezen", "Premir: confirmar", "Naciśnij: zatwierdź", "Нажать: выбрать"},
    {"Press: change", "Pulsar: cambiar", "Druecken: aendern", "Appuyer : changer", "Premi: cambia",
     "Drukken: wijzigen", "Premir: alterar", "Naciśnij: zmień", "Нажать: изменить"},
    {"Back:", "Volver:", "Zurueck:", "Retour :", "Indietro:",
     "Terug:", "Voltar:", "Wstecz:", "Назад:"},
    {"Open", "Abrir", "Oeffnen", "Ouvrir", "Apri",
     "Openen", "Abrir", "Otwórz", "Открыть"},
    {"Install", "Instalar", "Installieren", "Installer", "Installa",
     "Installeren", "Instalar", "Zainstaluj", "Установить"},
    {"Update", "Actualizar", "Aktualisieren", "Mettre a jour", "Aggiorna",
     "Bijwerken", "Atualizar", "Aktualizuj", "Обновить"},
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
    {"on the USB stick", "en el USB", "auf dem USB-Stick", "sur la cle USB", "sulla chiavetta USB",
     "op de USB-stick", "na pen USB", "na pamięci USB", "на USB"},
    {"update ready", "hay una nueva", "Update bereit", "mise a jour prete", "da aggiornare",
     "update klaar", "atualização pronta", "jest aktualizacja", "есть обновление"},
    {"USB stick connected", "USB conectado", "USB-Stick verbunden", "Cle USB connectee", "Chiavetta USB collegata",
     "USB-stick aangesloten", "Pen USB ligada", "Pamięć USB podłączona", "USB подключён"},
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
    {"Plugins in the BMW menus", "Plugins en los menus BMW", "Plugins in den BMW Menues", "Plugins dans les menus BMW", "Plugin nei menu BMW",
     "Plugins in de BMW-menu's", "Plugins nos menus BMW", "Wtyczki w menu BMW", "Плагины в меню BMW"},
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
    {"About CFW", "Acerca de CFW", "Ueber CFW", "A propos de CFW", "Informazioni su CFW",
     "Over CFW", "Sobre o CFW", "O programie CFW", "О программе CFW"},
    {"Turn on", "Activar", "Einschalten", "Activer", "Attiva",
     "Inschakelen", "Ativar", "Włącz", "Включить"},
    {"Turn off", "Desactivar", "Ausschalten", "Desactiver", "Disattiva",
     "Uitschakelen", "Desativar", "Wyłącz", "Отключить"},
    {"Autostart", "Autoarranque", "Autostart", "Demarr. auto", "Avvio auto",
     "Autostart", "Arranque auto", "Autostart", "Автозапуск"},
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
    {"Opening", "Abriendo", "Wird geoeffnet", "Ouverture", "Apertura in corso",
     "Wordt geopend", "A abrir", "Otwieranie", "Открывается"},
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
     "Niet gelukt. Probeer het opnieuw.", "Não funcionou. Tente outra vez.", "Nie udało się. Spróbuj ponownie.", "Не удалось. Попробуйте ещё раз."},
    {"The language of CFW. Auto follows the CIC.", "El idioma de CFW. Auto sigue al CIC.", "Die Sprache von CFW. Auto folgt dem CIC.", "La langue de CFW. Auto suit le CIC.", "La lingua di CFW. Auto segue il CIC.",
     "De taal van CFW. Auto volgt de CIC.", "O idioma do CFW. Auto segue o CIC.", "Język CFW. Auto: taki jak w CIC.", "Язык CFW. Auto: как в CIC."},
    {"Off: the plugins are only here in CFW, and their own entries in the BMW menus go away.", "No: los plugins solo estan aqui, en CFW, y sus entradas en los menus BMW desaparecen.", "Aus: Die Plugins sind nur hier in CFW, ihre Eintraege in den BMW Menues verschwinden.", "Non : les plugins sont seulement ici, dans CFW, et leurs entrees dans les menus BMW disparaissent.", "No: i plugin sono solo qui in CFW e le loro voci nei menu BMW spariscono.",
     "Uit: de plugins staan alleen hier in CFW, hun regels in de BMW-menu's verdwijnen.", "Não: os plugins ficam só aqui no CFW e as suas entradas nos menus BMW desaparecem.", "Nie: wtyczki są tylko tutaj, w CFW, a ich pozycje w menu BMW znikają.", "Выкл.: плагины только здесь, в CFW, а их пункты в меню BMW исчезают."},
    {"Writes log files, to find the cause of a problem. Leave it off otherwise.", "Guarda registros para encontrar la causa de un problema. Si no, dejalo desactivado.", "Schreibt Protokolle, um einen Fehler zu finden. Sonst aus lassen.", "Ecrit des journaux pour trouver la cause d'un probleme. Sinon, laisser inactif.", "Scrive i registri per trovare la causa di un problema. Altrimenti lascialo spento.",
     "Schrijft logbestanden om een probleem te vinden. Laat het anders uit.", "Guarda registos para encontrar a causa de um problema. Caso contrário, deixe desligado.", "Zapisuje logi, aby znaleźć przyczynę problemu. Inaczej zostaw wyłączone.", "Пишет журналы, чтобы найти причину проблемы. Иначе оставьте выключенным."},
    {"To the folder CFW_LOGS of the USB stick.", "A la carpeta CFW_LOGS del USB.", "In den Ordner CFW_LOGS auf dem USB-Stick.", "Dans le dossier CFW_LOGS de la cle USB.", "Nella cartella CFW_LOGS della chiavetta USB.",
     "Naar de map CFW_LOGS op de USB-stick.", "Para a pasta CFW_LOGS da pen USB.", "Do folderu CFW_LOGS na pamięci USB.", "В папку CFW_LOGS на USB."},
    {"Starts the CIC again. Some updates need it. It takes about a minute.", "Arranca el CIC de nuevo. Algunas actualizaciones lo necesitan. Tarda un minuto.", "Startet das CIC neu. Manche Updates brauchen das. Es dauert etwa eine Minute.", "Redemarre le CIC. Certaines mises a jour en ont besoin. Cela dure environ une minute.", "Riavvia il CIC. Alcuni aggiornamenti lo richiedono. Dura circa un minuto.",
     "Start de CIC opnieuw. Sommige updates hebben dat nodig. Het duurt ongeveer een minuut.", "Reinicia o CIC. Algumas atualizações precisam disso. Demora cerca de um minuto.", "Uruchamia CIC ponownie. Niektóre aktualizacje tego wymagają. Trwa to około minuty.", "Перезапускает CIC. Это нужно после некоторых обновлений. Около минуты."}
};

/* The boxes of the first screen, as far as the app is there. Any other app opens from its page in Plugins. */
static const struct { const char *id, *name; int text, icon; } known[] = {
    {"n57-monitor", 0, T_PERFORMANCE, 0},
    {"n57-diagnostics", 0, T_DIAGNOSTICS, 1},
    {"n57-service", 0, T_SERVICE, 2},
    {"cic-xdrive", "xDrive", -1, 3},
    {0, 0, T_PLUGINS, 4},
    {0, 0, T_SETTINGS, 5}
};
#define KNOWN ((int)(sizeof known / sizeof known[0]))

#define MAX_ITEMS 48
typedef struct { unsigned kind, flags; char id[64], name[64], ver[32], upd[32]; } Item;
static Item items[MAX_ITEMS], staged[MAX_ITEMS];
static unsigned count, staged_n, state;
static int W, H, page, listed;
static int box, chosen, row[3], top[3], inside, button, armed; /* row, top: one for each page. inside: on the buttons of the panel */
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

static int wide(const char *text, const lv_font_t *font)
{
    lv_point_t size;
    lv_txt_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

/* The same in the middle of a height, smaller when it does not fit. */
static lv_obj_t *fit(lv_obj_t *p, const char *text, int x, int y, int w, int h, const lv_font_t *font, unsigned color, int align)
{
    if (font == &lv_font_montserrat_28 && wide(text, font) > w) font = &lv_font_montserrat_20;
    if (font == &lv_font_montserrat_20 && wide(text, font) > w) font = &cf_font_16;
    return label(p, text, x, y + (h - font->line_height) / 2, w, font, color, align);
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

/* A box, a row of a list or a button. */
static lv_obj_t *card(lv_obj_t *p, int x, int y, int w, int h, int on, unsigned fill, unsigned edge)
{
    lv_obj_t *o = bar(p, x, y, w, h, on ? SELECT : fill);
    lv_obj_set_style_radius(o, 4, 0);
    lv_obj_set_style_border_width(o, on ? 2 : 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(on ? FOCUS : edge), 0);
    return o;
}

/* With the red edge above. */
static lv_obj_t *panel(int x, int y, int w, int h, int on)
{
    lv_obj_t *o = card(lv_scr_act(), x, y, w, h, on, PANEL, EDGE);
    bar(lv_scr_act(), x + 2, y, w - 4, on ? 4 : 3, on ? HOT : TOP_EDGE);
    return o;
}

static const Item *app_of(const char *id)
{
    unsigned i;
    for (i = 0; i < count; ++i) if (items[i].kind == 1 && !strcmp(items[i].id, id)) return &items[i];
    return 0;
}

/* As its box says it. */
static const char *name_of(const Item *p)
{
    int i;
    for (i = 0; i < KNOWN; ++i)
        if (known[i].id && known[i].text >= 0 && !strcmp(known[i].id, p->id)) return t((unsigned)known[i].text);
    return p->name;
}

static int boxes(int *which)
{
    int i, n = 0;
    for (i = 0; i < KNOWN; ++i) {
        const Item *a = known[i].id ? app_of(known[i].id) : 0;
        if (!known[i].id || (a && !(a->flags & (DISABLED | NEEDS_FW)))) which[n++] = i;
    }
    return n;
}

/* Five: two wide ones above three. Two or four: two in a row. Otherwise three. */
static void box_place(int i, int n, int *x, int *y, int *w, int *r)
{
    int two = n == 2 || n == 4, line = n == 5 ? i >= 2 : i / (two ? 2 : 3);
    int cols = n == 5 ? (line ? 3 : 2) : two ? 2 : 3, at = n == 5 && line ? i - 2 : i % cols;
    *w = (W - 48 - (cols - 1) * 16) / cols;
    *x = 24 + at * (*w + 16);
    *y = 54 + line * 196;
    *r = line;
}

#define BOX_H 182

static void foot(const char *press, const char *back)
{
    char text[200];
    snprintf(text, sizeof text, "%s      %s      %s %s", t(T_TURN), press, t(T_BACK_TO), back);
    label(lv_scr_act(), text, 24, 448, W - 48, &cf_font_16, MUTED, LV_TEXT_ALIGN_LEFT);
}

static void draw_home(void)
{
    int which[KNOWN], n = boxes(which), i, x, y, w, r;
    for (i = 0; i < n; ++i) {
        const char *name = known[which[i]].name ? known[which[i]].name : t((unsigned)known[which[i]].text);
        char icon[2] = {0, 0};
        lv_obj_t *o;
        box_place(i, n, &x, &y, &w, &r);
        o = panel(x, y, w, BOX_H, i == box);
        icon[0] = (char)('A' + known[which[i]].icon);
        label(o, icon, 24, 22, 90, &cf_icons, FOCUS, LV_TEXT_ALIGN_LEFT);
        icon[0] = (char)('a' + known[which[i]].icon);
        label(o, icon, 24, 22, 90, &cf_icons, HOT, LV_TEXT_ALIGN_LEFT);
        fit(o, name, 26, BOX_H - 62, w - 48, 38, &lv_font_montserrat_28, TEXT, LV_TEXT_ALIGN_LEFT);
    }
    foot(t(T_PRESS_OPEN), t(T_BMW_MENU));
}

/* ---- a list on the left, its panel on the right ---- */

static int list_w(void) { return W >= 1100 ? 536 : 330; }
static int panel_x(void) { return 24 + list_w() + 16; }
static int panel_w(void) { return W - 24 - panel_x(); }
#define ROW_H 46
#define ROW_STEP 54
#define ROWS_SHOWN 7

static void list_row(int i, const char *left, const char *right, unsigned color)
{
    int w = list_w(), on = i == row[page], r = *right ? wide(right, &cf_font_16) + 2 : 0;
    lv_obj_t *o;
    if (i < top[page] || i >= top[page] + ROWS_SHOWN) return;
    o = card(lv_scr_act(), 24, 54 + (i - top[page]) * ROW_STEP, w, ROW_H, on, PANEL, EDGE);
    if (r > w * 3 / 5) r = w * 3 / 5;
    fit(o, left, 16, 0, w - 44 - r, ROW_H - 2, &lv_font_montserrat_20, TEXT, LV_TEXT_ALIGN_LEFT);
    if (r) label(o, right, w - 18 - r, 13, r, &cf_font_16, color, LV_TEXT_ALIGN_RIGHT);
}

static void list_scroll(int n)
{
    if (row[page] >= n) row[page] = n ? n - 1 : 0;
    if (row[page] < top[page]) top[page] = row[page];
    if (row[page] >= top[page] + ROWS_SHOWN) top[page] = row[page] - ROWS_SHOWN + 1;
    if (n > ROWS_SHOWN) { /* where the list is */
        int track = ROWS_SHOWN * ROW_STEP - 8, thumb = track * ROWS_SHOWN / n;
        bar(lv_scr_act(), 10, 54 + (track - thumb) * top[page] / (n - ROWS_SHOWN), 4, thumb, FOCUS);
    } else top[page] = 0;
}

static lv_obj_t *side(const char *title)
{
    lv_obj_t *o = panel(panel_x(), 54, panel_w(), 376, 0);
    fit(o, title, 24, 16, panel_w() - 50, 36, &lv_font_montserrat_28, TEXT, LV_TEXT_ALIGN_LEFT);
    return o;
}

static void value(lv_obj_t *o, int y, const char *name, const char *text, unsigned color)
{
    int w = panel_w() - 50, r = wide(text, &lv_font_montserrat_20) + 2;
    if (r > w * 3 / 5) r = w * 3 / 5;
    fit(o, name, 24, y, *text ? w - r - 10 : w, 38, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_LEFT);
    if (*text) fit(o, text, 24 + w - r, y, r, 38, &lv_font_montserrat_20, color, LV_TEXT_ALIGN_RIGHT);
    bar(o, 24, y + 38, w, 1, EDGE);
}

/* The page of Plugins: the row of every item, the installed ones first. */
static int buttons(const Item *p, int *what)
{
    int n = 0;
    if (p->kind == 1 && !(p->flags & (DISABLED | NEEDS_FW))) what[n++] = OPEN_BUTTON;
    if (p->kind == 2 || p->upd[0]) what[n++] = INSTALL_BUTTON;
    if (p->kind == 2) return n;
    what[n++] = ENABLE_BUTTON;
    if ((p->flags & AUTO_CAN) && !(p->flags & DISABLED)) what[n++] = AUTO_BUTTON;
    what[n++] = REMOVE_BUTTON;
    return n;
}

static void draw_plugins(void)
{
    int what[BUTTONS], n, i, y = 62, w = (panel_w() - 50 - 10) / 2;
    const Item *p;
    lv_obj_t *o;
    list_scroll((int)count);
    for (i = 0; i < (int)count; ++i) {
        p = &items[i];
        list_row(i, name_of(p), p->kind == 2 ? t(T_NEW_ON_USB) : p->flags & DISABLED ? t(T_DISABLED) : p->upd[0] ? t(T_UPDATE_READY) : p->ver,
                 p->kind == 2 || p->upd[0] ? CAPTION : MUTED);
    }
    if (!count) {
        fit(lv_scr_act(), t(T_NONE), 42, 54, W - 84, 46, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_LEFT);
        return;
    }
    p = &items[row[PLUGINS]];
    o = side(name_of(p));
    if (p->kind == 1) {
        value(o, y, t(T_VERSION), p->ver, TEXT);
        if (p->upd[0]) value(o, y += 42, t(T_ON_USB), p->upd, CAPTION);
        value(o, y += 42, t(T_STATUS), t(p->flags & CRASHED ? T_HAS_CRASHED : p->flags & RUNNING ? T_IS_RUNNING : T_NOT_RUNNING),
              p->flags & CRASHED ? DANGER : TEXT);
    } else value(o, y, t(T_ON_USB), p->ver, TEXT);
    if (p->flags & NEEDS_FW) value(o, y += 42, t(T_NEEDS_FW), "", TEXT);
    n = buttons(p, what);
    if (button >= n) button = n - 1;
    y = 366 - ((n + 1) / 2) * 54;
    for (i = 0; i < n; ++i) {
        char text[96];
        int on = inside && i == button, red = what[i] == REMOVE_BUTTON;
        switch (what[i]) {
        case OPEN_BUTTON: snprintf(text, sizeof text, "%s", t(T_OPEN)); break;
        case INSTALL_BUTTON: snprintf(text, sizeof text, "%s", t(p->kind == 2 ? T_INSTALL : T_UPDATE)); break;
        case ENABLE_BUTTON: snprintf(text, sizeof text, "%s", t(p->flags & DISABLED ? T_TURN_ON : T_TURN_OFF)); break;
        case AUTO_BUTTON: snprintf(text, sizeof text, "%s: %s", t(T_AUTOSTART), t(p->flags & AUTO_ON ? T_YES : T_NO)); break;
        default: snprintf(text, sizeof text, "%s", t(armed ? T_AGAIN : T_REMOVE)); break;
        }
        {
            lv_obj_t *b = card(o, 24 + (i % 2) * (w + 10), y + (i / 2) * 54, w, 46, on, red ? DANGER_BG : PANEL, red ? TOP_EDGE : EDGE);
            if (on && red) lv_obj_set_style_bg_color(b, lv_color_hex(DANGER_ON), 0);
            fit(b, text, 4, 0, w - 12, 42, &lv_font_montserrat_20, red && !on ? DANGER : TEXT, LV_TEXT_ALIGN_CENTER);
        }
    }
}

static const char *language_name(unsigned choice)
{
    return choice == CF_LANG_PT ? "Português" : choice == CF_LANG_RU ? "Русский" : cf_lang_name(choice, 1);
}

static void about(lv_obj_t *o)
{
    char names[200], number[32];
    struct statvfs disk;
    unsigned i, installed = 0, running = 0;
    int y = 62;
    size_t n = 0;
    value(o, y, "CIC Plugin Framework", VERSION, TEXT);
    if (!statvfs(CF_MANAGER_DISK, &disk))
        snprintf(number, sizeof number, "%lu MB",
                 (unsigned long)((double)disk.f_bavail * (double)disk.f_frsize / 1048576.0));
    else snprintf(number, sizeof number, "--");
    value(o, y += 42, t(T_FREE), number, TEXT);
    names[0] = 0;
    for (i = 0; i < count; ++i) {
        const Item *p = &items[i];
        if (p->kind != 1) continue;
        ++installed;
        if (p->flags & RUNNING) ++running;
        if ((p->flags & CRASHED) && n < sizeof names - 2)
            n += (size_t)snprintf(names + n, sizeof names - n, "%s%s", n ? ", " : "", name_of(p));
    }
    snprintf(number, sizeof number, "%u", installed);
    value(o, y += 42, t(T_APPS_COUNT), number, TEXT);
    snprintf(number, sizeof number, "%u", running);
    value(o, y += 42, t(T_APPS_RUNNING), number, TEXT);
    value(o, y += 42, t(T_APPS_CRASHED), names[0] ? names : t(T_NOBODY), names[0] ? DANGER : TEXT);
}

static void draw_settings(void)
{
    static const int name[S_ROWS] = {T_LANGUAGE, T_MENUS, T_LOGGING, T_COPY_LOGS, T_RESTART, T_ABOUT};
    static const int how[S_ROWS] = {T_HOW_LANGUAGE, T_HOW_MENUS, T_HOW_LOGGING, T_HOW_LOGS, T_HOW_RESTART, -1};
    int i, at = row[SETTINGS];
    lv_obj_t *o;
    for (i = 0; i < S_ROWS; ++i)
        list_row(i, t((unsigned)name[i]), i == S_LANGUAGE ? language_name(state >> 12 & 15u) : i == S_MENUS ? t(state & NO_MENUS ? T_NO : T_YES) :
                 i == S_LOGGING ? t(state & LOGS ? T_ON : T_OFF) : i == S_RESTART && (state & PENDING) ? "!" : "", CAPTION);
    o = side(t((unsigned)name[at]));
    if (at == S_ABOUT) { about(o); return; }
    {
        lv_obj_t *l = label(o, t((unsigned)how[at]), 24, 66, panel_w() - 50, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_line_space(l, 6, 0);
    }
    if (at == S_RESTART && (armed || (state & PENDING))) {
        lv_obj_t *l = label(o, t(armed ? T_RESTART_AGAIN : T_RESTART_APPLY), 24, 300, panel_w() - 50, &lv_font_montserrat_20, armed ? DANGER : TEXT, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    }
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
               job.cmd == OPEN ? T_OPENING : job.cmd == COPY_LOGS ? T_COPYING : job.cmd == REMOVE ? T_REMOVING : job.update ? T_UPDATING : T_INSTALLING),
          22, 58, in, &lv_font_montserrat_20, job.at == JOB_FAILED ? DANGER : TEXT, LV_TEXT_ALIGN_CENTER);
    if (runs) {
        job_w = in - 80;
        lv_obj_t *track = bar(o, 62, 104, job_w, 12, SELECT);
        lv_obj_set_style_radius(track, 6, 0);
        job_bar = bar(track, job_x = job_place(), 0, job_w / 4, 12, HOT);
        lv_obj_set_style_radius(job_bar, 6, 0);
        label(o, t(T_WAIT), 22, 138, in, &lv_font_montserrat_20, TEXT, LV_TEXT_ALIGN_CENTER);
        if (job.cmd != REMOVE && job.cmd != OPEN) label(o, t(T_KEEP_USB), 22, 178, in, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_CENTER);
        return;
    }
    if (restart) label(o, t(T_RESTART_APPLY), 22, 102, in, &lv_font_montserrat_20, MUTED, LV_TEXT_ALIGN_CENTER);
    s = bar(o, (w - 180) / 2 - 2, 162, 180, 42, SELECT);
    lv_obj_set_style_radius(s, 4, 0);
    lv_obj_set_style_border_width(s, 1, 0);
    lv_obj_set_style_border_color(s, lv_color_hex(FOCUS), 0);
    label(s, "OK", 8, 9, 162, &lv_font_montserrat_20, TEXT, LV_TEXT_ALIGN_CENTER);
}

static void begin_job(unsigned cmd, const Item *p)
{
    memset(&job, 0, sizeof job);
    job.at = JOB_WAITS; job.cmd = cmd;
    if (p) {
        strcpy(job.id, p->id);
        snprintf(job.name, sizeof job.name, "%s", name_of(p));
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
    if (job.cmd == OPEN) { /* it comes over this screen; only its failure is told here */
        if (state & IS_OPENING) job.at = JOB_RUNS;
        else if ((state & NOT_OPENED) && (job.at == JOB_RUNS || job.ms >= 1000u)) { job.at = JOB_FAILED; return 1; }
        return 0;
    }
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
    static const int title[] = {-1, T_PLUGINS, T_SETTINGS};
    lv_obj_t *s = lv_scr_act();
    lv_obj_clean(s);
    job_bar = 0;
    lv_obj_set_style_bg_color(s, lv_color_hex(BG), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    if (!listed) return; /* the list comes at once, with the language */
    label(s, page == HOME ? "CFW" : t((unsigned)title[page]), 24, 14, W / 2, &lv_font_montserrat_20, TEXT, LV_TEXT_ALIGN_LEFT);
    if (page == PLUGINS && (state & USB_THERE)) label(s, t(T_USB_THERE), W / 2, 17, W / 2 - 24, &cf_font_16, MUTED, LV_TEXT_ALIGN_RIGHT);
    if (page == HOME) draw_home();
    else if (page == PLUGINS) { draw_plugins(); foot(t(T_PRESS_SELECT), inside ? t(T_PLUGINS) : "CFW"); }
    else { draw_settings(); foot(t(row[SETTINGS] == S_ABOUT ? T_PRESS_OPEN : row[SETTINGS] >= S_LOGS ? T_PRESS_SELECT : T_PRESS_CHANGE), "CFW"); }
    if (job.at) draw_job();
}

static void go(int to) { page = to; row[to] = top[to] = inside = button = armed = 0; }

static void push_button(const Item *p)
{
    int what[BUTTONS], n = buttons(p, what), on = button < n ? what[button] : BUTTONS;
    if (on == OPEN_BUTTON) begin_job(OPEN, p);
    else if (state & BUSY) return;
    else if (on == INSTALL_BUTTON) { begin_job(INSTALL, p); inside = 0; }
    else if (on == REMOVE_BUTTON) {
        if (!armed) { armed = 1; return; }
        armed = 0;
        begin_job(REMOVE, p);
        inside = 0;
    } else if (on == ENABLE_BUTTON) cf_manager_send(ENABLE, p->id);
    else if (on == AUTO_BUTTON) cf_manager_send(AUTOSTART, p->id);
}

static void push(void)
{
    if (page == HOME) {
        int which[KNOWN], n = boxes(which);
        const char *id = box < n ? known[which[box]].id : 0;
        if (box >= n) return;
        if (id) begin_job(OPEN, app_of(id));
        else go(which[box] == KNOWN - 2 ? PLUGINS : SETTINGS);
    } else if (page == PLUGINS) {
        if (!count) return;
        if (inside) push_button(&items[row[PLUGINS]]);
        else { inside = 1; button = 0; }
    } else switch (row[SETTINGS]) {
    case S_LANGUAGE: cf_manager_send(LANGUAGE, ""); break;
    case S_MENUS: if (!(state & BUSY)) cf_manager_send(MENUS, ""); break;
    case S_LOGGING: cf_manager_send(LOGGING, ""); break;
    case S_LOGS: if (!(state & BUSY)) begin_job(COPY_LOGS, 0); break;
    case S_RESTART:
        if (!armed) armed = 1;
        else { armed = 0; cf_manager_send(RESTART, ""); }
        break;
    default: break;
    }
}

/* The same box when others come or go before it. */
static void keep_box(void)
{
    int which[KNOWN], n = boxes(which), i;
    for (i = box = 0; i < n; ++i) if (which[i] <= chosen) box = i;
}

/* To the box above or below, the nearest one. */
static void box_up_down(int down)
{
    int which[KNOWN], n = boxes(which), i, x, y, w, r, mx, mr, best = -1, far = 1 << 20;
    box_place(box, n, &x, &y, &w, &mr);
    mx = x + w / 2;
    for (i = 0; i < n; ++i) {
        int d;
        box_place(i, n, &x, &y, &w, &r);
        d = x + w / 2 - mx;
        if (d < 0) d = -d;
        if (r == mr + (down ? 1 : -1) && d < far) { far = d; best = i; }
    }
    if (best >= 0) box = best;
    chosen = which[box];
}

static void move(int step)
{
    int which[KNOWN], what[BUTTONS], *at, n;
    if (page == HOME) { at = &box; n = boxes(which); }
    else if (page == PLUGINS && inside) { at = &button; n = buttons(&items[row[PLUGINS]], what); }
    else { at = &row[page]; n = page == PLUGINS ? (int)count : S_ROWS; }
    *at += step;
    if (*at >= n) *at = n - 1;
    if (*at < 0) *at = 0;
    if (page == HOME) chosen = which[box];
    armed = 0;
}

static int key(const CicFwKeyEventV1 *k)
{
    if (!k->pressed) return 1;
    if (job.at == JOB_DONE || job.at == JOB_FAILED) { /* OK */
        if (k->key == CICFW_KEY_PUSH || k->key == CICFW_KEY_BACK) { job.at = NO_JOB; draw(); }
        return 1;
    }
    if (job.at) { /* it goes on without this screen, and the window is there again on return */
        if (k->key == CICFW_KEY_BACK) cfw_hmi_fullscreen(0);
        return 1;
    }
    switch (k->key) {
    case CICFW_KEY_CW: move(k->steps ? (int)k->steps : 1); break;
    case CICFW_KEY_CCW: move(k->steps ? -(int)k->steps : -1); break;
    case CICFW_KEY_DOWN: if (page == HOME) box_up_down(1); else move(1); break;
    case CICFW_KEY_UP: if (page == HOME) box_up_down(0); else move(-1); break;
    case CICFW_KEY_RIGHT: if (page == HOME || inside) move(1); else if (page == PLUGINS && count) { inside = 1; button = 0; } break;
    case CICFW_KEY_LEFT: if (page == HOME || (inside && (button & 1))) move(-1); else if (inside) { inside = armed = 0; } break;
    case CICFW_KEY_PUSH: push(); break;
    case CICFW_KEY_BACK:
        if (inside) { inside = armed = 0; }
        else if (page != HOME) go(HOME);
        else { cfw_hmi_fullscreen(0); return 1; }
        break;
    default: return 1;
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
    /* Another app in the row with the buttons: back to the list. */
    if (inside && (row[PLUGINS] >= (int)i || strcmp(items[row[PLUGINS]].id, staged[row[PLUGINS]].id))) inside = armed = 0;
    memcpy(items, staged, i * sizeof *items);
    count = i; state = m->c; listed = 1;
    keep_box();
    follow_job();
    if (row[PLUGINS] >= (int)count) row[PLUGINS] = count ? (int)count - 1 : 0;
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
    if (job.cmd == OPEN) job.at = NO_JOB; /* it has come, or the user went away */
    if (on) cf_manager_send(REFRESH, "");
    if (W) draw();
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
