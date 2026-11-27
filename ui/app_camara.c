/* =====================================================================
 * app_camara.c — vista fiel a camara.html en 320x480.
 * Visor con degradado del HTML (cielo -> gris -> verde), sol, edificio,
 * rejilla 3x3, cuadro de enfoque amarillo, pastillas superiores, botones
 * laterales y franja inferior con VIDEO/FOTO/RETRATO/PRO, miniatura,
 * obturador y boton de camara.  El obturador hace un flash real, cambia
 * el contador de fotos y el modo; los botones laterales cambian zoom,
 * temporizador y rejilla; el boton de camara invierte la escena.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_NEGRO  0x000000UL
#define C_CIELO  0x4B5563UL
#define C_GRIS1  0x1F2937UL
#define C_GRIS2  0x334155UL
#define C_VERDE1 0x14532DUL
#define C_VERDE2 0x166534UL
#define C_SOL    0xFDE68AUL
#define C_EDIFICIO 0x475569UL
#define C_REJILLA 0x35404FUL
#define C_FOCO   0xFACC15UL
#define C_PIL    0x3A3A3AUL
#define C_TEXTO  0xFFFFFFUL
#define C_MUTED  0xCBD5E1UL
#define C_NARAN  0xFDE68AUL
#define C_MINI1  0x60A5FAUL
#define C_MINI2  0x34D399UL
#define C_GRIS   0x2A2A2AUL

typedef struct {
    int modo;                  /* 0 VIDEO, 1 FOTO, 2 RETRATO, 3 PRO */
    int zoom, tm, set, front, fotos;
    lv_obj_t *modos[4];
    lv_obj_t *pill_zoom, *pill_auto;
    lv_obj_t *zoom_l, *tm_l, *set_l;
    lv_obj_t *sol, *edificio, *techo[10];
    lv_obj_t *flash;
    lv_timer_t *tm_flash;
} camara;
static camara *g_cam;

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

