/*
 * Runtime CFW v1 (docs/develop/plugins.md): catálogo de plugins en HDD, menú en la lista
 * nativa, lanzamiento de plugins exec e instalación/desinstalación desde USB
 * delegada a pkg.sh (proceso aparte: el hilo HMI nunca copia ni borra).
 * Se instala en /mnt/hbdebug/cicfw/runtime.so.
 */
#include "cicfw/runtime.h"
#include "cicfw/gfx.h"
#include "bootstrap/reserved.h"
#include "runtime/cic_hmi.h"
#include "runtime/modules.h"
#include "runtime/requests.h"
#include "runtime/log.h"
#include "runtime/language.h"
#include "runtime/lang.h"
#include "runtime/autoguard.h"
#include "runtime/camguard.h"
#include "runtime/focus.h"
#include "runtime/notice.h"
#include "app/supervisor.h"

#include <dlfcn.h>
#include <sys/sysmgr.h>

#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

int spawnl(int mode, const char *path, const char *arg0, ...);
#define CF_P_NOWAITO 3 /* QNX process.h: sin espera y sin zombie */

#ifndef CF_ROOT /* host tests */
#define CF_ROOT   "/mnt/hbdebug/cicfw"
#endif
#define CF_APPS   CF_ROOT "/apps"
#define CF_LANGUAGE CF_ROOT "/language"
#define CF_AUTO_DIR CF_ROOT "/auto" /* one file per app whose autostart the user set: 0 or 1 */
#define CF_MENUS_OFF CF_ROOT "/menus.off" /* no entries of the apps in the BMW menus */
#define CF_OFF_DIR  CF_ROOT "/off"  /* one empty file per disabled app */
#define CF_APP_HOST CF_ROOT "/cicfw-app"
#define CF_PKG    CF_ROOT "/pkg.sh"
#define CF_STATUS CF_ROOT "/pkg.status"
#define CF_LOCK   CF_ROOT "/pkg.lock"
#define CF_AUTO_FAIL CF_ROOT "/autostart.fail" /* arranques con autostart sin llegar a estable */
#define CF_AUTO_MAX       2u      /* tantos seguidos -> autostart desactivado */
#define CF_AUTO_STABLE_MS 120000u /* 2 min sin reinicio = arranque estable */
#define CF_FRAMEWORK_ABI 7u /* 4: shared plugin logging and child capture; 5: type=app; 6: shared diagnosis for native apps;
                              * 7: type=app identifies every ECU and follows its BMW page */
#define CF_VERSION_TEXT "CFW 0.12.7"

static const char *const kUsbRoots[] = { "/fs/usb0/plugins", "/fs/usb1/plugins" };
/* Archivo vacío en la raíz del USB: no arrancar módulos native al encender. */
static const char *const kNoAuto[] = { "/fs/usb0/cicfw-noautostart", "/fs/usb1/cicfw-noautostart" };
static int g_auto_blocked;

static CfEntry g_inst[CF_MAX_ENTRIES];
static CfEntry g_usb[CF_MAX_ENTRIES];
static char g_usb_root[CF_PATH_MAX];
static CfMenu g_menu;
static unsigned language;
#ifdef CF_ROUTES
#include "bootstrap/routes.h"
void cf_hmi_bind(void *);
static CfRoute *active_route;
static unsigned route_count;
/* Pre-0.8.6 bootstrap still in flash (e.g. installer stopped after the HDD step):
 * its context is not a CfRoute. Use a plain list without reading it. */
static CfRoute legacy_route = {CF_ROUTE_MAGIC, 0, "", 0};
static CfRoute *route_of(void *context)
{
    CfRoute *r = (CfRoute *)context;
    return r && r->magic == CF_ROUTE_MAGIC ? r : &legacy_route;
}

/* Installer slots (R00..R15) name a line "R01=plugin-id" in routes.ini. Read once it is there (the HDD
 * may not be mounted yet when HmiMain creates the BMW instance) and again after every change. */
static int g_routes_stale;
static int pkg_alive(void);
static const char *route_target(const char *slot)
{
    static char id[CF_ID_MAX];
    static char buf[512];
    size_t n = strlen(slot);
    int fd, len;
    char *line;
    if (slot[0] != 'R' || n < 2 || n > 4) return slot;
    if (!buf[0] || g_routes_stale) {
        fd = open(CF_ROOT "/routes.ini", O_RDONLY);
        if (fd < 0) return slot;
        len = (int)read(fd, buf, sizeof buf - 1);
        close(fd);
        if (len < 0) return slot;
        buf[len] = 0;
        if (!pkg_alive()) g_routes_stale = 0;
    }
    for (line = buf; line && *line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : 0) {
        size_t k = 0;
        if (strncmp(line, slot, n) || line[n] != '=') continue;
        line += n + 1;
        while (line[k] && line[k] != '\n' && line[k] != '\r' && k < sizeof id - 1) {
            id[k] = line[k];
            ++k;
        }
        id[k] = 0;
        return k ? id : slot;
    }
    return slot;
}
#endif

static char g_rows[CF_ROWS_MAX][CF_ROW_MAX];
static char g_msg[96];

#define CF_MAX_RUNNING 8
static struct { char id[CF_ID_MAX]; int pid; } g_run[CF_MAX_RUNNING];

/* Acciones (hilo HMI) y sondeo (post: puede ser otro hilo) comparten el estado. */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_t g_owner;     /* hilo que tiene g_mx (válido si g_locked) */
static int g_locked;
static unsigned g_poll_left;

/* Módulo native en pantalla (página o terminalUI) y dueño de la pantalla completa. */
static int g_cur = -1;
static int g_full = -1;
/* The boxes of CFW (the full-screen manager) open an app on the full screen that is already there, and its BACK brings them
 * back: the BMW menu in between is never seen. */
static int g_manager = -1;     /* slot of the full-screen manager */
static int g_home;             /* g_full was opened from the boxes */
static int g_swap = -1;        /* slot that gets the full screen in the next turn */
static int g_opening = -1;     /* chosen there, not on screen yet */
static long g_opening_ms, g_answer_ms;
static int g_open_failed;
static int g_rows_from_home;   /* the BMW list in front is of an app chosen in the boxes */
static int g_after = -1;       /* to show in the BMW list once the boxes have closed: it has no screen of its own */
#define CF_OPEN_LIMIT_MS 21000L /* as CF_APP_START_MS of the supervisor, and a little */
#define CF_OPEN_ROWS_MS  3000L  /* it runs and has not asked for its screen: then it only has rows */
static int g_native_page;      /* BMW state shown by the module: 0, 30 page or 50 screen */
static int g_page_callback;
static uint32_t g_caps;        /* bootstrap capabilities of the active route */
static int g_popup;            /* 1 popup shown, 2 closing after an answer */
/* Showing a BMW state or the popup of the plugin focuses the Apps state once, before or after
 * its visible event (IDEmu: state 50 visible, then Apps focus). That open is not the user's return. */
static int g_native_skip;
#define CF_NATIVE_SKIP_MS 5000u
static unsigned g_popup_back;  /* event that returns to the state under the popup */
static unsigned g_pending_event; /* triggerEvent diferido hasta soltar g_mx */
/* Entrar en terminalUI hace que HmiMain llame a rt_open (foco de Apps) antes de
 * mostrar la terminalUI. Ese open no es una vuelta del usuario: se ignora una vez
 * (coche 2026-12-08: "enter pending" -> "focus return" -> pantalla negra). */
static int g_entering;
static unsigned long g_enter_ms;

static void rt_lock(void)
{
    pthread_mutex_lock(&g_mx);
    g_owner = pthread_self();
    g_locked = 1;
}

static void rt_unlock(void)
{
    unsigned ev = g_pending_event;
    g_pending_event = 0;
    g_locked = 0;
    pthread_mutex_unlock(&g_mx);
    /* triggerEvent puede reentrar (foco de Apps -> rt_open) en este mismo hilo. */
    if (ev)
        cf_hmi_trigger(ev);
}

static int held_by_me(void)
{
    return g_locked && pthread_equal(g_owner, pthread_self());
}
#define CF_POLL_MS    1000u
#define CF_POLL_LIMIT 600u /* 10 min */
#define CF_CAM_TICK_MS 250u

static void rlog(const char *a, const char *b)
{
    cf_log(NULL, a, b);
}

/* Camera / PDC guard: while a module owns the screen, the active application is polled; a
 * parking or camera view hides the overlay and gives it back afterwards (camguard.h). */
static CfCam g_cam;
static CfFocus g_focus;   /* what the screen owner was told; lets a key bring the overlay back */
static int g_cam_state;   /* 0 not tried, 1 armed, -1 off (no row for this HmiMain build) */
static int g_cam_polling;
static int g_cam_rehide;  /* hidden during the module's first second, which it may ignore: tell it again */
#define CF_MOD_START_MS 1250L

static long mono_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long)t.tv_sec * 1000L + (long)(t.tv_nsec / 1000000L);
}

static unsigned long cam_read(unsigned long address)
{
    return *(const volatile unsigned long *)address;
}

