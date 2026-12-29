/* The languages of CFW. The user's choice wins; on
 * Auto CFW follows the CIC, and uses English when the CIC is in any other language.
 * Shared by the BMW menus (runtime.so) and the full-screen manager (cicfw-app). */
#ifndef CF_RUNTIME_LANG_H
#define CF_RUNTIME_LANG_H

/* Same order as in Live Monitor. */
enum { CF_LANG_AUTO, CF_LANG_EN, CF_LANG_ES, CF_LANG_DE, CF_LANG_FR, CF_LANG_IT, CF_LANG_NL, CF_LANG_PT, CF_LANG_PL, CF_LANG_RU,
       CF_LANGS };

/* Texts of the BMW lists, UTF-8. Polish without its own letters, which the BMW font may not have on every CIC. */
enum {
    CF_T_BACK, CF_T_OPEN, CF_T_UPDATE_TO, CF_T_REMOVE, CF_T_WORKING, CF_T_RESTART_NOW, CF_T_MANAGE_ALL,
    CF_T_RESTART_CIC, CF_T_LOG_ON, CF_T_LOG_OFF, CF_T_NOT_INSTALLED, CF_T_NEEDS_FW, CF_T_SEE_SETTINGS,
    CF_T_MANAGE, CF_T_LANGUAGE, CF_T_APP_FAILED, CF_T_APP_NOT_OPENED, CF_T_APP_OPEN, CF_TEXTS
};

#define CF_AUTO_BLOCKED_TEXT "Autoarranque desactivado tras fallos: actualiza o reinstala la app"

/* The language to use, never AUTO. cic: mmi.language of the CIC, 0 = not known yet. */
unsigned cf_lang_for(unsigned choice, unsigned cic);
/* The same for texts that the CIC draws with its own font (its lists and notices): Russian only on a CIC that is itself
 * in Russian, because another one may not have the letters. Else English. */
unsigned cf_lang_bmw(unsigned lang, unsigned cic);
const char *cf_text(unsigned lang, unsigned id);
/* Auto, English, Español... ascii: without accents, for the manager and the log. */
const char *cf_lang_name(unsigned choice, int ascii);
/* Shortens s if its last UTF-8 letter was cut in two. */
void cf_utf8_trim(char *s);
/* A status message written in Spanish, its beginning replaced by the one of the language. */
void cf_lang_status(char *label, unsigned cap, unsigned lang);

#endif
