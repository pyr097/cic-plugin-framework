/* One built-in module per installed app (type=app): it starts cicfw-app, watches it and carries
 * messages between it and the HMI. Compiled into runtime.so. */
#ifndef CF_APP_SUPERVISOR_H
#define CF_APP_SUPERVISOR_H
#include "cicfw/module.h"
#include "app/wire.h"

/* Event sent by the runtime on the HMI thread after cf_app_env.turn(): HMI calls are allowed.
 * id = 1 when the module is the one on the BMW screen. */
#define CF_MOD_EV_TURN 0x100u
#define CF_MOD_EV_OPENED 0x102u /* the user opened its entry */

typedef struct CfAppEnv {
    const char *host_path;                 /* the cicfw-app executable */
    /* in/out become descriptors 0 and 3 of the child. Waitable pid or -1. */
    int (*spawn)(const char *id, const char *path, char *const argv[], int in, int out);
    void (*turn)(int slot);                /* any thread: asks for a CF_MOD_EV_TURN */
    int (*logging)(void);                  /* any thread: 1 while apps write to their log files */
    /* HMI thread. Runs cmd (0 = refresh) and lists the apps; returns the records written. */
    int (*manage)(unsigned cmd, const char *id, CfAppMsg *out, int max);
    unsigned (*language)(void);            /* any thread: CF_LANG_* of CFW; for texts that BMW draws; NULL = by the CIC */
} CfAppEnv;

void cf_app_set_env(const CfAppEnv *env);

/* Descriptor for the module in that slot, to be passed to init at once. dir and name are copied.
 * HMI thread, under the runtime lock. */
/* HMI thread. State of the app in that slot: */
#define CF_APP_RUNNING 1u
#define CF_APP_CRASHED 2u /* it has failed at least once since it was loaded */
#define CF_APP_ANSWERS 4u /* it has started */
unsigned cf_app_state(int slot);

/* HMI thread. The user chose the app in the boxes of CFW. 1 = it has a screen and no rows: enter it now. 0 = it was asked
 * to show its screen and will do so itself. -1 = it runs and has no screen: only rows for the BMW list. */
int cf_app_show(int slot);

/* HMI thread. 1: the apps loaded from now on are started by CFW, not by the user. */
void cf_app_at_boot(int on);

const CicFwModuleV1 *cf_app_module(int slot, const char *id, const char *name, int autostart);

#endif
