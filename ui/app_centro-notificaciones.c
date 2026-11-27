/* =====================================================================
 * app_centro-notificaciones.c — vista fiel a centro-notificaciones.html.
 * Ocho accesos rapidos en 2x4, dos deslizadores, cabecera "Recientes"
 * y las tres notificaciones (OTA, Calendario, IoT) con sus botones.
 * Los accesos se encienden/apagan, los deslizadores cambian su valor,
 * "Limpiar todo" y los botones de cada aviso lo descartan de verdad.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_BG1    0x0F172AUL
#define C_BG2    0x0B1220UL
#define C_BAR_BD 0x2A3444UL
#define C_TEXTO  0xEAF2FFUL
#define C_MUTED  0x9FB3D1UL
#define C_TIME   0x6B7F99UL
#define C_ACC    0x4DA3FFUL
#define C_ACC2   0x93C5FDUL
#define C_CAS    0x202B3DUL
#define C_CAS_BD 0x2A3649UL
#define C_ON     0x1C3A5FUL
#define C_ON_BD  0x356BA8UL
#define C_SLIDER 0x2A3444UL
#define C_TARJ   0x1A2436UL
#define C_TARJ_BD 0x242F42UL
#define C_ICON   0x2D5A8AUL
#define C_CHIP   0x2A3444UL
#define C_CHIP_TX 0xD9E7FFUL

#define SW 69
#define SH 56

typedef struct {
    int on[8];
    int brillo, volumen, nuevas;
    lv_obj_t *q[8], *qi[8];
    lv_obj_t *fill[2];
    lv_obj_t *card[3], *nubes;
    lv_obj_t *limpiar;
} notif;
static notif *g_not;

static void limpio(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static lv_obj_t *lbl(lv_obj_t *p, int x, int y, const char *t,
                     uint32_t c, const lv_font_t *f)
{
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

static void pintar_quick(notif *s, int i)
{
    lv_obj_set_style_bg_color(s->q[i],
        lv_color_hex(s->on[i] ? C_ON : C_CAS), 0);
    lv_obj_set_style_border_color(s->q[i],
        lv_color_hex(s->on[i] ? C_ON_BD : C_CAS_BD), 0);
    lv_obj_set_style_text_color(s->qi[i],
        lv_color_hex(s->on[i] ? C_ACC2 : C_MUTED), 0);
}

static void quick_event(lv_event_t *e)
{
    notif *s = g_not;
    if (!s) return;
    int i = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    s->on[i] = !s->on[i];
    pintar_quick(s, i);
}

static void slider_event(lv_event_t *e)
{
    notif *s = g_not;
    if (!s) return;
    int i = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    lv_indev_t *in = lv_event_get_indev(e);
    if (!in) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    lv_area_t a;
    lv_obj_t *barra = lv_obj_get_child(lv_event_get_target(e), 1);
    lv_obj_get_coords(barra, &a);
    int w = a.x2 - a.x1;
    int pct = (w > 0) ? (p.x - a.x1) * 100 / w : 0;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    if (i == 0) s->brillo = pct;
    else s->volumen = pct;
    lv_obj_set_width(s->fill[i], w * pct / 100);
}

static void recuento(notif *s)
{
    char b[24];
    snprintf(b, sizeof b, "%d nuevas", s->nuevas);
    lv_label_set_text(s->nubes, b);
}

static void descartar(notif *s, int i)
{
    if (i >= 0 && i < 3 && s->card[i]) {
        if (!lv_obj_has_flag(s->card[i], LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_add_flag(s->card[i], LV_OBJ_FLAG_HIDDEN);
            if (s->nuevas > 0) s->nuevas--;
            recuento(s);
        }
    }
}

static void accion_event(lv_event_t *e)
{
    notif *s = g_not;
    if (!s) return;
    descartar(s, (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e)));
}

static void limpiar_event(lv_event_t *e)
{
    notif *s = g_not;
    (void)e;
    if (!s) return;
    for (int i = 0; i < 3; i++) descartar(s, i);
}

static lv_obj_t *chip(lv_obj_t *padre, int x, int y, int w, const char *t,
                      lv_event_cb_t cb, void *ud)
{
    lv_obj_t *b = lv_btn_create(padre);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, 16);
    limpio(b);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(C_CHIP), 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(C_CHIP_TX), 0);
    lv_obj_center(l);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    return b;
}

lv_obj_t *app_centro_notificaciones(lv_obj_t *parent)
{
    notif *s = (notif *)malloc(sizeof(notif));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_not = s;
    s->on[0] = s->on[1] = s->on[3] = s->on[5] = 1;
    s->brillo = 70;
    s->volumen = 45;
    s->nuevas = 3;

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    limpio(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_BG1), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);

    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    limpio(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 10, "Notificaciones", C_TEXTO, NULL);
    s->limpiar = lv_btn_create(bar);
    lv_obj_set_pos(s->limpiar, 224, 6);
    lv_obj_set_size(s->limpiar, 86, 22);
    limpio(s->limpiar);
    lv_obj_set_style_bg_opa(s->limpiar, LV_OPA_TRANSP, 0);
    lv_obj_t *lc = lv_label_create(s->limpiar);
    lv_label_set_text(lc, "Limpiar todo");
    lv_obj_set_style_text_font(lc, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(lc, lv_color_hex(C_MUTED), 0);
    lv_obj_center(lc);
    lv_obj_clear_flag(lc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s->limpiar, limpiar_event, LV_EVENT_CLICKED, NULL);

    /* accesos rapidos 4x2 */
    static const char *ico[] = {
        LV_SYMBOL_WIFI, LV_SYMBOL_BLUETOOTH, "AIR", LV_SYMBOL_BELL,
        "L", LV_SYMBOL_LOOP, LV_SYMBOL_MUTE, LV_SYMBOL_BARS
    };
    static const char *nom[] = {
        "Wi-Fi", "BT", "Avion", "Alertas",
        "Linterna", "Sync", "DND", "Hotspot"
    };
    for (int i = 0; i < 8; i++) {
        int r = i / 4, c = i % 4;
        lv_obj_t *q = lv_btn_create(v);
        lv_obj_set_pos(q, 10 + c * 77, 42 + r * 62);
        lv_obj_set_size(q, SW, SH);
        limpio(q);
        lv_obj_set_style_radius(q, 14, 0);
        lv_obj_set_style_border_width(q, 1, 0);
        lv_obj_t *ii = lv_label_create(q);
        lv_label_set_text(ii, ico[i]);
        lv_obj_set_style_text_font(ii, &lv_font_montserrat_18, 0);
        lv_obj_set_style_text_color(ii, lv_color_hex(C_ACC2), 0);
        lv_obj_center(ii);
        lv_obj_set_y(ii, 6);
        lv_obj_clear_flag(ii, LV_OBJ_FLAG_CLICKABLE);
        lbl(q, 6, 34, nom[i], C_MUTED, &lv_font_unscii_8);
        s->q[i] = q;
        s->qi[i] = ii;
        pintar_quick(s, i);
        lv_obj_add_event_cb(q, quick_event, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    /* deslizadores: el evento se pone en la fila, no en la barra */
    static const char *sic[] = {LV_SYMBOL_TINT, LV_SYMBOL_VOLUME_MID};
    for (int i = 0; i < 2; i++) {
        int y = 158 + i * 22;
        lv_obj_t *fila = lv_obj_create(v);
        lv_obj_set_pos(fila, 8, y);
        lv_obj_set_size(fila, 304, 18);
        limpio(fila);
        lv_obj_t *ic = lv_label_create(fila);
        lv_label_set_text(ic, sic[i]);
        lv_obj_set_style_text_font(ic, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(ic, lv_color_hex(C_TEXTO), 0);
        lv_obj_set_pos(ic, 4, 0);
        lv_obj_clear_flag(ic, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *barra = lv_obj_create(fila);
        lv_obj_set_pos(barra, 30, 5);
        lv_obj_set_size(barra, 268, 8);
        limpio(barra);
        lv_obj_set_style_radius(barra, 4, 0);
        lv_obj_set_style_bg_color(barra, lv_color_hex(C_SLIDER), 0);
        lv_obj_t *relleno = lv_obj_create(barra);
        lv_obj_set_pos(relleno, 0, 0);
        lv_obj_set_size(relleno, 268 * (i ? 45 : 70) / 100, 8);
        limpio(relleno);
        lv_obj_set_style_radius(relleno, 4, 0);
        lv_obj_set_style_bg_color(relleno, lv_color_hex(C_ACC), 0);
        lv_obj_set_style_bg_grad_color(relleno, lv_color_hex(C_ACC2), 0);
        lv_obj_set_style_bg_grad_dir(relleno, LV_GRAD_DIR_HOR, 0);
        s->fill[i] = relleno;
        lv_obj_add_event_cb(fila, slider_event, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    s->nubes = lbl(v, 246, 204, "", C_MUTED, &lv_font_unscii_8);
    lbl(v, 12, 204, "Recientes", C_MUTED, &lv_font_unscii_8);
    recuento(s);

    /* tres tarjetas */
    static const int alturas[3] = {84, 64, 92};
    static const int ypos[3] = {224, 314, 384};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *c = lv_obj_create(v);
        lv_obj_set_pos(c, 10, ypos[i]);
        lv_obj_set_size(c, 300, alturas[i]);
        limpio(c);
        lv_obj_set_style_radius(c, 14, 0);
        lv_obj_set_style_bg_color(c, lv_color_hex(C_TARJ), 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(C_TARJ_BD), 0);
        s->card[i] = c;
    }

    /* OTA */
    lv_obj_t *c0 = s->card[0];
    lbl(c0, 10, 8, "Sistema - OTA", C_MUTED, &lv_font_unscii_8);
    lbl(c0, 244, 8, "Ahora", C_TIME, &lv_font_unscii_8);
    lbl(c0, 10, 24, "Actualizacion disponible", C_TEXTO, &lv_font_montserrat_14);
    lbl(c0, 10, 44, "Firmware v1.2.5 listo para instalar.", C_MUTED, &lv_font_unscii_8);
    lbl(c0, 10, 56, "Conectado a Wi-Fi.", C_MUTED, &lv_font_unscii_8);
    chip(c0, 10, 70, 72, "Instalar", accion_event, (void *)0);
    chip(c0, 90, 70, 76, "Mas tarde", accion_event, (void *)0);

    /* Calendario */
    lv_obj_t *c1 = s->card[1];
    lbl(c1, 10, 6, "Calendario", C_MUTED, &lv_font_unscii_8);
    lbl(c1, 244, 6, "10 min", C_TIME, &lv_font_unscii_8);
    lbl(c1, 10, 22, "Respaldo de archivos", C_TEXTO, &lv_font_montserrat_14);
    lbl(c1, 10, 42, "Evento programado a las 13:30", C_MUTED, &lv_font_unscii_8);
    lbl(c1, 10, 54, "en Gestor de archivos.", C_MUTED, &lv_font_unscii_8);
    lv_obj_add_event_cb(c1, accion_event, LV_EVENT_CLICKED, (void *)1);

    /* IoT */
    lv_obj_t *c2 = s->card[2];
    lbl(c2, 10, 8, "IoT Dashboard", C_MUTED, &lv_font_unscii_8);
    lbl(c2, 238, 8, "25 min", C_TIME, &lv_font_unscii_8);
    lbl(c2, 10, 24, "Sensor sala: temperatura alta", C_TEXTO, &lv_font_montserrat_14);
    lbl(c2, 10, 44, "Se detectaron 28.1 C. Encender", C_MUTED, &lv_font_unscii_8);
    lbl(c2, 10, 56, "ventilador?", C_MUTED, &lv_font_unscii_8);
    chip(c2, 10, 72, 72, "Encender", accion_event, (void *)2);
    chip(c2, 90, 72, 64, "Ignorar", accion_event, (void *)2);

    return v;
}