static lv_obj_t *caja(lv_obj_t *p, int x, int y, int w, int h, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    limpio(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    return o;
}

static void ocultar_flash(lv_timer_t *t)
{
    camara *s = g_cam;
    if (s && s->flash) lv_obj_add_flag(s->flash, LV_OBJ_FLAG_HIDDEN);
    if (t) lv_timer_pause(t);
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
    g_cam = NULL;
}

static void foto_event(lv_event_t *e)
{
    camara *s = g_cam;
    (void)e;
    if (!s) return;
    s->fotos++;
    if (s->flash) {
        lv_obj_clear_flag(s->flash, LV_OBJ_FLAG_HIDDEN);
        lv_timer_reset(s->tm_flash);
        lv_timer_resume(s->tm_flash);
    }
    char b[16];
    snprintf(b, sizeof b, "%d MP - 4:3", s->fotos + 11);
    lv_label_set_text(s->pill_zoom, b);
    snprintf(b, sizeof b, "OK %d", s->fotos);
    lv_label_set_text(s->pill_auto, b);
}

static void modo_event(lv_event_t *e)
{
    camara *s = g_cam;
    if (!s) return;
    int m = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    s->modo = m;
    for (int i = 0; i < 4; i++)
        lv_obj_set_style_text_color(s->modos[i],
            lv_color_hex(i == m ? C_NARAN : C_MUTED), 0);
    char b[12];
    snprintf(b, sizeof b, "%s", (m == 0) ? "VIDEO" : (m == 1) ? "FOTO" :
                               (m == 2) ? "RETR" : "PRO");
    lv_label_set_text(s->pill_auto, b);
}

static void lado_event(lv_event_t *e)
{
    camara *s = g_cam;
    if (!s) return;
    int op = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    char b[12];
    if (op == 0) {                          /* zoom */
        s->zoom = (s->zoom + 1) % 3;
        snprintf(b, sizeof b, "%dx", 1 << s->zoom);
        lv_label_set_text(s->zoom_l, b);
        lv_label_set_text(s->pill_auto, b);
    } else if (op == 1) {                   /* temporizador */
        s->tm = !s->tm;
        lv_label_set_text(s->tm_l, s->tm ? "3s" : "TMR");
    } else {                                /* rejilla / ajustes */
        s->set = !s->set;
        lv_label_set_text(s->set_l, s->set ? "ON" : "SET");
    }
}

static void switch_event(lv_event_t *e)
{
    camara *s = g_cam;
    (void)e;
    if (!s) return;
    s->front = !s->front;
    int solx = s->front ? 30 : 234;
    int casax = s->front ? 180 : 20;
    lv_obj_set_x(s->sol, solx);
    lv_obj_set_x(s->edificio, casax);
    for (int i = 0; i < 10; i++) lv_obj_set_x(s->techo[i], casax + 50 - (i + 1) * 3);
    lv_label_set_text(s->pill_auto, s->front ? "FRONT" : "BACK");
}

lv_obj_t *app_camara(lv_obj_t *parent)
{
    camara *s = (camara *)malloc(sizeof(camara));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_cam = s;
    s->modo = 1;
    s->zoom = 0;

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    limpio(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_NEGRO), 0);

    /* visor: franjas del degradado lineal del HTML */
    static const uint32_t franjas[5] = {C_CIELO, C_GRIS1, C_GRIS2, C_VERDE1, C_VERDE2};
    static const int alturas[5] = {100, 90, 60, 100, 130};
    int y = 0;
    for (int i = 0; i < 5; i++) {
        caja(v, 0, y, 320, alturas[i], franjas[i]);
        y += alturas[i];
    }
    /* reflejo radial */
    lv_obj_t *brillo = caja(v, 190, 100, 90, 90, 0xFFFFFF);
    lv_obj_set_style_radius(brillo, 45, 0);
    lv_obj_set_style_bg_opa(brillo, LV_OPA_10, 0);

    /* sol con halo */
    lv_obj_t *halo = caja(v, 222, 58, 60, 60, C_SOL);
    lv_obj_set_style_radius(halo, 30, 0);
    lv_obj_set_style_bg_opa(halo, LV_OPA_20, 0);
    s->sol = caja(v, 234, 70, 36, 36, C_SOL);
    lv_obj_set_style_radius(s->sol, 18, 0);

    /* edificio y tejado a bandas ( triangulo ) */
    s->edificio = caja(v, 20, 250, 120, 80, C_EDIFICIO);
    lv_obj_set_style_radius(s->edificio, 8, 0);
    lv_obj_set_style_bg_opa(s->edificio, LV_OPA_70, 0);
    for (int i = 0; i < 10; i++) {
        s->techo[i] = caja(v, 20 + 50 - (i + 1) * 3, 200 + i * 5,
                           (i + 1) * 6, 5, C_EDIFICIO);
        lv_obj_set_style_bg_opa(s->techo[i], LV_OPA_70, 0);
    }

    /* rejilla 3x3 entre 44 y 110 px desde abajo */
    for (int i = 1; i < 3; i++) {
        caja(v, 106 * i, 44, 1, 326, C_REJILLA);
        caja(v, 0, 44 + 108 * i, 320, 1, C_REJILLA);
    }

    /* cuadro de enfoque */
    lv_obj_t *foco = lv_obj_create(v);
    lv_obj_set_pos(foco, 120, 170);
    lv_obj_set_size(foco, 80, 80);
    limpio(foco);
    lv_obj_set_style_bg_opa(foco, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(foco, 4, 0);
    lv_obj_set_style_border_width(foco, 2, 0);
    lv_obj_set_style_border_color(foco, lv_color_hex(C_FOCO), 0);

    /* franja superior con tres pastillas */
    lv_obj_t *top = caja(v, 0, 0, 320, 44, C_NEGRO);
    lv_obj_set_style_bg_opa(top, LV_OPA_40, 0);
    lv_obj_t *hdr = caja(v, 10, 10, 44, 22, C_PIL);
    lv_obj_set_style_radius(hdr, 11, 0);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_70, 0);
    lbl(hdr, 12, 5, "HDR", C_TEXTO, &lv_font_unscii_8);
    lv_obj_t *res = caja(v, 64, 10, 106, 22, C_PIL);
    lv_obj_set_style_radius(res, 11, 0);
    lv_obj_set_style_bg_opa(res, LV_OPA_70, 0);
    s->pill_zoom = lbl(res, 8, 5, "12 MP - 4:3", C_TEXTO, &lv_font_unscii_8);
    lv_obj_t *aut = caja(v, 250, 10, 60, 22, C_PIL);
    lv_obj_set_style_radius(aut, 11, 0);
    lv_obj_set_style_bg_opa(aut, LV_OPA_70, 0);
    s->pill_auto = lbl(aut, 9, 5, "AUTO", C_TEXTO, &lv_font_unscii_8);

    /* botones laterales */
    static const char *lado[] = {"1x", "TMR", "SET"};
    lv_obj_t **dest[3] = {&s->zoom_l, &s->tm_l, &s->set_l};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *b = lv_btn_create(v);
        lv_obj_set_pos(b, 282, 120 + i * 38);
        lv_obj_set_size(b, 30, 30);
        limpio(b);
        lv_obj_set_style_radius(b, 15, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(C_NEGRO), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_40, 0);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, lado[i]);
        lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(C_TEXTO), 0);
        lv_obj_center(l);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        *dest[i] = l;
        lv_obj_add_event_cb(b, lado_event, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    /* franja inferior con degradado por bandas */
    lv_obj_t *b1 = caja(v, 0, 370, 320, 40, C_NEGRO);
    lv_obj_set_style_bg_opa(b1, LV_OPA_40, 0);
    lv_obj_t *b2 = caja(v, 0, 410, 320, 40, C_NEGRO);
    lv_obj_set_style_bg_opa(b2, LV_OPA_70, 0);
    lv_obj_t *b3 = caja(v, 0, 450, 320, 30, C_NEGRO);
    lv_obj_set_style_bg_opa(b3, LV_OPA_80, 0);

    /* modos */
    static const char *modos[] = {"VIDEO", "FOTO", "RETRATO", "PRO"};
    int mx[4] = {20, 104, 186, 278};
    for (int i = 0; i < 4; i++) {
        s->modos[i] = lbl(v, mx[i], 378, modos[i],
                          i == s->modo ? C_NARAN : C_MUTED, &lv_font_unscii_8);
        lv_obj_t *dot = lv_obj_create(v);
        lv_obj_set_pos(dot, mx[i] - 4, 372);
        lv_obj_set_size(dot, 44, 20);
        limpio(dot);
        lv_obj_set_style_bg_opa(dot, LV_OPA_TRANSP, 0);
        lv_obj_add_event_cb(dot, modo_event, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    /* miniatura con degradado azul -> verde */
    lv_obj_t *mini = caja(v, 14, 400, 42, 42, C_MINI1);
    lv_obj_set_style_radius(mini, 10, 0);
    lv_obj_set_style_bg_color(mini, lv_color_hex(C_MINI1), 0);
    lv_obj_set_style_bg_grad_color(mini, lv_color_hex(C_MINI2), 0);
    lv_obj_set_style_bg_grad_dir(mini, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(mini, 2, 0);
    lv_obj_set_style_border_color(mini, lv_color_hex(0xE8F0FA), 0);
    lv_obj_add_event_cb(mini, switch_event, LV_EVENT_CLICKED, NULL);

    /* obturador: anillo blanco con boton central */
    lv_obj_t *sh = lv_btn_create(v);
    lv_obj_set_pos(sh, 128, 394);
    lv_obj_set_size(sh, 64, 64);
    limpio(sh);
    lv_obj_set_style_radius(sh, 32, 0);
    lv_obj_set_style_bg_opa(sh, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sh, 4, 0);
    lv_obj_set_style_border_color(sh, lv_color_hex(0xFFFFFF), 0);
    lv_obj_t *shc = lv_obj_create(sh);
    lv_obj_set_pos(shc, 5, 5);
    lv_obj_set_size(shc, 50, 50);
    limpio(shc);
    lv_obj_set_style_radius(shc, 25, 0);
    lv_obj_set_style_bg_color(shc, lv_color_hex(0xFFFFFF), 0);
    lv_obj_add_event_cb(sh, foto_event, LV_EVENT_CLICKED, NULL);

    /* boton de invertir camara */
    lv_obj_t *sw = lv_btn_create(v);
    lv_obj_set_pos(sw, 264, 400);
    lv_obj_set_size(sw, 42, 42);
    limpio(sw);
    lv_obj_set_style_radius(sw, 21, 0);
    lv_obj_set_style_bg_color(sw, lv_color_hex(C_GRIS), 0);
    lv_obj_set_style_bg_opa(sw, LV_OPA_70, 0);
    lv_obj_t *lsw = lv_label_create(sw);
    lv_label_set_text(lsw, LV_SYMBOL_REFRESH);
    lv_obj_set_style_text_font(lsw, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lsw, lv_color_hex(C_TEXTO), 0);
    lv_obj_center(lsw);
    lv_obj_clear_flag(lsw, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sw, switch_event, LV_EVENT_CLICKED, NULL);

    /* flash de la foto (encima de todo, oculto al inicio) */
    s->flash = caja(v, 0, 0, 320, 480, 0xFFFFFF);
    lv_obj_set_style_bg_opa(s->flash, LV_OPA_60, 0);
    lv_obj_add_flag(s->flash, LV_OBJ_FLAG_HIDDEN);

    s->tm_flash = lv_timer_create(ocultar_flash, 180, NULL);
    lv_timer_pause(s->tm_flash);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s->tm_flash);
    return v;
}