static void cam_arm(void)
{
    void *self;
    const CfCamBuild *b = 0;
    if (g_cam_state)
        return;
    g_cam_state = -1;
    self = dlopen(0, RTLD_NOW);
    if (self) {
        void *sym = dlsym(self, "_ZTV22CHmiApplicationManager");
        if (sym)
            b = cf_cam_match((unsigned long)sym, cam_read);
    }
    if (!b) {
        rlog("camera guard", "off: no row for this HmiMain build");
        return;
    }
    cf_cam_init(&g_cam, b);
    g_cam_state = 1;
    rlog("camera guard", b->profile);
}

static void cam_poll(void)
{
    long now = mono_ms();
    int app, act;
    static int last_app = -2;
    rt_lock();
    if (g_full < 0 || g_cam_state != 1) {
        g_cam_polling = 0;
        if (g_cam_state == 1)
            cf_cam_init(&g_cam, g_cam.build);
        rt_unlock();
        return;
    }
    app = cf_cam_app(&g_cam, cam_read);
    if (app != last_app) {
        char b[] = "app=??";
        last_app = app;
        b[4] = app >= 0 && app < 100 ? (char)('0' + app / 10) : '+';
        b[5] = app >= 0 && app < 100 ? (char)('0' + app % 10) : '+';
        rlog("camera guard", b);
    }
    act = cf_cam_step(&g_cam, app, now);
    if (act == CF_CAM_HIDE) {
        rlog("camera guard", "view on screen: overlay hidden");
        if (g_cam.vis != 0)
            cf_mod_event(g_full, CICFW_MOD_EV_VISIBILITY, 0, 0);
        cf_cam_hidden(&g_cam);
        g_cam_rehide = now - (long)g_enter_ms < CF_MOD_START_MS;
        cf_focus_set(&g_focus, 0);
    } else if (act == CF_CAM_SHOW) {
        g_entering = g_cam_rehide = 0;
        if (g_cam.reopen && !g_native_page) {
            /* The page lost the focus to the view: open it again, or its keys never come back. */
            rlog("camera guard", "view gone: overlay back, page opened again");
            g_enter_ms = (unsigned long)now;
            g_entering = 1;
            g_menu.page = CF_PAGE_MODULE;
            g_pending_event = CF_EVENT_TO_TERMINAL;
        } else
            rlog("camera guard", "view gone: overlay back");
        cf_mod_event(g_full, CICFW_MOD_EV_VISIBILITY, 1, 0);
        cf_cam_visibility(&g_cam, 1, now);
        cf_focus_set(&g_focus, 1);
    } else if (g_cam_rehide && now - (long)g_enter_ms >= CF_MOD_START_MS) {
        g_cam_rehide = 0;
        if (g_cam.vis == 0) {
            rlog("camera guard", "overlay hidden again after its start");
            cf_mod_event(g_full, CICFW_MOD_EV_VISIBILITY, 0, 0);
        }
    }
    rt_unlock();
    if (cf_hmi_post(cam_poll, CF_CAM_TICK_MS) != 0) {
        rt_lock();
        g_cam_polling = 0;
        rt_unlock();
    }
}

static void cam_start(void)
{
    cam_arm();
    if (g_cam_state == 1 && !g_cam_polling && cf_hmi_post(cam_poll, CF_CAM_TICK_MS) == 0)
        g_cam_polling = 1;
}

static void msg(const char *a, const char *b)
{
    g_msg[0] = 0;
    strncat(g_msg, a, sizeof g_msg - 1);
    if (b)
        strncat(g_msg, b, sizeof g_msg - 1 - strlen(g_msg));
}

static int exists(const char *path)
{
    return access(path, F_OK) == 0;
}

/* The language of CFW: chosen in its settings, or the one of the CIC. Any thread: reads two words. */
static unsigned ui_language(void)
{
    return cf_lang_for(g_menu.lang_choice, language);
}

/* The same for the lists and notices of BMW. */
static unsigned bmw_language(void)
{
    return cf_lang_bmw(ui_language(), language);
}

/* One digit, the CF_LANG_* chosen; without the file, Auto. */
static void load_language(void)
{
    char c = '0';
    int f = open(CF_LANGUAGE, O_RDONLY);
    if (f < 0) return;
    if (read(f, &c, 1) == 1 && c >= '0' && c < '0' + CF_LANGS)
        g_menu.lang_choice = (unsigned)(c - '0');
    close(f);
}

