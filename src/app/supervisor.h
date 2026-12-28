/* One built-in module per installed app (type=app): it starts cicfw-app, watches it and carries
 * messages between it and the HMI. Compiled into runtime.so. */
#ifndef CF_APP_SUPERVISOR_H
#define CF_APP_SUPERVISOR_H
#include "cicfw/module.h"
#include "app/wire.h"

/* Event sent by the runtime on the HMI thread after cf_app_env.turn(): HMI calls are allowed.
 * id = 1 when the module is the one on the BMW screen. */
#define CF_MOD_EV_TURN 0x100u

typedef struct CfAppEnv {
    const char *host_path;                 /* the cicfw-app executable */
    /* in/out become descriptors 0 and 3 of the child. Waitable pid or -1. */
    int (*spawn)(const char *id, const char *path, char *const argv[], int in, int out);
    void (*turn)(int slot);                /* any thread: asks for a CF_MOD_EV_TURN */
    int (*logging)(void);                  /* any thread: 1 while apps write to their log files */
    /* HMI thread. Runs cmd (0 = refresh) and lists the apps; returns the records written. */
    int (*manage)(unsigned cmd, const char *id, CfAppMsg *out, int max);
    unsigned (*language)(void);            /* any thread: CF_LANG_* of CFW; NULL = by the CIC */
} CfAppEnv;

void cf_app_set_env(const CfAppEnv *env);

/* Descriptor for the module in that slot, to be passed to init at once. dir and name are copied.
 * HMI thread, under the runtime lock. */
const CicFwModuleV1 *cf_app_module(int slot, const char *id, const char *name, int autostart);

#endif
