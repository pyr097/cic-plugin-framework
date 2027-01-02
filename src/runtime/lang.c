#include "runtime/lang.h"
#include "runtime/menu.h"

#include <string.h>

/* The order of CF_LANG_* from CF_LANG_EN. */
#define COUNT (CF_LANGS - 1)
#define CIC_RUSSIAN 17u

unsigned cf_lang_for(unsigned choice, unsigned cic)
{
    if (choice > CF_LANG_AUTO && choice < CF_LANGS)
        return choice;
    switch (cic) { /* coding values of BMW */
    case 1: return CF_LANG_DE;
    case 4: case 16: return CF_LANG_ES;
    case 5: return CF_LANG_IT;
    case 6: case 15: return CF_LANG_FR;
    case 7: case 8: return CF_LANG_NL; /* Flemish, Dutch */
    case 14: return CF_LANG_PT;
    case CIC_RUSSIAN: return CF_LANG_RU;
    case 18: return CF_LANG_PL;
    default: return CF_LANG_EN;
    }
}

unsigned cf_lang_bmw(unsigned lang, unsigned cic)
{
    return lang == CF_LANG_RU && cic != CIC_RUSSIAN ? CF_LANG_EN : lang;
}

static const char *const texts[CF_TEXTS][COUNT] = {
    {"\xc2\xab Back", CF_BACK_TEXT, "\xc2\xab Zur\xc3\xbc" "ck", "\xc2\xab Retour", "\xc2\xab Indietro",
     "« Terug", "« Voltar", "« Wstecz", "« Назад"},
    {"Open ", "Abrir ", "\xc3\x96" "ffnen: ", "Ouvrir ", "Apri ",
     "Openen: ", "Abrir ", "Otworz: ", "Открыть: "},
    {"Update to ", "Actualizar a ", "Aktualisieren auf ", "Mettre \xc3\xa0 jour vers ", "Aggiorna a ",
     "Bijwerken naar ", "Atualizar para ", "Aktualizuj do ", "Обновить до "},
    {"Remove ", "Borrar ", "Entfernen: ", "Supprimer ", "Rimuovi ",
     "Verwijderen: ", "Remover ", "Usun: ", "Удалить: "},
    {"Working...", "Operaci\xc3\xb3n en curso...", "Vorgang l\xc3\xa4uft...", "Op\xc3\xa9ration en cours...",
     "Operazione in corso...",
     "Bezig...", "Operação em curso...", "Praca...", "Выполняется..."},
    {"Restart now", "Reiniciar ahora", "Jetzt neu starten", "Red\xc3\xa9marrer maintenant", "Riavvia ora",
     "Nu herstarten", "Reiniciar agora", "Uruchom ponownie teraz", "Перезапустить сейчас"},
    {"Install and manage apps", "Instalar y gestionar apps", "Apps installieren und verwalten",
     "Installer et g\xc3\xa9rer les apps", "Installa e gestisci app",
     "Apps installeren en beheren", "Instalar e gerir apps", "Instaluj i zarzadzaj aplikacjami", "Установка приложений"},
    {"Restart CIC (apply changes)", CF_RESTART_TEXT, "CIC neu starten (\xc3\x84nderungen anwenden)",
     "Red\xc3\xa9marrer le CIC (appliquer)", "Riavvia CIC (applica modifiche)",
     "CIC herstarten (toepassen)", "Reiniciar CIC (aplicar alterações)", "Uruchom ponownie CIC (zastosuj)", "Перезапуск CIC (применить)"},
    {"Logging: On", "Registros: activados", "Protokoll: an", "Journal : activ\xc3\xa9", "Registro: attivo",
     "Logboek: aan", "Registos: ligados", "Zapis logow: wl.", "Журнал: вкл."},
    {"Logging: Off", "Registros: desactivados", "Protokoll: aus", "Journal : d\xc3\xa9sactiv\xc3\xa9", "Registro: spento",
     "Logboek: uit", "Registos: desligados", "Zapis logow: wyl.", "Журнал: выкл."},
    {"Not installed. See Settings > CIC Plugins", "No instalada. Ver Ajustes > CIC Plugins", "Nicht installiert. Siehe CIC Plugins",
     "Non install\xc3\xa9" "e. Voir CIC Plugins", "Non installata. Vedi CIC Plugins",
     "Niet geïnstalleerd. Zie CIC Plugins", "Não instalada. Ver CIC Plugins", "Niezainstalowana. Zobacz CIC Plugins", "Не установлено. См. CIC Plugins"},
    {" (requires CFW ", " (requiere CFW ", " (ben\xc3\xb6tigt CFW ", " (n\xc3\xa9" "cessite CFW ", " (richiede CFW ",
     " (vereist CFW ", " (requer CFW ", " (wymaga CFW ", " (нужен CFW "},
    {"See Settings > CIC Plugins", "Ver Ajustes > CIC Plugins", "Siehe Einstellungen > CIC Plugins", "Voir R\xc3\xa9glages > CIC Plugins",
     "Vedi Impostazioni > CIC Plugins",
     "Zie Instellingen > CIC Plugins", "Ver Definições > CIC Plugins", "Zobacz Ustawienia > CIC Plugins", "См. Настройки > CIC Plugins"},
    {"Manage apps", "Gestionar apps", "Apps verwalten", "G\xc3\xa9rer les apps", "Gestisci app",
     "Apps beheren", "Gerir apps", "Zarzadzaj aplikacjami", "Приложения"},
    {"Language: ", "Idioma: ", "Sprache: ", "Langue : ", "Lingua: ",
     "Taal: ", "Idioma: ", "Jezyk: ", "Язык: "},
    {"%s failed: press to open", "%s ha fallado: pulsa para abrir", "%s: Fehler. Dr\xc3\xbc" "cken zum \xc3\x96" "ffnen",
     "%s a \xc3\xa9" "chou\xc3\xa9 : appuyer pour ouvrir", "%s: errore. Premi per aprire",
     "%s: fout. Druk om te openen", "%s falhou: prima para abrir", "%s: blad. Nacisnij, aby otworzyc", "%s: ошибка. Нажмите"},
    {"Could not open %s", "No se pudo abrir %s", "%s konnte nicht ge\xc3\xb6" "ffnet werden", "Impossible d'ouvrir %s",
     "Impossibile aprire %s",
     "Kan %s niet openen", "Não foi possível abrir %s", "Nie mozna otworzyc %s", "Не открылось: %s"},
    {"Open %s", "Abrir %s", "%s \xc3\xb6" "ffnen", "Ouvrir %s", "Apri %s",
     "%s openen", "Abrir %s", "Otworz %s", "Открыть %s"}
};