static void set_language(unsigned choice)
{
    char c = (char)('0' + choice);
    int f = open(CF_LANGUAGE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int ok = f >= 0 && write(f, &c, 1) == 1;
    if (f >= 0 && close(f) != 0) ok = 0;
    if (!ok) {
        msg("No se pudo guardar el ajuste", 0);
        return;
    }
    g_menu.lang_choice = choice;
    g_msg[0] = 0;
    rlog("settings", cf_lang_name(choice, 1));
}

static char pending_id[CF_ID_MAX], pending_ver[CF_VERSION_MAX];
static int g_logs_wait;    /* pkg.sh is copying the logs */
static unsigned g_logs;    /* 1 = copied, 2 = failed; 0 = nothing to tell */

static void read_status(void)
{
    char b[128], expected[96];
    int f, n, i;
    if (g_menu.busy) return;
    f = open(CF_STATUS, O_RDONLY);
    n = f < 0 ? -1 : read(f, b, sizeof b - 1);
    if (f >= 0) close(f);
    b[n > 0 ? n : 0] = 0;
    b[strcspn(b, "\r\n")] = 0;
    if (g_logs_wait) {
        g_logs_wait = 0;
        g_logs = strcmp(b, "ok logs") ? 2u : 1u;
        rlog("logs", b);
        return;
    }
    if (!strncmp(b, "error ", 6)) {
        msg("Error: ", b + 6);
        if (pending_id[0]) rlog("pkg", b);
    } else if (pending_id[0]) {
        strcpy(expected, pending_ver[0] ? "ok install " : "ok remove ");
        strcat(expected, pending_id);
        if (pending_ver[0]) {
            strcat(expected, " ");
            strcat(expected, pending_ver);
        }
        for (i = 0; i < g_menu.ninstalled; ++i)
            if (!strcmp(g_inst[i].p.id, pending_id)) break;
        if (strcmp(b, expected) ||
            (pending_ver[0] ? (i == g_menu.ninstalled || strcmp(g_inst[i].p.version, pending_ver))
                            : i < g_menu.ninstalled)) {
            msg("Error: no se pudo confirmar ", pending_id);
            rlog("pkg unconfirmed", pending_id);
        } else {
            msg(pending_ver[0] ? "Instalación completada: " : "Desinstalación completada: ", pending_id);
            rlog("pkg confirmed", b);
        }
    }
    pending_id[0] = 0;
}

/* HmiMain never unloads a library: an app whose old code is mapped waits for a restart. */
static int native_changed(void)
{
    char path[CF_PATH_MAX + CF_CMD_MAX + 2];
    int i;
    for (i = 0; i < g_menu.ninstalled; ++i) {
        const CfEntry *e = &g_inst[i];
        if (e->p.type != CF_TYPE_NATIVE) /* type=app is replaced live */
            continue;
        snprintf(path, sizeof path, "%s/%s", e->dir, e->p.entry);
        if (cf_mod_stale(e->p.id, path))
            return 1;
    }
    return 0;
}

/* ---- What the user set for one app (full-screen manager) ---- */

static void app_file(char *path, unsigned cap, const char *dir, const char *id)
{
    path[0] = 0;
    strncat(path, dir, cap - 1);
    strncat(path, "/", cap - 1 - strlen(path));
    strncat(path, id, cap - 1 - strlen(path));
}

static int app_disabled(const char *id)
{
    char path[CF_PATH_MAX];
    app_file(path, sizeof path, CF_OFF_DIR, id);
    return exists(path);
}

/* plugin.ini unless the user chose otherwise; never for a disabled or an exec app. An app that follows
 * another one (with=) also starts with the CIC when that one does. */
static int app_autostarts(const CfEntry *e)
{
    char path[CF_PATH_MAX], c = 0;
    int f, i;
    if (e->p.type == CF_TYPE_EXEC || app_disabled(e->p.id)) return 0;
    app_file(path, sizeof path, CF_AUTO_DIR, e->p.id);
    f = open(path, O_RDONLY);
    if (f < 0) {
        for (i = 0; !e->p.autostart && e->p.with[0] && i < g_menu.ninstalled; ++i)
            if (!strcmp(g_inst[i].p.id, e->p.with) && !g_inst[i].p.with[0]) return app_autostarts(&g_inst[i]);
        return e->p.autostart;
    }
    if (read(f, &c, 1) != 1) c = 0;
    close(f);
    return c == '1';
}

static int app_setting(const char *dir, const char *id, const char *value)
{
    char path[CF_PATH_MAX];
    int f, ok;
    app_file(path, sizeof path, dir, id);
    if (!value) return unlink(path) == 0 || errno == ENOENT ? 0 : -1;
    mkdir(dir, 0755);
    f = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (f < 0) return -1;
    ok = !*value || write(f, value, 1) == 1;
    if (close(f) != 0) ok = 0;
    return ok ? 0 : -1;
}

/* ---- Autoarranque de módulos native (plugin.ini autostart=1) ---- */

static void autostart_stable(void) /* thread of autoguard.c */
{
    rt_lock();
    rlog("autostart", "stable");
    rt_unlock();
}

/* Hilo HMI, tras negociar capacidades. el catálogo se lee en attach. */
/* Run outside rt_lock: activation may deliver an immediate callback. */
static void sync_data(void)
{
    unsigned mask;
    rt_lock();
    mask = cf_mod_data_mask();
    rt_unlock();
    if (cf_hmi_subscribe(mask) && mask) rlog("data subscriptions unavailable", 0);
}

static int open_module(const CfEntry *e)
{
    if (e->p.type == CF_TYPE_APP)
        return cf_mod_open_app(e->p.id, e->dir, e->p.name, app_autostarts(e), cf_app_module);
    return cf_mod_open(e->p.id, e->dir, e->p.entry);
}

/* In the background: the app must not ask for the screen. */
static int may_open(const CfEntry *e)
{
    return cf_fw_enough(e->p.min_framework, CF_FRAMEWORK_ABI) && !app_disabled(e->p.id);
}

static int open_at_boot(const CfEntry *e)
{
    int s;
    cf_app_at_boot(1);
    s = open_module(e);
    cf_app_at_boot(0);
    return s;
}

/* Isolated apps run in their own process, with their own limit of restarts: neither do they
 * count as a failed boot nor are they blocked by one. */
static void autostart(void)
{
    unsigned i, native = 0, want = 0;
    for (i = 0; i < (unsigned)g_menu.ninstalled; ++i)
        if (app_autostarts(&g_inst[i])) {
            ++want;
            if (g_inst[i].p.type != CF_TYPE_APP) ++native;
        }
    if (!native) unlink(CF_AUTO_FAIL);
    if (!want)
        return;
    for (i = 0; i < sizeof kNoAuto / sizeof kNoAuto[0]; ++i)
        if (exists(kNoAuto[i])) {
            rlog("autostart", "skipped: cicfw-noautostart on USB");
            return;
        }
    if (native) {
        if (cf_autoguard_blocked(CF_AUTO_FAIL, CF_AUTO_MAX)) {
            g_auto_blocked = 1;
            rlog("autostart", "native modules blocked after failed boots");
        } else
            cf_autoguard_begin(CF_AUTO_FAIL, CF_AUTO_STABLE_MS, autostart_stable);
    }
    for (i = 0; i < (unsigned)g_menu.ninstalled; ++i) {
        const CfEntry *e = &g_inst[i];
        if (app_autostarts(e) &&
            !(g_auto_blocked && e->p.type != CF_TYPE_APP) &&
            may_open(e)) {
            int s = open_at_boot(e);
            if (s >= 0) cf_mod_language(s, language);
            rlog(s >= 0 ? "autostart ok" : "autostart error", e->p.id);
        }
    }
    if (cf_mod_data_mask()) cf_hmi_post(sync_data, 0);
}

/* Como el instalador de AA (dspload sysreboot): sync + reinicio limpio del CIC. */
static void restart_cic(void)
{
    rlog("restart", "sysmgr_reboot");
    sync();
    sync();
    sysmgr_reboot();
}

/* pkg.sh lanzado por este HmiMain (0 = ninguno). Solo él puede tener pkg.lock
 * legítimo: pkg.sh no se lanza desde ningún otro sitio. */
static int g_pkg_pid;

static int pkg_alive(void)
{
    if (g_pkg_pid > 0 && (kill(g_pkg_pid, 0) == 0 || errno == EPERM))
        return 1;
    g_pkg_pid = 0;
    return 0;
}

static void scan(void)
{
    unsigned i;
    /* The worker can be alive both before lock creation and after unlink. */
    if (pkg_alive()) {
        g_menu.busy = 1;
        g_menu.restart = 0;
        return;
    }
    g_menu.ninstalled = cf_scan_installed(CF_APPS, g_inst, CF_MAX_ENTRIES);
    g_menu.nusb = -1;
    g_usb_root[0] = 0;
    for (i = 0; i < sizeof kUsbRoots / sizeof kUsbRoots[0]; ++i) {
        int n = cf_scan_usb(kUsbRoots[i], g_usb, CF_MAX_ENTRIES);
        if (n >= 0) {
            g_menu.nusb = n;
            strcpy(g_usb_root, kUsbRoots[i]);
            break;
        }
    }
    g_menu.busy = exists(CF_LOCK);
    /* Lock sin pkg.sh vivo = operación cortada (reinicio/apagado a mitad, car
     * 2026-12-13: lock de 3 días y menú "en curso" para siempre). Se limpia y se
     * avisa; la operación se puede repetir. */
    if (g_menu.busy) {
        pending_id[0] = 0;
        if (unlink(CF_LOCK) == 0 || !exists(CF_LOCK)) {
            rlog("pkg", "stale lock removed");
            msg("Operaci\xc3\xb3n anterior interrumpida: vuelve a intentarlo", 0);
            g_menu.busy = 0;
        } else {
            rlog("pkg", "stale lock remove failed");
        }
    }
    g_menu.restart = native_changed() || exists("/tmp/cfw_menu_restart");
    cf_menu_fix(&g_menu);
    if (pending_id[0] || g_logs_wait) read_status();
}

static unsigned char g_marks[CF_ROWS_MAX]; /* of the page being drawn: valid during render() */
static unsigned g_marked;

/* Only while render() asks the module on screen for its rows. */
static int mod_form(int slot, const CicFwHmiRowV1 *rows, uint32_t count)
{
    unsigned i;
    if (!held_by_me() || slot != g_cur || !rows || !count || count > CICFW_ROWS_MAX || !cf_hmi_has_marks())
        return -1;
    for (i = 0; i < count; ++i)
        g_marks[i] = rows[i].kind == CICFW_ROW_CHECK ? (rows[i].checked ? CF_MARK_TICKED : CF_MARK_BOX) :
                     rows[i].kind == CICFW_ROW_RADIO && rows[i].checked ? CF_MARK_CHOSEN : CF_MARK_NONE;
    g_marked = count;
    return 0;
}

/* The list for this page: the one with a column for the marks, or the ordinary one. The entry of CFW
 * itself has only the ordinary one. */
static unsigned page_list(void)
{
    static const unsigned list[] = {CF_COMP_PAGE_LIST, CF_COMP_NATIVE_LIST, CF_COMP_SCREEN_LIST};
    static void *app;
    static int shown;
    unsigned i;
    int marks = g_marked != 0;
#ifdef CF_ROUTES
    if (active_route->target[0] != 'R') return CF_MODEL_APPLIST; /* not an entry of an app */
    if (shown != 1 + marks || app != active_route->app) {
        app = active_route->app;
        shown = 1 + marks;
        for (i = 0; i < 3u; ++i) {
            (void)cf_hmi_set_visible(list[i], !marks);
            (void)cf_hmi_set_visible(CF_COMP_MARKLIST + list[i], marks);
        }
    }
    return marks ? CF_MODEL_MARKLIST : CF_MODEL_APPLIST;
#else
    (void)list; (void)app; (void)shown; (void)i; (void)marks;
    return CF_MODEL_APPLIST;
#endif
}

/* The status label. Empty, it is a row the controller can stop on: hidden. */
static void show_label(const char *text)
{
    static void *app;
    static int shown;
    void *now = 0;
#ifdef CF_ROUTES
    now = active_route->app;
#endif
    cf_hmi_set_text(CF_MODEL_STATUS, text);
    if (shown == 1 + !text[0] && app == now) return;
    app = now;
    shown = 1 + !text[0];
    (void)cf_hmi_set_visible(CF_COMP_PAGE_LABEL, text[0] != 0);
}

static void render(void)
{
    char label[128];
    int n, direct = 0;
#ifdef CF_ROUTES
    direct = g_menu.page == CF_PAGE_MODULE && g_menu.target && *g_menu.target &&
             *g_menu.target != '@' && cf_mod_find(g_menu.target) == g_cur;
#endif
    g_menu.lang = bmw_language();
    g_marked = 0;
    memset(g_marks, CF_MARK_NONE, sizeof g_marks);
    n = g_menu.page == CF_PAGE_MODULE ? cf_mod_rows_for_route(g_cur, g_rows, CF_ROWS_MAX, direct)
                                          : cf_menu_rows(&g_menu, g_rows, CF_ROWS_MAX);
    if (g_menu.page == CF_PAGE_MODULE && n && !strcmp(g_rows[n-1],CF_BACK_TEXT))
        strcpy(g_rows[n-1],cf_text(g_menu.lang, CF_T_BACK));
    /* Etiqueta vacía salvo mensaje de la última acción. */
    label[0] = 0;
    strncat(label, g_msg, sizeof label - 1);
#ifdef CF_ROUTES
    if (!label[0] && g_menu.target && !strcmp(g_menu.target, "@settings"))
        strcpy(label, g_menu.nusb < 0 ? "Sin USB de aplicaciones" : "USB de aplicaciones detectado");
#endif
    cf_lang_status(label, sizeof label, g_menu.lang);
    show_label(label);
    cf_hmi_set_rows(page_list(), g_rows, g_marked ? g_marks : 0, n);
}

static int running_slot(const char *id)
{
    int i;
    for (i = 0; i < CF_MAX_RUNNING; ++i)
        if (g_run[i].pid > 0 && strcmp(g_run[i].id, id) == 0) {
            if (kill(g_run[i].pid, 0) == 0)
                return i;
            g_run[i].pid = 0; /* terminó */
        }
    return -1;
}

/* with= in plugin.ini: what works behind another app starts when the user opens that one. */
static void open_followers(const char *id)
{
    int i;
    for (i = 0; i < g_menu.ninstalled; ++i) {
        const CfEntry *e = &g_inst[i];
        int s;
        if (e->p.type != CF_TYPE_APP || strcmp(e->p.with, id) || cf_mod_find(e->p.id) >= 0 || !may_open(e)) continue;
        s = open_at_boot(e);
        if (s >= 0) cf_mod_language(s, language);
        rlog(s >= 0 ? "follows" : "follow error", e->p.id);
    }
}

static void open_native(const CfEntry *e)
{
    int s = open_module(e);
    if (s == CF_MOD_ERR_RESTART) {
        msg("reinicio pendiente: ", e->p.name);
    } else if (s == CF_MOD_ERR_ABI) {
        msg("requiere actualizar la app: ", e->p.name); /* module.h de otra ABI mayor */
    } else if (s < 0) {
        msg("no se pudo cargar: ", e->p.name);
        rlog("native error", e->p.id);
    } else {
        g_cur = s;
        g_menu.page = CF_PAGE_MODULE;
        cf_mod_language(s, language);
        if (e->p.type == CF_TYPE_APP) cf_mod_event(s, CF_MOD_EV_OPENED, 0, 0);
        g_msg[0] = 0;
        if (cf_mod_data_mask()) cf_hmi_post(sync_data, 0);
        rlog("native", e->p.id);
        open_followers(e->p.id);
    }
}

/* sh -c "cd '<dir>' && exec ./<entry>": dir e id solo contienen [A-Za-z0-9._/-]. */
static void open_app(const CfEntry *e)
{
    char cmd[CF_PATH_MAX + CF_CMD_MAX + 32];
    char log_dir[CF_PATH_MAX], log_file[CF_PATH_MAX];
    const char *launch =
        "if mkdir -p \"$2\" && ( : >> \"$3\" ); then "
        "exec /bin/sh -c \"$1\" </dev/null >> \"$3\" 2>&1; fi; "
        "exec /bin/sh -c \"$1\" </dev/null >/dev/null 2>&1";
    int pid, i;
    if (app_disabled(e->p.id)) {
        msg("app desactivada: ", e->p.name);
        return;
    }
    if (e->p.type != CF_TYPE_EXEC) {
        open_native(e);
        return;
    }
    if (running_slot(e->p.id) >= 0) {
        msg("ya en marcha: ", e->p.name);
        return;
    }
    cmd[0] = 0;
    strcat(cmd, "cd '");
    strcat(cmd, e->dir);
    strcat(cmd, "' && exec ./");
    strcat(cmd, e->p.entry);
    if (cf_log_paths(e->p.id, log_dir, sizeof log_dir, log_file, sizeof log_file) != 0)
        return;
    pid = spawnl(CF_P_NOWAITO, "/bin/sh", "sh", "-c", launch, "sh",
                 cmd, log_dir, log_file, (char *)0);
    rlog("open", cmd);
    if (pid <= 0) {
        msg("no se pudo lanzar: ", e->p.name);
        return;
    }
    for (i = 0; i < CF_MAX_RUNNING; ++i)
        if (g_run[i].pid <= 0 || kill(g_run[i].pid, 0) != 0) {
            strcpy(g_run[i].id, e->p.id);
            g_run[i].pid = pid;
            break;
        }
#ifdef CF_ROUTES
    msg("Lanzamiento solicitado: ", e->p.name);
#else
    g_msg[0] = 0;
#endif
}

static void pkg(const char *op, const char *a, const char *b, const char *c)
{
    int pid;
    g_msg[0] = 0;
    if (unlink(CF_STATUS) != 0 && errno != ENOENT) {
        msg("Error: pkg.status", 0);
        return;
    }
    rlog(op, c ? b : a); /* install: id; remove: id */
    if (c)
        pid = spawnl(CF_P_NOWAITO, "/bin/sh", "sh", CF_PKG, op, a, b, c, (char *)0);
    else
        pid = spawnl(CF_P_NOWAITO, "/bin/sh", "sh", CF_PKG, op, a, (char *)0);
    g_pkg_pid = pid > 0 ? pid : 0;
#ifdef CF_ROUTES
    g_routes_stale = 1;
#endif
    if (pid <= 0) {
        msg("no se pudo lanzar pkg.sh", 0);
        rlog("pkg", "spawn failed");
    } else {
        strcpy(pending_id, c ? b : a);
        strcpy(pending_ver, c ? c : "");
    }
}

/* Ends what is running of an installed app. */
static void stop_app(const CfEntry *e)
{
    int s = running_slot(e->p.id), m;
    if (s >= 0) {
        kill(g_run[s].pid, SIGTERM);
        g_run[s].pid = 0;
    }
    m = cf_mod_find(e->p.id);
    if (m < 0) return;
    if (g_full == m) {
        g_full = -1;
        g_native_page = g_entering = g_popup = g_home = 0;
    }
    if (g_opening == m) g_opening = -1;
    if (g_swap == m) g_swap = -1;
    if (g_after == m) g_after = -1;
    if (g_cur == m)
        g_cur = -1;
    cf_mod_shutdown(e->p.id);
    cf_hmi_post(sync_data, 0);
}

/* The worker writes the entries again: with menus.off there are none. */
static void toggle_menus(void)
{
    int pid;
    if (pkg_alive() || (unlink(CF_STATUS) != 0 && errno != ENOENT)) return;
    rlog("menus", exists(CF_MENUS_OFF) ? "on" : "off");
    pid = spawnl(CF_P_NOWAITO, "/bin/sh", "sh", CF_PKG, "menus", exists(CF_MENUS_OFF) ? "on" : "off", (char *)0);
    if (pid <= 0) return;
    g_pkg_pid = pid;
#ifdef CF_ROUTES
    g_routes_stale = 1;
#endif
}

static void copy_logs(void)
{
    char root[CF_PATH_MAX], *slash;
    int pid;
    g_logs = 2;
    strcpy(root, g_usb_root[0] ? g_usb_root : "/fs/usb0");
    slash = strrchr(root, '/');
    if (g_usb_root[0] && slash) *slash = 0; /* the root of the drive, not its /plugins */
    else if (!exists(root)) strcpy(root, "/fs/usb1");
    if (!exists(root) || (unlink(CF_STATUS) != 0 && errno != ENOENT)) return;
    rlog("logs", root);
    pid = spawnl(CF_P_NOWAITO, "/bin/sh", "sh", CF_PKG, "logs", root, (char *)0);
    if (pid <= 0) return;
    g_pkg_pid = pid;
    g_logs = 0;
    g_logs_wait = 1;
}

/* Autostart and enabled, from the manager. */
static void toggle(unsigned cmd, const CfEntry *e)
{
    int rc;
    g_msg[0] = 0;
    if (cmd == CF_CMD_ENABLE) {
        if (app_disabled(e->p.id)) rc = app_setting(CF_OFF_DIR, e->p.id, 0);
        else {
            rc = app_setting(CF_OFF_DIR, e->p.id, "");
            if (!rc) stop_app(e);
        }
    } else {
        int on = !app_autostarts(e);
        if (e->p.type == CF_TYPE_EXEC || app_disabled(e->p.id)) return;
        rc = app_setting(CF_AUTO_DIR, e->p.id, on ? "1" : "0");
        /* An isolated app can start at once, in the background; a native one with the next start. */
        if (!rc && on && e->p.type == CF_TYPE_APP && cf_mod_find(e->p.id) < 0 &&
            may_open(e)) {
            int s = open_at_boot(e);
            if (s >= 0) cf_mod_language(s, language);
        }
    }
    if (rc) msg("No se pudo guardar el ajuste", 0);
    else rlog(cmd == CF_CMD_ENABLE ? "settings enabled" : "settings autostart", e->p.id);
}

static void run_cmd(CfCmd c)
{
    if (c.kind == CF_CMD_OPEN) {
        open_app(&g_inst[c.index]);
    } else if (c.kind == CF_CMD_NEEDS_FW) {
        msg("requiere actualizar CFW: ", g_inst[c.index].p.name);
    } else if (c.kind == CF_CMD_INSTALL) {
        const CfEntry *u = &g_usb[c.index];
        pkg("install", u->dir, u->p.id, u->p.version);
    } else if (c.kind == CF_CMD_LOGGING) {
        if (cf_log_set(!g_menu.logging) == 0) {
            g_menu.logging = !g_menu.logging;
            g_msg[0] = 0;
            rlog("settings", "logging enabled");
        } else {
            msg("No se pudo guardar el ajuste", 0);
        }
    } else if (c.kind == CF_CMD_LANGUAGE) {
        set_language((g_menu.lang_choice + 1u) % CF_LANGS);
    } else if (c.kind == CF_CMD_RESTART) {
        restart_cic();
    } else if (c.kind == CF_CMD_LOGS) {
        copy_logs();
    } else if (c.kind == CF_CMD_AUTOSTART || c.kind == CF_CMD_ENABLE) {
        toggle((unsigned)c.kind, &g_inst[c.index]);
    } else if (c.kind == CF_CMD_REMOVE) {
        const CfEntry *e = &g_inst[c.index];
        stop_app(e);
        pkg("remove", e->p.id, 0, 0);
    }
}

static void start_poll(void);
static void scan(void);

/* 2 needs a newer CFW, 4 disabled, 8 starts with the CIC, 16 can do so, 32 running, 64 has failed. */
static unsigned app_flags_of(int i)
{
    const CfEntry *e = &g_inst[i];
    unsigned f = cf_menu_needs_fw(&g_menu, i) ? 2u : 0u;
    int m = cf_mod_find(e->p.id);
    if (app_disabled(e->p.id)) f |= 4u;
    if (app_autostarts(e)) f |= 8u;
    if (e->p.type != CF_TYPE_EXEC) f |= 16u;
    if (running_slot(e->p.id) >= 0) f |= 32u;
    if (m >= 0) {
        if (e->p.type == CF_TYPE_APP) {
            unsigned st = cf_app_state(m);
            f |= (st & CF_APP_RUNNING ? 32u : 0u) | (st & CF_APP_CRASHED ? 64u : 0u);
        } else
            f |= 32u;
    }
    return f;
}

static void open_from_home(const CfEntry *e);

static void mgr_add(CfAppMsg *m, unsigned kind, unsigned flags, const CfEntry *e, const char *upd)
{
    const char *t[4];
    t[0] = e->p.id; t[1] = e->p.name; t[2] = e->p.version; t[3] = upd;
    memset(m, 0, sizeof *m);
    m->kind = CF_APP_MGR_ITEM; m->a = kind; m->c = flags;
    cf_app_pack(m, t, 4);
}

/* Commands of the full-screen manager. Ids, not indexes: the catalog may have changed. */
static int manage(unsigned cmd, const char *id, CfAppMsg *out, int max)
{
    int i, u, n = 0;
    CfCmd c;
    scan();
    c.kind = CF_CMD_NONE; c.index = 0;
    if (cmd != 0) g_logs = g_open_failed = 0;
    if (cmd == CF_CMD_LOGGING || cmd == CF_CMD_RESTART || cmd == CF_CMD_LANGUAGE ||
        (cmd == CF_CMD_LOGS && !g_menu.busy))
        c.kind = (int)cmd;
    else if (cmd == CF_CMD_INSTALL && !g_menu.busy) {
        for (i = 0; i < g_menu.nusb; ++i)
            if (!strcmp(g_usb[i].p.id, id) && g_usb[i].err == CF_INI_OK) { c.kind = (int)cmd; c.index = i; }
    } else if (cmd == CF_CMD_MENUS && !g_menu.busy) {
        toggle_menus();
        scan();
        if (g_pkg_pid > 0) start_poll();
    } else if (cmd == CF_CMD_OPEN) {
        g_open_failed = 1;
        for (i = 0; i < g_menu.ninstalled; ++i)
            if (!strcmp(g_inst[i].p.id, id)) open_from_home(&g_inst[i]);
    } else if ((cmd == CF_CMD_REMOVE || cmd == CF_CMD_AUTOSTART || cmd == CF_CMD_ENABLE) && !g_menu.busy) {
        for (i = 0; i < g_menu.ninstalled; ++i)
            if (!strcmp(g_inst[i].p.id, id)) { c.kind = (int)cmd; c.index = i; }
    }
    if (c.kind != CF_CMD_NONE) {
        run_cmd(c);
        scan();
        if (g_pkg_pid > 0) start_poll();
    }
    for (i = 0; i < g_menu.ninstalled && n < max - 1; ++i) {
        u = cf_menu_update_for(&g_menu, i);
        mgr_add(&out[n++], 1, app_flags_of(i), &g_inst[i], u >= 0 ? g_usb[u].p.version : 0);
    }
    for (u = 0; u < g_menu.nusb && n < max - 1; ++u) {
        if (g_usb[u].err != CF_INI_OK) continue;
        for (i = 0; i < g_menu.ninstalled && strcmp(g_inst[i].p.id, g_usb[u].p.id); ++i)
            ;
        if (i == g_menu.ninstalled) mgr_add(&out[n++], 2, 0, &g_usb[u], 0);
    }
    memset(&out[n], 0, sizeof *out);
    out[n].kind = CF_APP_MGR_ITEM;
    out[n].c = (g_menu.busy ? 1u : 0u) | (g_menu.restart ? 2u : 0u) | (g_menu.logging ? 4u : 0u) |
        (g_logs == 1 ? 8u : g_logs == 2 ? 16u : 0u) |
        (g_opening >= 0 ? 32u : 0u) | (g_open_failed ? 64u : 0u) | (exists(CF_MENUS_OFF) ? 128u : 0u) |
        ui_language() << 8 | g_menu.lang_choice << 12 | (g_menu.nusb >= 0 ? 1u << 16 : 0u);
    return n + 1;
}

/* A file cicfw-classic on the USB keeps the BMW list manager, as a way back. */
static void open_manager(void)
{
    int s;
    if (access("/fs/usb0/cicfw-classic", F_OK) == 0 || access("/fs/usb1/cicfw-classic", F_OK) == 0)
        return;
    s = cf_mod_open_app("cfw-manager", "@manager", "CFW", 0, cf_app_module);
    if (s < 0) return; /* the classic list stays */
    g_cur = g_manager = s;
    g_menu.page = CF_PAGE_MODULE;
    g_opening = -1;
    g_open_failed = 0;
    cf_mod_language(s, language);
    {
        /* select needs the row count. The last row given is kept for Back: with room for one, the
         * manager had none and the select did nothing ("Open CFW" had to be pressed by hand). */
        char r[2][CF_ROW_MAX];
        cf_mod_rows(s, r, 2);
    }
    cf_mod_select(s, 0);
}

#ifdef CF_ROUTES
static int in_settings(void)
{
    return g_menu.target && !strcmp(g_menu.target, "@settings");
}

/* Settings > CFW goes straight to the manager. Posted from the opening of the entry, so that
 * the page is up; BACK from the manager then stays on the CFW menu. */
static void enter_manager(void)
{
    rt_lock();
    if (in_settings() && g_menu.page == CF_PAGE_APPS && g_full < 0 && !g_popup) {
        open_manager();
        render();
    }
    rt_unlock();
}

static void open_direct_route(void)
{
    CfCmd cmd = cf_menu_direct(&g_menu);
    if (cmd.kind != CF_CMD_NONE) run_cmd(cmd);
}
#endif

static void render(void);
static void scan(void);

/* Follow the worker through its final sync, even after pkg.lock disappears. */
static void poll_pkg(void)
{
    rt_lock();
    if (pkg_alive()) {
        if (g_poll_left && !--g_poll_left)
            rlog("pkg", "still running after 10 min");
        cf_hmi_post(poll_pkg, CF_POLL_MS);
    } else {
        rlog("poll", "worker exited");
        if (g_auto_blocked && !exists(CF_AUTO_FAIL))
            g_auto_blocked = 0; /* pkg.sh lo borra tras instalar/borrar */
        scan();
#ifdef CF_ROUTES
        g_routes_stale = 1;
        if (active_route) g_menu.target = route_target(active_route->target);
        if (!g_menu.busy && active_route) open_direct_route();
#endif
        render();
    }
    rt_unlock();
}

static void start_poll(void)
{
    g_poll_left = CF_POLL_LIMIT;
    if (cf_hmi_post(poll_pkg, CF_POLL_MS) != 0)
        rlog("poll", "post unavailable");
}

/* --- Servicios para módulos native (modules.h) --- */

static const CicFwModuleV1 *mod_load(const char *path)
{
    void *h = dlopen(path, RTLD_NOW);
    CicFwModuleQueryFn q;
    if (!h) {
        rlog("dlopen", dlerror());
        return 0;
    }
    q = (CicFwModuleQueryFn)dlsym(h, CICFW_MODULE_QUERY_SYMBOL);
    if (!q) {
        rlog("dlsym", path);
        return 0; /* sin dlclose: nunca se descarga nada dentro de HmiMain */
    }
    return q();
}

/* Cualquier hilo. Dentro de un callback (g_mx ya es nuestro) el llamante repinta. */
static void mod_refresh(int slot)
{
    if (held_by_me())
        return;
    rt_lock();
    if (g_menu.page == CF_PAGE_MODULE && g_cur == slot)
        render();
    rt_unlock();
}

/* Another app on the full screen that is in front: no BMW state changes. Hidden by a camera or another menu, the new one
 * is shown when the screen comes back. */
static void swap_screen(int slot)
{
    int was = g_full, on = g_focus.vis != 0 && !(g_cam_state == 1 && g_cam.vis == 0);
    cf_mod_event(g_full, CICFW_MOD_EV_VISIBILITY, 0, 0);
    g_full = g_cur = slot;
    g_menu.page = CF_PAGE_MODULE;
    g_cam_rehide = 0;
    if (on) cf_mod_event(slot, CICFW_MOD_EV_VISIBILITY, 1, 0);
    g_home = slot != g_manager;
    if (!g_home) cf_mod_event(was, CICFW_MOD_EV_FOCUS, 1, 0); /* as after any return: its list */
    rlog("full screen", g_home ? "from home" : "back to home");
}

static void mod_enter(int slot);
static void mod_leave(int slot);

/* The manager asked for an app. g_open_failed is 1 until that has worked. */
static void open_from_home(const CfEntry *e)
{
    int s;
    if (!may_open(e) || g_full != g_manager || g_full < 0) return;
    if (e->p.type == CF_TYPE_EXEC) {
        open_app(e);
        g_open_failed = running_slot(e->p.id) < 0;
        if (!g_open_failed) mod_leave(g_manager);
        return;
    }
    s = open_module(e);
    if (s < 0) {
        rlog("native error", e->p.id);
        return;
    }
    g_open_failed = 0;
    cf_mod_language(s, language);
    if (cf_mod_data_mask()) cf_hmi_post(sync_data, 0);
    rlog("open from home", e->p.id);
    open_followers(e->p.id);
    if (e->p.type == CF_TYPE_NATIVE) {
        g_after = s;
        mod_leave(g_manager);
        return;
    }
    g_opening = s;
    g_opening_ms = mono_ms();
    g_answer_ms = 0;
    switch (cf_app_show(s)) {
    case 1: mod_enter(s); break;
    case -1: g_answer_ms = g_opening_ms - CF_OPEN_ROWS_MS; break; /* requests_poll shows its rows */
    default: break;
    }
}

/* Has the chosen app come, can it not come, or does it only have rows? */
static void opening_poll(void)
{
    unsigned st;
    long now = mono_ms();
    if (g_opening < 0) return;
    if (g_full != g_manager || g_full < 0) { g_opening = -1; return; } /* the user left meanwhile */
    st = cf_app_state(g_opening);
    if (st & CF_APP_ANSWERS) {
        if (!g_answer_ms) g_answer_ms = now;
        if (now - g_answer_ms < CF_OPEN_ROWS_MS) return;
        g_after = g_opening;
        g_opening = -1;
        mod_leave(g_manager);
    } else if (now - g_opening_ms > CF_OPEN_LIMIT_MS || (!(st & CF_APP_RUNNING) && now - g_opening_ms > 2000L)) {
        rlog("open from home", "failed");
        g_opening = -1;
        g_open_failed = 1;
    }
}

/* Solo hilo HMI (callbacks del módulo). */
static void mod_enter(int slot)
{
    if (g_native_page)
        return;
    if (g_opening >= 0 && slot == g_opening && g_full >= 0 && g_full == g_manager) {
        g_opening = -1;
        g_swap = slot; /* not here: this is a callback of one of the two */
        return;
    }
    if ((g_home && slot == g_full) || slot == g_swap) return; /* it asked twice */
    g_full = slot;
    g_cur = slot;
    g_menu.page = CF_PAGE_MODULE;
    g_enter_ms = (unsigned long)mono_ms();
    g_entering = 1;
    g_cam_rehide = 0;
    cf_focus_reset(&g_focus);
    cam_start();
    rlog("enter", held_by_me() ? "pending" : "trigger");
    if (held_by_me())
        g_pending_event = CF_EVENT_TO_TERMINAL;
    else
        cf_hmi_trigger(CF_EVENT_TO_TERMINAL);
}

static void mod_leave(int slot)
{
    if (g_full != slot)
        return;
    if (g_home && slot != g_manager && !g_native_page && (cf_app_state(g_manager) & CF_APP_ANSWERS)) {
        g_swap = g_manager;
        return;
    }
    g_entering = 0;
    cf_focus_leave(&g_focus);
    /* g_full sigue puesto: el foco de Apps (rt_open) vuelve a la página del módulo. */
    if (held_by_me())
        g_pending_event = CF_EVENT_TO_APPS;
    else
        cf_hmi_trigger(CF_EVENT_TO_APPS);
}

/* BMW templates: only from a select/action callback of the module on screen. */
static int native_ok(int slot, uint32_t cap)
{
    return held_by_me() && g_page_callback && (g_caps & cap) && g_menu.page == CF_PAGE_MODULE &&
        slot == g_cur && (g_full < 0 || (g_native_page && g_full == slot));
}

static int native_close(int slot)
{
    if (!g_native_page)
        return -1;
    mod_leave(slot);
    return 0;
}

/* First call reserves the screen; later calls only navigate if the state changes. */
static void native_show(int slot, int state, unsigned event)
{
    if (g_native_page == state)
        return;
    if (!g_native_page) {
        g_full = slot;
        g_entering = 1;
        cf_focus_reset(&g_focus);
        cam_start();
    }
    g_native_page = state;
    g_pending_event = event;
    g_native_skip = 1;
    g_enter_ms = (unsigned long)mono_ms();
    rlog("native page", state == CF_STATE_SCREEN ? "screen pending" : "enter pending");
}

static void text_or_empty(unsigned model, const char *utf8)
{
    cf_hmi_set_text(model, utf8 ? utf8 : "");
}

static int mod_page(int slot, const CicFwHmiPageV1 *p)
{
    const char *fields[CF_MODEL_NATIVE_COUNT];
    unsigned i;
    if (!native_ok(slot, CICFW_HOST_CAP_HMI_PAGE))
        return -1;
    if (!p)
        return native_close(slot);
    if (cf_hmi_set_bool(CF_MODEL_RADIO, p->checked != 0) != 0)
        return -1;
    fields[0] = p->title;
    fields[1] = p->label;
    fields[2] = p->button;
    fields[3] = p->radio;
    for (i = 0; i < 3; ++i)
        fields[4+i] = p->tooltip[i];
    for (i = 0; i < CF_MODEL_NATIVE_COUNT; ++i)
        text_or_empty(CF_MODEL_NATIVE_FIRST+i, fields[i]);
    native_show(slot, CF_STATE_NATIVE, CF_EVENT_TO_NATIVE);
    return 0;
}

static int mod_screen(int slot, const CicFwHmiScreenV1 *p)
{
    if (!native_ok(slot, CICFW_HOST_CAP_HMI_SCREEN))
        return -1;
    if (!p)
        return native_close(slot);
    if (p->struct_size < sizeof *p)
        return -1;
    text_or_empty(CF_MODEL_SCREEN_FIRST, p->title);
    text_or_empty(CF_MODEL_SCREEN_FIRST+1, p->label);
    (void)cf_hmi_set_visible(CF_COMP_SCREEN_LABEL, p->label != 0);
    native_show(slot, CF_STATE_SCREEN, CF_EVENT_TO_SCREEN);
    return 0;
}

static int mod_options(int slot, const CicFwHmiOptionsV1 *p)
{
    unsigned i;
    if (!native_ok(slot, CICFW_HOST_CAP_HMI_OPTIONS) || !p || p->struct_size < sizeof *p ||
        cf_hmi_set_bool(CF_MODEL_CHECK, p->checked != 0) != 0)
        return -1;
    for (i = 0; i < 3; ++i) {
        text_or_empty(CF_MODEL_SCREEN_FIRST+2+i, p->entry[i]);
        (void)cf_hmi_set_visible(CF_COMP_OPTION_FIRST+i, p->entry[i] != 0);
    }
    text_or_empty(CF_MODEL_SCREEN_FIRST+5, p->check);
    (void)cf_hmi_set_visible(CF_COMP_OPTION_FIRST+3, p->check != 0);
    return 0;
}

static void skip_next_open(void)
{
    g_native_skip = 1;
    g_enter_ms = (unsigned long)mono_ms();
}

static void popup_close(void)
{
    g_popup = 2;
    g_pending_event = g_popup_back;
    if (g_popup_back != CF_EVENT_TO_APPS)
        skip_next_open(); /* back to the page or screen: not a return to the module list */
}

/* The popup went away without an answer (BACK): the module receives "No". */
static void popup_gone(void)
{
    int answered = g_popup == 2;
    g_popup = 0;
    rlog("popup", answered ? "closed" : "dismissed");
    if (!answered) {
        g_page_callback = 1;
        (void)cf_mod_event(g_full >= 0 ? g_full : g_cur, CICFW_MOD_EV_ACTION, CICFW_HMI_POPUP_NO, 0);
        g_page_callback = 0;
    }
}

static int mod_popup(int slot, const CicFwHmiPopupV1 *p)
{
    if (!native_ok(slot, CICFW_HOST_CAP_HMI_POPUP))
        return -1;
    if (!p) {
        if (g_popup != 1)
            return -1;
        popup_close();
        return 0;
    }
    if (p->struct_size < sizeof *p || !p->yes)
        return -1;
    text_or_empty(CF_MODEL_SCREEN_FIRST+6, p->title);
    text_or_empty(CF_MODEL_SCREEN_FIRST+7, p->text);
    text_or_empty(CF_MODEL_SCREEN_FIRST+8, p->yes);
    text_or_empty(CF_MODEL_SCREEN_FIRST+9, p->no);
    (void)cf_hmi_set_visible(CF_COMP_POPUP_NO, p->no != 0);
    if (g_popup != 1) {
        g_popup_back = g_native_page == CF_STATE_SCREEN ? CF_EVENT_TO_SCREEN :
            g_native_page ? CF_EVENT_TO_NATIVE : CF_EVENT_TO_APPS;
        g_popup = 1;
        g_pending_event = CF_EVENT_TO_POPUP;
        skip_next_open();
        rlog("popup", "open pending");
    }
    return 0;
}

static void mod_message(int slot, const char *utf8)
{
    (void)slot;
    if (utf8)
        msg(utf8, 0);
    else
        g_msg[0] = 0;
}

static void mod_log(const char *a, const char *b)
{
    cf_log(a, "module:", b);
}

/* Producer only enqueues under a separate mutex; never takes g_mx or calls HMI.
 * Consumer runs via the same framework Runnable mechanism as menu polling. */
static void requests_poll(void)
{
    unsigned mask=cf_requests_take(), turns=cf_turns_take(), slot, synced;
    if (mask) {
        rt_lock();
        if (g_full>=0 && (mask&(1u<<(unsigned)g_full))) mod_leave(g_full);
        rt_unlock();
    }
    if (g_opening >= 0) {
        rt_lock();
        opening_poll();
        rt_unlock();
    }
    synced = turns != 0;
    for (slot = 0; turns; ++slot, turns >>= 1) {
        int shown;
        if (!(turns & 1u)) continue;
        rt_lock();
        shown = g_menu.page == CF_PAGE_MODULE && g_cur == (int)slot;
        g_page_callback = 1; /* BMW templates allowed, as in a select */
        cf_mod_event((int)slot, CF_MOD_EV_TURN, shown || (int)slot == g_opening, 0);
        g_page_callback = 0;
        if (shown)
            render();
        rt_unlock();
    }
    if (g_swap >= 0) {
        rt_lock();
        slot = (unsigned)g_swap;
        g_swap = -1;
        if (g_full >= 0 && g_full != (int)slot) swap_screen((int)slot);
        rt_unlock();
    }
    if (synced) { /* an app says which values of the car it uses once it has started */
        static unsigned last;
        unsigned now_mask;
        rt_lock();
        now_mask = cf_mod_data_mask();
        rt_unlock();
        if (now_mask != last) {
            last = now_mask;
            sync_data();
        }
    }
    cf_notice_poll(mono_ms());
    if (cf_requests_active()) cf_hmi_post(requests_poll,100u);
}

static CicFwStatus rt_attach(void *context, void *native_app)
{
    (void)context;
#ifdef CF_ROUTES
    if (route_count) {
        ++route_count;
        return CICFW_OK;
    }
#endif
#ifdef CF_ROUTES
    /* Keep the mapping of the BMW labels loaded at startup until reboot. */
    (void)route_target("R00");
#endif
    memset(&g_menu, 0, sizeof g_menu);
    g_menu.logging = cf_log_start();
    g_menu.installed = g_inst;
    g_menu.usb = g_usb;
    g_menu.framework_abi = CF_FRAMEWORK_ABI;
    if (cf_hmi_init(native_app) != 0) {
        rlog("attach", "HMI symbols missing");
        return CICFW_INCOMPATIBLE;
    }
    {
        CfModEnv env;
        memset(&env, 0, sizeof env);
        env.load = mod_load;
        env.refresh = mod_refresh;
        env.enter_fullscreen = mod_enter;
        env.leave_fullscreen = mod_leave;
        env.set_message = mod_message;
        env.log = mod_log;
        env.hmi_page = mod_page;
        env.hmi_screen = mod_screen;
        env.hmi_options = mod_options;
        env.hmi_popup = mod_popup;
        env.hmi_notice = cf_notice_send;
        env.hmi_form = mod_form;
        env.spawn_logged = cf_log_spawn;
        env.parcel_bytes = cf_hmi_parcel_bytes;
        env.native_app = native_app;
        env.gfx_library = CICFW_GFX_LIBRARY;
        env.startup = autostart;
        cf_requests_start();
        if (cf_hmi_post(requests_poll,100u)==0)
            env.request_leave_fullscreen=cf_request_leave;
        else
            cf_requests_stop();
        cf_mod_set_env(&env);
    }
    {
        CfAppEnv apps;
        apps.host_path = CF_APP_HOST;
        apps.spawn = cf_log_spawn_app;
        apps.turn = cf_request_turn;
        apps.logging = cf_log_enabled;
        apps.manage = manage;
        apps.language = bmw_language;
        cf_app_set_env(&apps);
    }
#ifdef CF_ROUTES
    route_count = 1;
    active_route = route_of(context);
    if (active_route == &legacy_route) {
        legacy_route.app = native_app;
        rlog("attach", "old bootstrap: reinstall CFW from USB");
    }
#endif
    load_language();
    g_menu.ninstalled = cf_scan_installed(CF_APPS, g_inst, CF_MAX_ENTRIES); /* for autostart() */
    rlog("attach", CF_VERSION_TEXT);
    return CICFW_OK;
}

static CicFwStatus rt_open(void *context)
{
    (void)context;
    rt_lock();
#ifdef CF_ROUTES
    if (active_route != route_of(context)) {
        if (g_full >= 0) {
            cf_mod_event(g_full, CICFW_MOD_EV_VISIBILITY, 0, 0);
            if (g_native_page) /* its page is gone: the next opening starts at its list */
                cf_mod_event(g_full, CICFW_MOD_EV_FOCUS, 1, 0);
            g_full = g_opening = g_swap = g_after = -1;
            g_entering = g_native_page = g_home = g_rows_from_home = 0;
        }
        g_popup = 0;
        active_route = route_of(context);
        cf_hmi_bind(active_route->app);
        if (cf_mod_data_mask()) cf_hmi_post(sync_data, 0);
        cf_mod_bind_app(active_route->app);
        g_caps = active_route->caps;
        cf_mod_set_capabilities(active_route->caps);
    }
    g_menu.target = route_target(active_route->target);
    rlog("route focus", *g_menu.target ? g_menu.target : "Apps");
#endif
    if (g_native_skip && (unsigned long)mono_ms() - g_enter_ms < CF_NATIVE_SKIP_MS &&
        (g_popup == 1 || (g_full >= 0 && g_native_page))) {
        g_native_skip = g_entering = 0;
        rlog("open", g_popup == 1 ? "ignored: opening popup" : "ignored: entering BMW state");
        rt_unlock();
        return CICFW_OK;
    }
    g_native_skip = 0;
    if (g_popup && g_menu.page == CF_PAGE_MODULE && g_cur >= 0 &&
        (g_full < 0 || g_native_page)) {
        /* The popup closed (answer or BACK): stay on the module list, page or screen. */
        popup_gone();
        if (g_full < 0)
            render();
        rt_unlock();
        return CICFW_OK;
    }
    g_popup = 0;
    if (g_full >= 0 && g_entering && (g_native_page ||
        cf_focus_startup_open(&g_focus, (unsigned long)mono_ms() - g_enter_ms))) {
        g_entering = 0;
        rlog("open", "ignored: entering module screen");
        rt_unlock();
        return CICFW_OK;
    }
    if (g_full >= 0 && !g_native_page && g_cam_state == 1 && cf_cam_keeps(&g_cam)) {
        /* The view left HmiMain on our menu page: cam_poll brings the overlay back after it. */
        cf_cam_page(&g_cam, 0);
        rlog("open", "ignored: camera view");
        rt_unlock();
        return CICFW_OK;
    }
    int shown_rows = 0;
    g_msg[0] = 0;
    const int fresh = g_full < 0;
    /* The user went elsewhere with MENU and comes back to the entry: the boxes again. After BACK its list stays. */
    const int again = !fresh && !g_focus.leaving && mono_ms() - (long)g_enter_ms > 3000L;
    const int home = g_home;
    g_home = 0;
    g_opening = g_swap = -1;
    if (g_full >= 0) {
        /* Vuelta desde la pantalla completa: seguir en la página del módulo. */
        int s = g_full;
        cf_mod_event(s, CICFW_MOD_EV_VISIBILITY, 0, 0);
        g_full = -1;
        g_native_page = 0;
        g_cur = s;
        g_menu.page = CF_PAGE_MODULE;
        cf_mod_event(s, CICFW_MOD_EV_FOCUS, 1, 0);
#ifdef CF_ROUTES
        if ((s == g_manager || home) && in_settings()) {
            g_menu.page = CF_PAGE_APPS;
            g_cur = -1;
        }
#else
        (void)home;
#endif
        if (g_after >= 0) { /* chosen in the boxes: its rows, here */
            g_cur = g_after;
            g_menu.page = CF_PAGE_MODULE;
            cf_mod_event(g_cur, CF_MOD_EV_OPENED, 0, 0);
            shown_rows = 1;
        }
        if (shown_rows || s == g_manager || home) g_rows_from_home = shown_rows;
        g_after = -1;
        rlog("focus", "return from module page");
    } else {
        g_menu.page = CF_PAGE_APPS;
        g_cur = -1;
        g_rows_from_home = 0;
    }
    if (!pending_id[0] && !g_logs_wait) read_status();
    if (g_auto_blocked && !g_msg[0])
        msg(CF_AUTO_BLOCKED_TEXT, 0);
#ifdef CF_ROUTES
    if (active_route == &legacy_route && !g_msg[0])
        msg("Instalaci\xc3\xb3n de CFW incompleta: vuelve a insertar el USB", 0);
#endif
    scan();
#ifdef CF_ROUTES
    open_direct_route();
    if ((fresh || (again && !shown_rows)) && in_settings())
        cf_hmi_post(enter_manager, 0);
#else
    (void)fresh; (void)again; (void)shown_rows;
#endif
    render();
    rt_unlock();
    return CICFW_OK;
}

static void rt_shutdown(void *context)
{
    (void)context;
#ifdef CF_ROUTES
    if (active_route == route_of(context)) {
        active_route = 0;
        g_menu.target = 0;
        cf_hmi_bind(0);
        cf_mod_bind_app(0);
    }
    if (--route_count) return;
#endif
    cf_requests_stop();
    cf_mod_shutdown_all();
    rlog("shutdown", 0);
}

static int32_t rt_dispatch(void *context, uint32_t kind, uint32_t id, const void *parcel)
{
    (void)context;
#ifdef CF_ROUTES
    if (kind == CICFW_EV_CAPABILITIES) {
        CfRoute *r = route_of(context);
        /* An older bootstrap has no hmi field and does not set the bit. */
        int notice = (id & CF_CAP_HMI_THREAD) && cf_notice_arm(r->hmi) == 0;
        id &= ~CF_CAP_HMI_THREAD;
        if (cf_hmi_has_marks()) id |= CICFW_HOST_CAP_HMI_FORM;
        if (notice)
            id |= CICFW_HOST_CAP_HMI_NOTICE | CICFW_HOST_CAP_HMI_NOTICE_FIXED;
        r->caps = id;
    }
    if (active_route != route_of(context)) return 0;
#endif
    if (kind == CICFW_EV_CAPABILITIES) {
        rt_lock();
        /* The bootstrap sends them right after the first open of an entry: repaint rows that
         * depend on them (template rows of a module drawn without capabilities). */
        int changed = g_caps != id;
        g_caps = id;
        cf_mod_set_capabilities(id); /* always: the first call also runs autostart */
        if (changed && g_menu.page == CF_PAGE_MODULE && g_full < 0)
            render();
        rt_unlock();
        return 1;
    }
    if (kind == CICFW_EV_KEY || kind == CICFW_EV_VISIBILITY) {
        int32_t r=0;
        if (kind == CICFW_EV_VISIBILITY) {
            char b[] = "id=? full=?";
            b[3] = id <= 9u ? (char)('0' + id) : '+';
            b[10] = g_full < 0 ? '-' : (g_full <= 9 ? (char)('0' + g_full) : '+');
            rlog("visibility", b);
        }
        rt_lock();
        if (kind == CICFW_EV_VISIBILITY && g_popup && g_native_page && g_full >= 0) {
            /* Page/screen under the popup: hidden while it opens, visible once it is gone. */
            if (id)
                popup_gone();
            rt_unlock();
            return 1;
        }
        if (kind == CICFW_EV_VISIBILITY && g_cam_state == 1) {
            long now = mono_ms();
            cf_cam_page(&g_cam, id);
            /* A "visible" inside or right after a camera view is not the user's: cam_poll decides. */
            if (id && cf_cam_hold(&g_cam, now)) {
                rt_unlock();
                rlog("visibility", "held: camera view");
                return 1;
            }
            cf_cam_visibility(&g_cam, id ? 1u : 0u, now);
        }
        if (kind == CICFW_EV_VISIBILITY && g_full >= 0)
            cf_focus_event(&g_focus, id ? 1u : 0u);
        if (kind == CICFW_EV_KEY && g_full >= 0 &&
            cf_focus_key(&g_focus, g_cam_state == 1 && cf_cam_hold(&g_cam, mono_ms()))) {
            /* The terminalUI is in front and sends keys, but its focus event never came back
             * (phone call): the first key brings the overlay back and is not the module's. */
            rlog("key", "overlay resumed: visible event missed");
            g_entering = 0;
            if (g_cam_state == 1)
                cf_cam_visibility(&g_cam, 1, mono_ms());
            r = cf_mod_event(g_full, CICFW_MOD_EV_VISIBILITY, 1, 0);
            rt_unlock();
            return r ? r : 1;
        }
        /* CIC may send visible before the same-route open during terminalUI entry. */
        if (kind == CICFW_EV_KEY || (kind == CICFW_EV_VISIBILITY &&
            (g_native_page ? id != 0 : id == 0)))
            g_entering = 0;
        if (g_full>=0)
            r=cf_mod_event(g_full,kind,id,parcel);
        rt_unlock();
        return r;
    }
    if (kind != CICFW_EV_ACTION || id != CF_ACTION_LIST) {
        /* Teclas del terminalUI (112) y demás IDs reservados: al módulo en pantalla. */
        int32_t r;
        rt_lock();
        if (kind == CICFW_EV_DATA_UPDATE && id == 238u) {
            unsigned char b[16];
            int bn = cf_hmi_parcel_bytes(parcel,b,sizeof b);
            unsigned v = 0;
            if (!cf_hmi_parcel_u32(parcel,&v) || v > 255u)
                v = cic_language(b,bn);
            if (v && v!=language) {
                char code[4];
                code[0]='0'+v/100;
                code[1]='0'+(v/10)%10;
                code[2]='0'+v%10;
                code[3]=0;
                language=v;
                rlog("mmi.language",code);
            } else if(!v) {
                /* Bytes crudos para ver el formato real (n=tamano del Parcel). */
                char hx[48]; int k, o = 0, m = bn < 0 ? 0 : (bn > 14 ? 14 : bn);
                hx[o++] = 'n'; hx[o++] = '0' + (bn < 0 ? 0 : bn % 10); hx[o++] = ':';
                for (k = 0; k < m; ++k) {
                    hx[o++] = "0123456789abcdef"[b[k] >> 4];
                    hx[o++] = "0123456789abcdef"[b[k] & 15];
                }
                hx[o] = 0;
                rlog("mmi.language unreadable",hx);
            }
        }
        g_page_callback = kind == CICFW_EV_ACTION;
        if (kind == CICFW_EV_ACTION && g_popup == 1 &&
            (id == CICFW_HMI_POPUP_YES || id == CICFW_HMI_POPUP_NO))
            popup_close(); /* the module may open another popup from this callback */
        if (kind == CICFW_EV_DATA_UPDATE)
            r = cf_mod_data(g_full >= 0 ? g_full : g_cur, id, parcel);
        else
            r = cf_mod_event(g_full >= 0 ? g_full : g_cur, kind, id, parcel);
        g_page_callback = 0;
        if (kind == CICFW_EV_DATA_UPDATE ? id == 238u : g_menu.page == CF_PAGE_MODULE)
            render();
        rt_unlock();
        return kind == CICFW_EV_DATA_UPDATE && id == 238u ? 1 : r;
    }
    rt_lock();
    if (g_menu.page == CF_PAGE_MODULE) {
        int result;
        g_page_callback = 1;
        result = cf_mod_select(g_cur, cf_hmi_parcel_row(parcel));
        g_page_callback = 0;
        if (result == CICFW_SEL_BACK) {
            if (g_native_page)
                mod_leave(g_cur);
            else {
                g_menu.page = CF_PAGE_APPS;
                g_cur = -1;
                scan();
#ifdef CF_ROUTES
                if (g_rows_from_home && in_settings()) cf_hmi_post(enter_manager, 0);
#endif
                g_rows_from_home = 0;
            }
        }
        render();
        rt_unlock();
        return 1;
    }
    {
        /* Seleccionar contra el estado que se pintó; después volver a leer. */
        CfCmd c = cf_menu_select(&g_menu, cf_hmi_parcel_row(parcel));
#ifdef CF_ROUTES
        if (c.kind == CF_CMD_INSTALL || c.kind == CF_CMD_REMOVE)
            rlog(c.kind == CF_CMD_INSTALL ? "settings install" : "settings remove",
                 c.kind == CF_CMD_INSTALL ? g_usb[c.index].p.id : g_inst[c.index].p.id);
#endif
        run_cmd(c);
        scan();
        if (g_menu.page == CF_PAGE_MANAGE) open_manager();
        if ((c.kind == CF_CMD_INSTALL || c.kind == CF_CMD_REMOVE) && g_pkg_pid > 0) {
            start_poll();
        }
        render();
    }
    rt_unlock();
    return 1;
}

static const CicFwRuntimeV1 g_runtime = {
    CICFW_RUNTIME_ABI_MAJOR, sizeof(CicFwRuntimeV1), CICFW_CAP_NONE,
    rt_attach, rt_open, rt_shutdown, rt_dispatch
};

const CicFwRuntimeV1 *cicfw_runtime_query(void) { return &g_runtime; }
