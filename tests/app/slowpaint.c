/* The watchdog must not mistake a present blocked at boot for a hang: drives the real supervisor and the
 * real cicfw-app with examples/app-demo while the fake graphics blocks the first present for seconds.
 *   slowpaint <cicfw-app> <app dir> [hide]   exit code = failed checks
 * hide: the app has to leave the screen while it is blocked, as for the camera, and is ended after 8 s.
 * By tdottlaps; hide is of this fork.
 * Unlike harness.c, supervisor.c is compiled WITHOUT a CF_APP_HANG_MS override: the production default decides. */
#include "app/supervisor.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __QNXNTO__
#include <spawn.h>
#endif

static int failed, spawns, last_pid;
static pthread_mutex_t state_lock = PTHREAD_MUTEX_INITIALIZER;
static int turn_wanted, leave_wanted, visible, notices, enters;
static const CicFwModuleV1 *module;
static void *self;
static CicFwHostV1 host;
static volatile int logging = 1;

static unsigned ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned)t.tv_sec * 1000u + (unsigned)(t.tv_nsec / 1000000L);
}

static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    fflush(stdout);
    if (!ok) ++failed;
}

static void h_none(void *c) { (void)c; }
static void h_enter(void *c) { (void)c; ++enters; }
static void h_leave(void *c) { (void)c; pthread_mutex_lock(&state_lock); leave_wanted = 1; pthread_mutex_unlock(&state_lock); }
static void h_message(void *c, const char *t) { (void)c; (void)t; }
static void h_log(void *c, const char *t) { (void)c; printf("     log: %s\n", t); }
static int h_parcel(void *c, const void *p, unsigned char *b, unsigned cap)
{ (void)c; memcpy(b, p, cap < 6 ? cap : 6); return 6; }
static int h_page(void *c, const CicFwHmiPageV1 *p) { (void)c; (void)p; return 0; }
static int h_notice(void *c, const CicFwNoticeV1 *n)
{
    (void)c;
    if (n->ms != CICFW_NOTICE_FIXED && !strcmp(n->text, "Hello from an isolated app")) ++notices;
    return 0;
}

static int spawn_app(const char *id, const char *path, char *const argv[], int in, int out)
{
    int pid;
    (void)id;
    ++spawns;
#ifdef __QNXNTO__
    {
        int map[4];
        struct inheritance how;
        memset(&how, 0, sizeof how);
        how.flags = SPAWN_EXPLICIT_SCHED | SPAWN_SETSIGMASK;
        how.policy = SCHED_RR;
        how.param.sched_priority = 10;
        map[0] = in; map[1] = 1; map[2] = 2; map[3] = out;
        pid = spawn(path, 4, map, &how, argv, NULL);
    }
#else
    pid = fork();
    if (!pid) { dup2(in, 0); dup2(out, 3); execv(path, argv); _exit(127); }
#endif
    last_pid = pid;
    return pid;
}
static int is_logging(void) { return logging; }
static void ask_turn(int slot) { (void)slot; pthread_mutex_lock(&state_lock); turn_wanted = 1; pthread_mutex_unlock(&state_lock); }

static void event(uint32_t kind, uint32_t id, const void *p) { module->event(self, kind, id, p); }
static void show(int on) { visible = on; event(CICFW_MOD_EV_VISIBILITY, (uint32_t)on, 0); }

static void poll_hmi(void)
{
    int turn, leave;
    pthread_mutex_lock(&state_lock);
    turn = turn_wanted; leave = leave_wanted;
    turn_wanted = leave_wanted = 0;
    pthread_mutex_unlock(&state_lock);
    if (turn) event(CF_MOD_EV_TURN, 1, 0);
    if (leave && visible) show(0);
    if (enters && !visible) { show(1); enters = 0; }
    usleep(20000);
}
static void pump(unsigned n) { unsigned t = ms(); while (ms() - t < n) poll_hmi(); }

static int row_is(int row, const char *text)
{
    char rows[CICFW_ROWS_MAX][CICFW_ROW_MAX];
    int n = module->rows(self, rows, CICFW_ROWS_MAX);
    return row < n && !strncmp(rows[row], text, strlen(text));
}
static int wait_row(int row, const char *text, unsigned limit)
{
    unsigned t = ms();
    while (ms() - t < limit) { poll_hmi(); if (row_is(row, text)) return 1; }
    return 0;
}
static int wait_int(const int *v, int value, unsigned limit)
{
    unsigned t = ms();
    while (ms() - t < limit) { poll_hmi(); if (*v == value) return 1; }
    return 0;
}
static void pick(int row) { module->select(self, row); }
static void key(unsigned k)
{
    CicFwKeyEventV1 e;
    e.struct_size = sizeof e; e.key = k; e.steps = 1; e.pressed = 1;
    event(CICFW_MOD_EV_KEY, k, &e);
}

int main(int argc, char **argv)
{
    CfAppEnv env;
    int pid;
    unsigned slow_ms, margin;
    if (argc != 3 && argc != 4) return 99;
    setvbuf(stdout, 0, _IOLBF, 0);
    slow_ms = (unsigned)atol(getenv("CFW_FAKE_GFX_SLOW_MS") ? getenv("CFW_FAKE_GFX_SLOW_MS") : "0");
    if (!slow_ms) { check(0, "CFW_FAKE_GFX_SLOW_MS not set"); return 1; }
    env.host_path = argv[1]; env.spawn = spawn_app; env.turn = ask_turn; env.logging = is_logging;
    cf_app_set_env(&env);
    memset(&host, 0, sizeof host);
    host.abi_major = 1; host.struct_size = sizeof host; host.dir = argv[2];
    host.refresh = h_none; host.enter_fullscreen = h_enter; host.leave_fullscreen = h_none;
    host.request_leave_fullscreen = h_leave; host.set_message = h_message; host.log = h_log;
    host.capabilities = 196; host.parcel_bytes = h_parcel; host.hmi_page = h_page; host.hmi_notice = h_notice;
    module = cf_app_module(0, "app-demo", "Isolated Demo", 0);
    if (module->init(&host, &self)) { check(0, "init"); return 1; }

    check(wait_row(0, "Open the screen", 20000), "starts and sends its rows");
    if (failed) return failed;
    pick(0); check(wait_int(&visible, 1, 3000), "full screen");
    pid = last_pid;
    if (argc == 4) {
        unsigned t;
        pump(1000);
        t = ms(); show(0);
        while (ms() - t < 12000 && kill(pid, 0) == 0) poll_hmi();
        t = ms() - t;
        check(kill(pid, 0) != 0 && t > 5000 && t < 10000, "blocked when it has to leave: ended after 8 s");
        module->shutdown(self);
        printf("RESULT %d failed\n", failed);
        return failed;
    }
    /* The first present now blocks for slow_ms: at boot the GF mutex and the CPU belong to HmiMain.
     * Wait for it to finish plus a margin; an 8 s watchdog would have killed the app in the middle. */
    margin = slow_ms / 2u < 4000u ? 4000u : slow_ms / 2u;
    pump(slow_ms + margin);
    check(kill(pid, 0) == 0, "survives a present blocked like at boot");
    check(spawns == 1, "the watchdog never fired");
    key(CICFW_KEY_PUSH); check(wait_int(&notices, 1, 4000), "keys reach the app straight after");
    module->shutdown(self);
    pump(500);
    printf("RESULT %d failed\n", failed);
    return failed;
}
