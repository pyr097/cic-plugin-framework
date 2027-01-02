/*
 * Descriptor plugin.ini (docs/develop/plugins.md). C89, sin dependencias ni memoria dinámica.
 */
#ifndef CICFW_PLUGIN_INI_H
#define CICFW_PLUGIN_INI_H

#define CF_ID_MAX      32  /* id: 1..31 [a-z0-9-] */
#define CF_NAME_MAX    32  /* name: 1..31 */
#define CF_VERSION_MAX 16  /* version: 1..15 [A-Za-z0-9._-] */
#define CF_CMD_MAX     96  /* exec / lib */
#define CF_INI_MAX   2048  /* tamaño máximo del archivo */

#define CF_TYPE_EXEC   0
#define CF_TYPE_NATIVE 1
#define CF_TYPE_APP    2 /* app.so in its own process (include/cicfw/app.h) */

/* Resultado de cf_ini_parse. */
#define CF_INI_OK           0
#define CF_INI_TOO_BIG     -1
#define CF_INI_NO_SECTION  -2
#define CF_INI_BAD_ID      -3
#define CF_INI_BAD_NAME    -4
#define CF_INI_BAD_VERSION -5
#define CF_INI_BAD_TYPE    -6
#define CF_INI_NO_ENTRY    -7 /* falta exec (exec) o lib (native) */
#define CF_INI_BAD_ENTRY   -8 /* ruta absoluta o con ".." */
#define CF_INI_BAD_MINFW   -9
#define CF_INI_BAD_AUTOSTART -10 /* autostart distinto de 0/1, o en exec */

typedef struct CfPlugin {
    char id[CF_ID_MAX];
    char name[CF_NAME_MAX];
    char version[CF_VERSION_MAX];
    int type;                  /* CF_TYPE_* */
    char entry[CF_CMD_MAX];    /* exec= o lib= según type; app: app.so */
    unsigned min_framework;    /* 0 si no se indica */
    char with[CF_ID_MAX];      /* app: started in the background when the user opens that one; empty = never */
    int autostart;             /* native y app: cargar al arrancar HmiMain (autostart=1) */
} CfPlugin;

/* Analiza len bytes (no necesita terminador). Rellena out solo si devuelve CF_INI_OK. */
int cf_ini_parse(const char *buf, unsigned len, CfPlugin *out);

/* 1 = this CFW has what min_framework asks for. Up to 99 it is the level of the original CFW (framework_abi); from 101 on,
 * 100 + the level of this fork: an app that needs something only this fork has, which the original then does not open. */
/* 1: cfw_car_service, data=, with= and the boxes of CFW (0.12.7 Release 5). 2: more reads and service functions, see
 * docs/develop/moip-api.md (Release 6). */
#define CF_FORK_LEVEL 2u
int cf_fw_enough(unsigned min_framework, unsigned framework_abi);

/* 1 si s es un id válido. */
int cf_id_valid(const char *s);

#endif