const char *cf_text(unsigned lang, unsigned id)
{
    if (lang <= CF_LANG_AUTO || lang >= CF_LANGS)
        lang = CF_LANG_EN;
    return id < CF_TEXTS ? texts[id][lang - CF_LANG_EN] : "";
}

const char *cf_lang_name(unsigned choice, int ascii)
{
    static const char *const names[2][CF_LANGS] = {
        {"Auto", "English", "Espa\xc3\xb1ol", "Deutsch", "Fran\xc3\xa7" "ais", "Italiano", "Nederlands", "Português", "Polski", "Russian"},
        {"Auto", "English", "Espanol", "Deutsch", "Francais", "Italiano", "Nederlands", "Portugues", "Polski", "Russian"}};
    return names[ascii != 0][choice < CF_LANGS ? choice : 0];
}

void cf_utf8_trim(char *s)
{
    size_t n = strlen(s), i = n;
    while (i && ((unsigned char)s[i - 1] & 0xc0) == 0x80) --i;
    if (i && (unsigned char)s[i - 1] >= 0xc0) {
        unsigned char c = (unsigned char)s[i - 1];
        if (n - i + 1 < (c >= 0xf0 ? 4u : c >= 0xe0 ? 3u : 2u)) s[i - 1] = 0;
    }
}

