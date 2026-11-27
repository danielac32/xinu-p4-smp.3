/**
 * @file ui_apps.c
 *
 * Lista UNICA de apps del dashboard.  Cada entrada tiene slug (nombre del
 * HTML), icono LVGL y funcion de vista.  El dashboard y el despachador
 * usan esta misma lista, asi no hay que mantener dos listas sincronizadas.
 */
#include <stddef.h>
#include <string.h>
#include "lvgl/lvgl.h"
#include "ui_apps.h"
#include "apps_generated.h"

struct vista {
    const char *nombre;
    const char *icono;
    lv_obj_t *(*fn)(lv_obj_t *);
};

static const struct vista vistas[] = {
    {"2048",                LV_SYMBOL_PLUS,       app_2048},
    {"breakout",            LV_SYMBOL_PLAY,       app_breakout},
    {"calculadora-cientifica", LV_SYMBOL_SETTINGS, app_calculadora_cientifica},
    {"calculadora-graficadora", LV_SYMBOL_BARS,  app_calculadora_graficadora},
    {"camara",              LV_SYMBOL_IMAGE,     app_camara},
    {"chess",               LV_SYMBOL_HOME,      app_chess},
    {"clima",               LV_SYMBOL_TINT,      app_clima},
    {"flappy-bird",         LV_SYMBOL_UP,        app_flappy_bird},
    {"gestor-archivos",     LV_SYMBOL_DIRECTORY, app_gestor_archivos},
    {"grabadora-voz",       LV_SYMBOL_AUDIO,     app_grabadora_voz},
    {"notas",               LV_SYMBOL_EDIT,      app_notas},
    {"photos",              LV_SYMBOL_IMAGE,     app_photos},
    {"pong",                LV_SYMBOL_PLAY,      app_pong},
    {"reproductor-musica",  LV_SYMBOL_AUDIO,     app_reproductor_musica},
    {"seguridad",           LV_SYMBOL_OK,        app_seguridad},
    {"settings",            LV_SYMBOL_SETTINGS,  app_settings},
    {"sistema-solar",       LV_SYMBOL_LOOP,      app_sistema_solar},
    {"snake",               LV_SYMBOL_PLAY,      app_snake},
    {"supernova",           LV_SYMBOL_CHARGE,    app_supernova},
    {"system-monitor",      LV_SYMBOL_BARS,      app_system_monitor},
    {"tetris",              LV_SYMBOL_PLAY,      app_tetris},
    {"tictactoe",           LV_SYMBOL_OK,        app_tictactoe},
    {"tasas-cambio",        LV_SYMBOL_BARS,    app_tasas_cambio},
    {"wifi-redes",          LV_SYMBOL_WIFI,      app_wifi_redes},
};

#define VISTAS_N (sizeof(vistas) / sizeof(vistas[0]))

const char *ui_app_name(int idx)
{
    return (idx >= 0 && idx < (int)VISTAS_N) ? vistas[idx].nombre : NULL;
}

const char *ui_app_icon(int idx)
{
    return (idx >= 0 && idx < (int)VISTAS_N) ? vistas[idx].icono : NULL;
}

/* Busca por nombre (slug del HTML).  Devuelve NULL si no existe. */
lv_obj_t *ui_app_view(lv_obj_t *parent, const char *nombre)
{
    if (!nombre) return NULL;
    for (int i = 0; i < (int)VISTAS_N; i++)
        if (strcmp(nombre, vistas[i].nombre) == 0)
            return vistas[i].fn(parent);
    return NULL;
}

/* Numero de apps en la lista unica. */
int ui_app_count(void)
{
    return (int)VISTAS_N;
}