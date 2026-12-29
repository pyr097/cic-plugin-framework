#include "runtime/lang.h"
#include "runtime/menu.h"

#include <string.h>

/* English, Spanish, German, French, Italian: the order of CF_LANG_* from CF_LANG_EN. */
#define COUNT (CF_LANGS - 1)

unsigned cf_lang_for(unsigned choice, unsigned cic)
{
    if (choice > CF_LANG_AUTO && choice < CF_LANGS)
        return choice;
    switch (cic) { /* coding values of BMW */
    case 1: return CF_LANG_DE;
    case 4: case 16: return CF_LANG_ES;
    case 5: return CF_LANG_IT;
    case 6: case 15: return CF_LANG_FR;
    default: return CF_LANG_EN;
    }
}

static const char *const texts[CF_TEXTS][COUNT] = {
    {"\xc2\xab Back", CF_BACK_TEXT, "\xc2\xab Zur\xc3\xbc" "ck", "\xc2\xab Retour", "\xc2\xab Indietro"},
    {"Open ", "Abrir ", "\xc3\x96" "ffnen: ", "Ouvrir ", "Apri "},
    {"Update to ", "Actualizar a ", "Aktualisieren auf ", "Mettre \xc3\xa0 jour vers ", "Aggiorna a "},
    {"Remove ", "Borrar ", "Entfernen: ", "Supprimer ", "Rimuovi "},
    {"Working...", "Operaci\xc3\xb3n en curso...", "Vorgang l\xc3\xa4uft...", "Op\xc3\xa9ration en cours...",
     "Operazione in corso..."},
    {"Restart now", "Reiniciar ahora", "Jetzt neu starten", "Red\xc3\xa9marrer maintenant", "Riavvia ora"},
    {"Install and manage apps", "Instalar y gestionar apps", "Apps installieren und verwalten",
     "Installer et g\xc3\xa9rer les apps", "Installa e gestisci app"},
    {"Restart CIC (apply changes)", CF_RESTART_TEXT, "CIC neu starten (\xc3\x84nderungen anwenden)",
     "Red\xc3\xa9marrer le CIC (appliquer)", "Riavvia CIC (applica modifiche)"},
    {"Logging: On", "Registros: activados", "Protokoll: an", "Journal : activ\xc3\xa9", "Registro: attivo"},
    {"Logging: Off", "Registros: desactivados", "Protokoll: aus", "Journal : d\xc3\xa9sactiv\xc3\xa9", "Registro: spento"},
    {"Not installed. See Settings > CFW", "No instalada. Ver Ajustes CFW", "Nicht installiert. Siehe CFW",
     "Non install\xc3\xa9" "e. Voir CFW", "Non installata. Vedi CFW"},
    {" (requires CFW ", " (requiere CFW ", " (ben\xc3\xb6tigt CFW ", " (n\xc3\xa9" "cessite CFW ", " (richiede CFW "},
    {"See Settings > CFW", "Ver Ajustes CFW", "Siehe Einstellungen > CFW", "Voir R\xc3\xa9glages > CFW",
     "Vedi Impostazioni > CFW"},
    {"Manage apps", "Gestionar apps", "Apps verwalten", "G\xc3\xa9rer les apps", "Gestisci app"},
    {"Language: ", "Idioma: ", "Sprache: ", "Langue : ", "Lingua: "},
    {"%s failed: press to open", "%s ha fallado: pulsa para abrir", "%s: Fehler. Dr\xc3\xbc" "cken zum \xc3\x96" "ffnen",
     "%s a \xc3\xa9" "chou\xc3\xa9 : appuyer pour ouvrir", "%s: errore. Premi per aprire"},
    {"Could not open %s", "No se pudo abrir %s", "%s konnte nicht ge\xc3\xb6" "ffnet werden", "Impossible d'ouvrir %s",
     "Impossibile aprire %s"},
    {"Open %s", "Abrir %s", "%s \xc3\xb6" "ffnen", "Ouvrir %s", "Apri %s"}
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
        {"Auto", "English", "Espa\xc3\xb1ol", "Deutsch", "Fran\xc3\xa7" "ais", "Italiano"},
        {"Auto", "English", "Espanol", "Deutsch", "Francais", "Italiano"}};
    return names[ascii != 0][choice < CF_LANGS ? choice : 0];
}

