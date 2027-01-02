/* The boxes of CFW: opening an app from them and coming back, without the car. The real runtime.c and modules.c, with the
 * HMI and the apps played here. argv[1]: an empty folder that stands for /mnt/hbdebug/cicfw. */
#define _GNU_SOURCE
#include "runtime/runtime.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/* ---- HMI ---- */
static unsigned triggered;
static void (*posted[16])(void);
static int nposted;
int cf_hmi_init(void *a) { (void)a; return 0; }
void cf_hmi_bind(void *a) { (void)a; }
int cf_hmi_has_marks(void) { return 0; }
static char last_rows[CF_ROWS_MAX][CF_ROW_MAX];
int cf_hmi_set_rows(unsigned m, char r[][CF_ROW_MAX], const unsigned char *k, int n) { (void)m; (void)k; memcpy(last_rows, r, (size_t)n * CF_ROW_MAX); return 0; }
int cf_hmi_set_bool(unsigned m, int v) { (void)m; (void)v; return 0; }
void cf_hmi_set_text(unsigned m, const char *t) { (void)m; (void)t; }
int cf_hmi_set_visible(unsigned c, int v) { (void)c; (void)v; return 0; }
void cf_hmi_trigger(unsigned e) { triggered = e; }
int cf_hmi_parcel_row(const void *p) { return *(const int *)p; }
int cf_hmi_parcel_u32(const void *p, unsigned *v) { (void)p; (void)v; return 0; }
int cf_hmi_subscribe(unsigned m) { (void)m; return 0; }
int cf_hmi_parcel_bytes(const void *p, unsigned char *b, unsigned c) { (void)p; (void)b; (void)c; return -1; }
int cf_hmi_post(void (*f)(void), unsigned ms) { (void)ms; if (f != requests_poll && f != poll_pkg && f != cam_poll) posted[nposted++] = f; return 0; }
int cf_notice_arm(void *p) { (void)p; return -1; }
int cf_notice_send(int s, const CicFwNoticeV1 *n) { (void)s; (void)n; return 0; }
void cf_notice_poll(long n) { (void)n; }
int cf_log_start(void) { return 0; }
int cf_log_set(int e) { (void)e; return 0; }
int cf_log_enabled(void) { return 0; }
void cf_log(const char *i, const char *e, const char *d) { (void)i; if (getenv("SAY")) printf("   %s %s\n", e, d ? d : ""); }
int cf_log_spawn(const char *i, const char *p, char *const a[]) { (void)i; (void)p; (void)a; return -1; }
int cf_log_spawn_app(const char *i, const char *p, char *const a[], int in, int out) { (void)i; (void)p; (void)a; (void)in; (void)out; return -1; }
int cf_log_paths(const char *i, char *d, unsigned ds, char *f, unsigned fs) { (void)i; (void)d; (void)ds; (void)f; (void)fs; return -1; }
int spawnl(int m, const char *p, const char *a, ...) { (void)m; (void)p; (void)a; return -1; }
int sysmgr_reboot(void) { return 0; }

