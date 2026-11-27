/*
 * berry_glue.c — arranque de un script Berry desde una hebra del kernel.
 *
 * Crea una VM, registra los natives lv_* y deja que el dashboard importe
 * apps desde /apps.  No se mete en main.c: lo lanza el comando de shell.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <kernel.h>
#include <stdio.h>
#include <string.h>

#include "berry.h"

extern void berry_lvgl_register(bvm *vm);
extern void berry_lvgl_reset(void);
extern void berry_data_register(bvm *vm);
extern void berry_lvobj_register(bvm *vm);

int berry_run_path(const char *path)
{
    bvm *vm;
    int rc;

    if (path == NULL || path[0] == 0)
        return SYSERR;

    vm = be_vm_new();
    if (vm == NULL)
    {
        printf("[berry] sin memoria para la VM\r\n");
        return SYSERR;
    }

    berry_lvgl_reset();
    berry_lvgl_register(vm);
    berry_data_register(vm);
    berry_lvobj_register(vm);
    be_module_path_set(vm, "/apps");
    be_module_path_set(vm, "/");

    if (be_loadfile(vm, path) != 0)
    {
        printf("[berry] no se pudo cargar %s\r\n", path);
        be_vm_delete(vm);
        return SYSERR;
    }

    rc = be_pcall(vm, 0);
    if (rc != 0)
        printf("[berry] error ejecutando %s (rc=%d): %s\r\n",
               path, rc, be_tostring(vm, -1));
    be_vm_delete(vm);
    return (rc == 0) ? OK : SYSERR;
}

thread berryTask(char *path)
{
    return berry_run_path(path);
}