void cf_lang_status(char *label, unsigned cap, unsigned lang)
{
    static const char *const start[][COUNT] = {
        {"No app USB detected", "Sin USB de aplicaciones", "Kein USB mit Apps erkannt", "Aucune cl\xc3\xa9 USB d'apps",
         "Nessuna USB con app",
         "Geen USB met apps gevonden", "Sem USB de apps", "Brak USB z aplikacjami", "USB с приложениями не найден"},
        {"App USB detected", "USB de aplicaciones detectado", "USB mit Apps erkannt", "Cl\xc3\xa9 USB d'apps d\xc3\xa9tect\xc3\xa9" "e",
         "USB con app rilevata",
         "USB met apps gevonden", "USB de apps detetado", "Wykryto USB z aplikacjami", "Найден USB с приложениями"},
        {"App disabled: ", "app desactivada: ", "App deaktiviert: ", "App d\xc3\xa9sactiv\xc3\xa9" "e : ", "App disattivata: ",
         "App uitgeschakeld: ", "App desativada: ", "Aplikacja wylaczona: ", "Приложение отключено: "},
        {"Restart required: ", "reinicio pendiente: ", "Neustart n\xc3\xb6tig: ", "Red\xc3\xa9marrage requis : ", "Riavvio necessario: ",
         "Herstart nodig: ", "Reinício necessário: ", "Wymagany restart: ", "Нужен перезапуск: "},
        {"App update required: ", "requiere actualizar la app: ", "App-Update n\xc3\xb6tig: ", "Mise \xc3\xa0 jour de l'app requise : ",
         "Aggiornare l'app: ",
         "App bijwerken: ", "Atualize a app: ", "Zaktualizuj aplikacje: ", "Обновите приложение: "},
        {"Could not load: ", "no se pudo cargar: ", "Laden fehlgeschlagen: ", "Chargement impossible : ", "Caricamento non riuscito: ",
         "Laden mislukt: ", "Não foi possível carregar: ", "Nie wczytano: ", "Не загружено: "},
        {"Already running: ", "ya en marcha: ", "L\xc3\xa4uft bereits: ", "D\xc3\xa9j\xc3\xa0 lanc\xc3\xa9" "e : ", "Gi\xc3\xa0 in esecuzione: ",
         "Al actief: ", "Já em execução: ", "Juz dziala: ", "Уже работает: "},
        {"Could not start pkg.sh", "no se pudo lanzar pkg.sh", "pkg.sh startet nicht", "pkg.sh ne d\xc3\xa9marre pas", "pkg.sh non si avvia",
         "pkg.sh start niet", "pkg.sh não arranca", "pkg.sh nie startuje", "pkg.sh не запускается"},
        {"Could not launch: ", "no se pudo lanzar: ", "Start fehlgeschlagen: ", "Lancement impossible : ", "Avvio non riuscito: ",
         "Starten mislukt: ", "Não foi possível iniciar: ", "Nie uruchomiono: ", "Не запущено: "},
        {"Launch requested: ", "Lanzamiento solicitado: ", "Start angefordert: ", "Lancement demand\xc3\xa9 : ", "Avvio richiesto: ",
         "Start aangevraagd: ", "Arranque pedido: ", "Zadano uruchomienia: ", "Запуск запрошен: "},
        {"CFW update required: ", "requiere actualizar CFW: ", "CFW-Update n\xc3\xb6tig: ", "Mise \xc3\xa0 jour de CFW requise : ",
         "Aggiornare CFW: ",
         "CFW bijwerken: ", "Atualize o CFW: ", "Zaktualizuj CFW: ", "Обновите CFW: "},
        {"Previous operation interrupted. Try again.", "Operaci\xc3\xb3n anterior interrumpida: vuelve a intentarlo",
         "Vorgang unterbrochen. Erneut versuchen.", "Op\xc3\xa9ration interrompue. R\xc3\xa9" "essayez.", "Operazione interrotta. Riprovare.",
         "Vorige actie onderbroken. Probeer opnieuw.", "Operação interrompida. Tente de novo.", "Operacja przerwana. Sprobuj ponownie.", "Операция прервана. Повторите."},
        {"Incomplete CFW installation. Reinsert USB.", "Instalaci\xc3\xb3n de CFW incompleta: vuelve a insertar el USB",
         "CFW unvollst\xc3\xa4ndig. USB neu einstecken.", "CFW incomplet. R\xc3\xa9ins\xc3\xa9rez la cl\xc3\xa9 USB.",
         "CFW incompleto. Reinserire la USB.",
         "CFW onvolledig. Plaats de USB opnieuw.", "CFW incompleto. Volte a inserir o USB.", "CFW niekompletny. Wloz USB ponownie.", "CFW неполный. Вставьте USB снова."},
        {"Autostart disabled after failures. Update or reinstall the app.", CF_AUTO_BLOCKED_TEXT,
         "Autostart nach Fehlern aus. App aktualisieren oder neu installieren.",
         "D\xc3\xa9marrage auto coup\xc3\xa9 apr\xc3\xa8s \xc3\xa9" "checs. R\xc3\xa9installez l'app.",
         "Avvio automatico disattivato dopo errori. Reinstallare l'app.",
         "Autostart uit na fouten. Installeer de app opnieuw.", "Arranque automático desativado após erros. Reinstale a app.", "Autostart wylaczony po bledach. Zainstaluj aplikacje ponownie.", "Автозапуск отключён из-за ошибок. Переустановите приложение."},
        {"Could not confirm ", "Error: no se pudo confirmar ", "Nicht best\xc3\xa4tigt: ", "Non confirm\xc3\xa9 : ", "Non confermato: ",
         "Niet bevestigd: ", "Não confirmado: ", "Niepotwierdzone: ", "Не подтверждено: "},
        {"Installed: ", "Instalaci\xc3\xb3n completada: ", "Installiert: ", "Install\xc3\xa9 : ", "Installata: ",
         "Geïnstalleerd: ", "Instalada: ", "Zainstalowano: ", "Установлено: "},
        {"Removed: ", "Desinstalaci\xc3\xb3n completada: ", "Entfernt: ", "Supprim\xc3\xa9 : ", "Rimossa: ",
         "Verwijderd: ", "Removida: ", "Usunieto: ", "Удалено: "},
        {"Could not save the setting", "No se pudo guardar el ajuste", "Einstellung nicht gespeichert",
         "R\xc3\xa9glage non enregistr\xc3\xa9", "Impostazione non salvata",
         "Instelling niet bewaard", "Definição não guardada", "Nie zapisano ustawienia", "Настройка не сохранена"}
    };
    unsigned i, column = lang > CF_LANG_AUTO && lang < CF_LANGS ? lang - CF_LANG_EN : 0;
    if (column == CF_LANG_ES - CF_LANG_EN || !cap)
        return;
    for (i = 0; i < sizeof start / sizeof start[0]; ++i) {
        const char *from = start[i][CF_LANG_ES - CF_LANG_EN], *to = start[i][column];
        unsigned n = (unsigned)strlen(from), len = (unsigned)strlen(to), tail;
        if (strncmp(label, from, n))
            continue;
        if (len >= cap)
            len = cap - 1;
        tail = (unsigned)strlen(label + n);
        if (tail >= cap - len)
            tail = cap - len - 1;
        memmove(label + len, label + n, tail);
        memcpy(label, to, len);
        label[len + tail] = 0;
        cf_utf8_trim(label);
        return;
    }
}