void cf_lang_status(char *label, unsigned cap, unsigned lang)
{
    static const char *const start[][COUNT] = {
        {"No app USB detected", "Sin USB de aplicaciones", "Kein USB mit Apps erkannt", "Aucune cl\xc3\xa9 USB d'apps",
         "Nessuna USB con app"},
        {"App USB detected", "USB de aplicaciones detectado", "USB mit Apps erkannt", "Cl\xc3\xa9 USB d'apps d\xc3\xa9tect\xc3\xa9" "e",
         "USB con app rilevata"},
        {"App disabled: ", "app desactivada: ", "App deaktiviert: ", "App d\xc3\xa9sactiv\xc3\xa9" "e : ", "App disattivata: "},
        {"Restart required: ", "reinicio pendiente: ", "Neustart n\xc3\xb6tig: ", "Red\xc3\xa9marrage requis : ", "Riavvio necessario: "},
        {"App update required: ", "requiere actualizar la app: ", "App-Update n\xc3\xb6tig: ", "Mise \xc3\xa0 jour de l'app requise : ",
         "Aggiornare l'app: "},
        {"Could not load: ", "no se pudo cargar: ", "Laden fehlgeschlagen: ", "Chargement impossible : ", "Caricamento non riuscito: "},
        {"Already running: ", "ya en marcha: ", "L\xc3\xa4uft bereits: ", "D\xc3\xa9j\xc3\xa0 lanc\xc3\xa9" "e : ", "Gi\xc3\xa0 in esecuzione: "},
        {"Could not start pkg.sh", "no se pudo lanzar pkg.sh", "pkg.sh startet nicht", "pkg.sh ne d\xc3\xa9marre pas", "pkg.sh non si avvia"},
        {"Could not launch: ", "no se pudo lanzar: ", "Start fehlgeschlagen: ", "Lancement impossible : ", "Avvio non riuscito: "},
        {"Launch requested: ", "Lanzamiento solicitado: ", "Start angefordert: ", "Lancement demand\xc3\xa9 : ", "Avvio richiesto: "},
        {"CFW update required: ", "requiere actualizar CFW: ", "CFW-Update n\xc3\xb6tig: ", "Mise \xc3\xa0 jour de CFW requise : ",
         "Aggiornare CFW: "},
        {"Previous operation interrupted. Try again.", "Operaci\xc3\xb3n anterior interrumpida: vuelve a intentarlo",
         "Vorgang unterbrochen. Erneut versuchen.", "Op\xc3\xa9ration interrompue. R\xc3\xa9" "essayez.", "Operazione interrotta. Riprovare."},
        {"Incomplete CFW installation. Reinsert USB.", "Instalaci\xc3\xb3n de CFW incompleta: vuelve a insertar el USB",
         "CFW unvollst\xc3\xa4ndig. USB neu einstecken.", "CFW incomplet. R\xc3\xa9ins\xc3\xa9rez la cl\xc3\xa9 USB.",
         "CFW incompleto. Reinserire la USB."},
        {"Autostart disabled after failures. Update or reinstall the app.", CF_AUTO_BLOCKED_TEXT,
         "Autostart nach Fehlern aus. App aktualisieren oder neu installieren.",
         "D\xc3\xa9marrage auto coup\xc3\xa9 apr\xc3\xa8s \xc3\xa9" "checs. R\xc3\xa9installez l'app.",
         "Avvio automatico disattivato dopo errori. Reinstallare l'app."},
        {"Could not confirm ", "Error: no se pudo confirmar ", "Nicht best\xc3\xa4tigt: ", "Non confirm\xc3\xa9 : ", "Non confermato: "},
        {"Installed: ", "Instalaci\xc3\xb3n completada: ", "Installiert: ", "Install\xc3\xa9 : ", "Installata: "},
        {"Removed: ", "Desinstalaci\xc3\xb3n completada: ", "Entfernt: ", "Supprim\xc3\xa9 : ", "Rimossa: "},
        {"Could not save the setting", "No se pudo guardar el ajuste", "Einstellung nicht gespeichert",
         "R\xc3\xa9glage non enregistr\xc3\xa9", "Impostazione non salvata"}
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
        return;
    }
}