/* ---- apps ---- */
enum { MAX = 16 };
static struct Fake { char id[32]; const CicFwHostV1 *host; int boot, visible, running, answers, rows, screen, opened, in_call; } app[MAX];
static CicFwModuleV1 desc[MAX];
static int at_boot;
static CfAppEnv env_;
static struct { char id[32]; int slot; } next;
static struct Fake *fake(const char *id) { int i; for (i = 0; i < MAX; ++i) if (!strcmp(app[i].id, id)) return &app[i]; assert(!id); return 0; }
static int f_init(const CicFwHostV1 *h, void **self)
{
    struct Fake *f = &app[next.slot];
    memset(f, 0, sizeof *f);
    strcpy(f->id, next.id);
    f->host = h; f->boot = at_boot; f->running = 1; f->screen = strcmp(next.id, "rows-app") != 0;
    f->answers = at_boot; /* in the test, one started in the background is ready at once */
    *self = f;
    return 0;
}
static void f_down(void *s) { ((struct Fake *)s)->running = 0; }
static int f_rows(void *s, char r[][CICFW_ROW_MAX], int n) { (void)n; strcpy(r[0], ((struct Fake *)s)->id); return 1; }
static int f_select(void *s, int row) { struct Fake *f = s; (void)row; if (!strcmp(f->id, "cfw-manager")) f->host->enter_fullscreen(f->host->ctx); return CICFW_SEL_STAY; }
static int32_t f_event(void *s, uint32_t kind, uint32_t id, const void *p)
{
    struct Fake *f = s;
    (void)p;
    assert(!f->in_call); /* the real one has a lock that is not recursive */
    f->in_call = 1;
    if (kind == CICFW_MOD_EV_VISIBILITY) f->visible = (int)id;
    if (kind == CF_MOD_EV_OPENED) ++f->opened;
    if (kind == CF_MOD_EV_TURN && f->screen && f->answers == 2) { f->answers = 1; if (id) f->host->enter_fullscreen(f->host->ctx); }
    if (kind == CF_MOD_EV_TURN && !strcmp(f->id, "cfw-manager") && id) {
        static CfAppMsg out[64];
        extern char want[]; extern unsigned want_cmd, state_bits;
        int n;
        if (want_cmd) { n = env_.manage(want_cmd, want, out, 64); want_cmd = 0; state_bits = out[n - 1].c; }
    }
    f->in_call = 0;
    return kind == CICFW_MOD_EV_BACK_POLICY ? 0 : 1;
}
char want[32]; unsigned want_cmd, state_bits;
void cf_app_set_env(const CfAppEnv *e) { env_ = *e; }
void cf_app_at_boot(int on) { at_boot = on; }
unsigned cf_app_state(int s) { return (app[s].running ? CF_APP_RUNNING : 0u) | (app[s].answers ? CF_APP_ANSWERS : 0u); }
int cf_app_show(int s) { if (!app[s].answers) return 0; if (!app[s].screen) return -1; ++app[s].opened; app[s].answers = 2; return 0; }
const CicFwModuleV1 *cf_app_module(int slot, const char *id, const char *name, int autostart)
{
    (void)name; (void)autostart;
    next.slot = slot; strcpy(next.id, id);
    desc[slot].abi_major = CICFW_MODULE_ABI_MAJOR; desc[slot].struct_size = sizeof(CicFwModuleV1);
    desc[slot].init = f_init; desc[slot].shutdown = f_down; desc[slot].rows = f_rows; desc[slot].select = f_select; desc[slot].event = f_event;
    return &desc[slot];
}

/* ---- the user and the CIC ---- */
static CfRoute route = {CF_ROUTE_MAGIC, &route, "@settings", 0, 0};
static void posts(void) { int i, n = nposted; void (*f[16])(void); memcpy(f, posted, sizeof f); nposted = 0; for (i = 0; i < n; ++i) f[i](); }
static void poll(void) { cf_request_turn(g_manager); requests_poll(); }
static void screen(int on) { rt_dispatch(&route, CICFW_EV_VISIBILITY, (uint32_t)on, 0); }
static void ask(unsigned cmd, const char *id) { want_cmd = cmd; strcpy(want, id); poll(); }
static void boxes_open(void) /* Settings > CFW */
{
    rt_open(&route); posts();
    assert(g_full == g_manager && triggered == CF_EVENT_TO_TERMINAL);
    screen(1);
    fake("cfw-manager")->answers = 1;
    assert(fake("cfw-manager")->visible);
    triggered = 0;
}
static void put(const char *id, const char *ini)
{
    char p[300]; FILE *f;
    snprintf(p, sizeof p, "mkdir -p %s/apps/%s/1", CF_ROOT, id); assert(!system(p));
    snprintf(p, sizeof p, "%s/apps/%s/active", CF_ROOT, id); f = fopen(p, "w"); fputs("1\n", f); fclose(f);
    snprintf(p, sizeof p, "%s/apps/%s/1/plugin.ini", CF_ROOT, id); f = fopen(p, "w");
    fprintf(f, "[plugin]\nid=%s\nname=%s\nversion=1\n%s", id, id, ini); fclose(f);
}

