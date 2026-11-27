/* xsh_uiapp.c - abre una app del dashboard por su slug, desde la consola. */
#include <stdio.h>
#include <string.h>
#include <shell.h>
#include "lvgl/lvgl.h"
#include "ui/ui_apps.h"

shellcmd xsh_uiapp(int nargs, char *args[])
{
    lv_obj_t *v;

    if (nargs != 2)
    {
        printf("Uso: uiapp <slug>   (ej: uiapp seguridad)\n");
        return SHELL_ERROR;
    }
    v = ui_app_view(lv_scr_act(), args[1]);
    if (v == NULL)
    {
        fprintf(stderr, "uiapp: '%s' no existe\n", args[1]);
        return SHELL_ERROR;
    }
    lv_scr_load(v);
    return SHELL_OK;
}