int main(void)
{
    struct Fake *m;
    put("n57-monitor", "type=app\nmin_framework=101\n");
    put("n57-diagnostics", "type=app\nmin_framework=101\nwith=n57-monitor\n");
    put("rows-app", "type=app\nmin_framework=7\n");
    put("too-new", "type=app\nmin_framework=102\n");
    assert(rt_attach(&route, &route) == CICFW_OK);
    rt_dispatch(&route, CICFW_EV_CAPABILITIES, 0, 0);
    boxes_open();
    m = fake("cfw-manager");

    /* An app that has to start first: the boxes stay until it asks for its screen. What works behind it starts too. */
    ask(CF_CMD_OPEN, "n57-monitor");
    assert((state_bits & 32u) && !(state_bits & 64u) && m->visible && g_full == g_manager);
    assert(fake("n57-diagnostics")->boot && !fake("n57-monitor")->boot);
    poll(); assert(m->visible);
    fake("n57-monitor")->answers = 2;
    cf_request_turn(cf_mod_find("n57-monitor")); requests_poll();
    assert(!m->visible && fake("n57-monitor")->visible && g_full == cf_mod_find("n57-monitor") && !triggered); /* no BMW menu in between */
    /* Its BACK brings the boxes back. */
    cf_request_leave(g_full); requests_poll();
    assert(m->visible && !fake("n57-monitor")->visible && g_full == g_manager && !triggered);
    /* Running already, and started in the background. */
    ask(CF_CMD_OPEN, "n57-diagnostics");
    cf_request_turn(cf_mod_find("n57-diagnostics")); requests_poll();
    assert(fake("n57-diagnostics")->visible && !m->visible);
    /* The camera comes over it: BACK from the app meanwhile shows nothing until the view has gone. */
    screen(0); assert(!fake("n57-diagnostics")->visible);
    cf_request_leave(g_full); requests_poll();
    assert(g_full == g_manager && !m->visible);
    screen(1); assert(m->visible);

    /* Refused: another level of CFW, unknown. */
    ask(CF_CMD_OPEN, "too-new"); assert((state_bits & 64u) && !(state_bits & 32u) && m->visible);
    ask(CF_CMD_OPEN, "nothing"); assert(state_bits & 64u);
    /* It never starts: told after a while. */
    ask(CF_CMD_OPEN, "rows-app"); assert(state_bits & 32u);
    fake("rows-app")->running = 0; g_opening_ms -= 3000; poll();
    assert(g_opening < 0 && g_open_failed && m->visible);
    /* It only has rows: the boxes close and the BMW list shows them; its Back opens the boxes again. */
    fake("rows-app")->running = fake("rows-app")->answers = 1;
    ask(CF_CMD_OPEN, "rows-app"); poll(); poll();
    assert(triggered == CF_EVENT_TO_APPS);
    screen(0); rt_open(&route); posts();
    assert(g_full < 0 && g_cur == cf_mod_find("rows-app") && !strcmp(last_rows[0], "rows-app") && fake("rows-app")->opened);
    { int row = 1; rt_dispatch(&route, CICFW_EV_ACTION, CF_ACTION_LIST, &row); }
    posts(); screen(1);
    assert(g_full == g_manager && m->visible);

    /* BACK from the boxes: the BMW list of CFW stays. MENU while an app is there, then CFW again: the boxes. */
    triggered = 0;
    cf_request_leave(g_manager); requests_poll(); assert(triggered == CF_EVENT_TO_APPS);
    screen(0); rt_open(&route); posts();
    assert(g_full < 0 && g_menu.page == CF_PAGE_APPS);
    boxes_open();
    ask(CF_CMD_OPEN, "n57-monitor"); cf_request_turn(cf_mod_find("n57-monitor")); requests_poll();
    assert(fake("n57-monitor")->visible);
    screen(0); g_enter_ms -= 5000;
    rt_open(&route); posts(); screen(1);
    assert(g_full == g_manager && m->visible && !fake("n57-monitor")->visible && !g_home);
    puts("home OK");
    return 0;
}
