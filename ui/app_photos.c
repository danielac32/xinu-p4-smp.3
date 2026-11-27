/* =====================================================================
 * app_photos.c — vista fiel a photos.html (320x480).
 * Barra "Fotos / 1,248 elementos", pildoras Fotos/Albumes/Buscar,
 * rejilla de 9 miniaturas con degradados exactos del HTML, separable
 * "Hoy / 9 fotos", tres albumes y pie Fotos/Albumes/Para ti.
 * Tocar una miniatura abre un visor: botones < > y swipe horizontal
 * para pasar de foto (lo pide la funcion "photos debe permitir pasar").
 * ===================================================================== */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP      0x121B2FUL
#define C_BOT      0x0B1220UL
#define C_BAR_BD   0x2A3344UL
#define C_TEXTO    0xEAF2FFUL
#define C_MUTED    0x9FB3D1UL
#define C_PINK     0xEC4899UL
#define C_PINK_TX  0xFBCFE8UL
#define C_TARJ     0x192334UL
#define C_TARJ_BD  0x263246UL
#define C_FONDO_V  0x070B14UL

/* pares de color de .p1..p9 y .c1..c3 del HTML */
static const uint32_t FOTO_C[9][2] = {
    {0x38BDF8UL, 0x1D4ED8UL}, {0x4ADE80UL, 0x166534UL}, {0xFB923CUL, 0xBE123CUL},
    {0xA78BFAUL, 0x4338CAUL}, {0xF472B6UL, 0x831843UL}, {0xFACC15UL, 0xA16207UL},
    {0x22D3EEUL, 0x155E75UL}, {0x94A3B8UL, 0x334155UL}, {0x34D399UL, 0x065F46UL}
};
static const uint32_t PORT_C[3][2] = {
    {0x60A5FAUL, 0xA78BFAUL}, {0x34D399UL, 0x22D3EEUL}, {0xFB923CUL, 0xFB7185UL}
};

typedef struct {
    lv_obj_t *root;
    lv_obj_t *tabs[3];
    lv_obj_t *cells[9];
    lv_obj_t *sec_a;
    lv_obj_t *sec_b;
    lv_obj_t *viewer;
    lv_obj_t *viewer_img;
    lv_obj_t *viewer_lbl;
    lv_obj_t *seccion;
    int indice;
    int activa;
    int vsx0, vsx1;
} photos_state;

static photos_state *P;

static void clean(lv_obj_t *o)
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
    clean(l);
    return l;
}

static void degradado(lv_obj_t *o, uint32_t c1, uint32_t c2)
{
    lv_obj_set_style_bg_color(o, lv_color_hex(c1), 0);
    lv_obj_set_style_bg_grad_color(o, lv_color_hex(c2), 0);
    lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
}

static lv_obj_t *seccion(lv_obj_t *p, int y, const char *a, const char *b)
{
    lv_obj_t *s = lv_obj_create(p);
    lv_obj_set_pos(s, 12, y);
    lv_obj_set_size(s, 296, 12);
    clean(s);
    lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, 0);
    lv_obj_t *ia = lbl(s, 0, 0, a, C_MUTED, &lv_font_unscii_8);
    lv_obj_t *d = lbl(s, 200, 0, b, C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(d, 96);
    lv_obj_set_style_text_align(d, LV_TEXT_ALIGN_RIGHT, 0);
    clean(d);
    if (P && !P->sec_a) { P->sec_a = ia; P->sec_b = d; }
    return s;
}

/* callbacks del visor (declarados antes de abrir()) */
static void cb_prev(lv_event_t *e);
static void cb_next(lv_event_t *e);
static void viewer_swipe(lv_event_t *e);

static void mostrar(int n)
{
    char b[20];
    if (!P) return;
    if (n < 0) n = 8;
    if (n > 8) n = 0;
    P->indice = n;
    degradado(P->viewer_img, FOTO_C[n][0], FOTO_C[n][1]);
    snprintf(b, sizeof b, "FOTO %d DE 9", n + 1);
    lv_label_set_text(P->viewer_lbl, b);
}

static void cerrar_viewer(lv_event_t *e)
{
    (void)e;
    if (P && P->viewer) {
        lv_obj_del_async(P->viewer);   /* seguro desde el callback de un boton */
        P->viewer = NULL;
        P->viewer_img = NULL;
        P->viewer_lbl = NULL;
    }
}

static void abrir(int n)
{
    lv_obj_t *b;
    if (!P) return;
    if (P->viewer) cerrar_viewer(NULL);
    P->viewer = lv_obj_create(P->root ? P->root : lv_scr_act());
    lv_obj_set_pos(P->viewer, 0, 0);
    lv_obj_set_size(P->viewer, 320, 480);
    clean(P->viewer);
    lv_obj_set_style_bg_color(P->viewer, lv_color_hex(C_FONDO_V), 0);
    lv_obj_set_style_bg_opa(P->viewer, LV_OPA_COVER, 0);
    lv_obj_move_foreground(P->viewer);

    P->viewer_img = lv_obj_create(P->viewer);
    lv_obj_set_pos(P->viewer_img, 20, 46);
    lv_obj_set_size(P->viewer_img, 280, 280);
    clean(P->viewer_img);
    lv_obj_set_style_radius(P->viewer_img, 16, 0);

    P->viewer_lbl = lbl(P->viewer, 0, 340, "FOTO 1 DE 9",
                        C_TEXTO, &lv_font_montserrat_14);
    lv_obj_set_width(P->viewer_lbl, 320);
    lv_obj_set_style_text_align(P->viewer_lbl, LV_TEXT_ALIGN_CENTER, 0);

    b = lv_btn_create(P->viewer);
    lv_obj_set_pos(b, 30, 388); lv_obj_set_size(b, 74, 44); clean(b);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x222E40), 0);
    lv_obj_set_style_radius(b, 12, 0);
    lbl(b, 30, 12, "<", C_TEXTO, &lv_font_montserrat_18);
    lv_obj_add_event_cb(b, cb_prev, LV_EVENT_CLICKED, NULL);

    b = lv_btn_create(P->viewer);
    lv_obj_set_pos(b, 123, 388); lv_obj_set_size(b, 74, 44); clean(b);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x3A2231), 0);
    lv_obj_set_style_radius(b, 12, 0);
    lbl(b, 25, 12, "X", C_PINK_TX, &lv_font_montserrat_18);
    lv_obj_add_event_cb(b, cerrar_viewer, LV_EVENT_CLICKED, NULL);

    b = lv_btn_create(P->viewer);
    lv_obj_set_pos(b, 216, 388); lv_obj_set_size(b, 74, 44); clean(b);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x222E40), 0);
    lv_obj_set_style_radius(b, 12, 0);
    lbl(b, 30, 12, ">", C_TEXTO, &lv_font_montserrat_18);
    lv_obj_add_event_cb(b, cb_next, LV_EVENT_CLICKED, NULL);

    lv_obj_t *pista = lbl(P->viewer, 0, 450, "SWIPE PARA PASAR FOTO",
                          C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(pista, 320);
    lv_obj_set_style_text_align(pista, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_event_cb(P->viewer, viewer_swipe, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(P->viewer, viewer_swipe, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(P->viewer, viewer_swipe, LV_EVENT_RELEASED, NULL);
    mostrar(n);
}

/* Los tres botones del visor necesitan callbacks distintos */
static void cb_prev(lv_event_t *e)
{
    (void)e;
    if (P) mostrar(P->indice - 1);
}
static void cb_next(lv_event_t *e)
{
    (void)e;
    if (P) mostrar(P->indice + 1);
}

static void celda_click(lv_event_t *e)
{
    int n = (int)(intptr_t)lv_event_get_user_data(e);
    abrir(n);
}

static void tab_click(lv_event_t *e)
{
    int n = e ? (int)(intptr_t)lv_event_get_user_data(e) : 0;
    if (!P) return;
    P->activa = n;
    for (int i = 0; i < 3; i++) {
        if (i == n) {
            lv_obj_set_style_bg_color(P->tabs[i], lv_color_hex(0x46243A), 0);
            lv_obj_set_style_bg_opa(P->tabs[i], LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(P->tabs[i], 1, 0);
            lv_obj_set_style_border_color(P->tabs[i], lv_color_hex(C_PINK), 0);
        } else {
            lv_obj_set_style_bg_color(P->tabs[i], lv_color_hex(0x222E40), 0);
            lv_obj_set_style_bg_opa(P->tabs[i], LV_OPA_80, 0);
            lv_obj_set_style_border_width(P->tabs[i], 0, 0);
        }
    }
    if (P->sec_a) {
        if (n == 0) {
            lv_label_set_text(P->sec_a, "Hoy");
            lv_label_set_text(P->sec_b, "9 fotos");
        } else if (n == 1) {
            lv_label_set_text(P->sec_a, "Albumes");
            lv_label_set_text(P->sec_b, "3 elementos");
        } else {
            lv_label_set_text(P->sec_a, "Buscar");
            lv_label_set_text(P->sec_b, "todos");
        }
    }
}

static void viewer_swipe(lv_event_t *e)
{
    lv_indev_t *in = lv_event_get_indev(e);
    lv_point_t p;
    if (!P || !P->viewer || !in) return;
    lv_indev_get_point(in, &p);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) P->vsx0 = P->vsx1 = p.x;
    else if (code == LV_EVENT_PRESSING) P->vsx1 = p.x;
    else if (code == LV_EVENT_RELEASED) {
        P->vsx1 = p.x;
        int dx = P->vsx1 - P->vsx0;
        if (dx > 50) mostrar(P->indice - 1);
        else if (dx < -50) mostrar(P->indice + 1);
    }
}

static void borrar(lv_event_t *e)
{
    photos_state *s = (photos_state *)lv_event_get_user_data(e);
    if (!s) return;
    if (s->viewer) { lv_obj_del(s->viewer); s->viewer = NULL; }
    if (P == s) P = NULL;
    psram_free(s);
}

lv_obj_t *app_photos(lv_obj_t *parent)
{
    static const char *nombres[3] = {"Fotos", "Albumes", "Buscar"};
    photos_state *s = (photos_state *)psram_malloc(sizeof(photos_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    P = s;

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    clean(v);
    s->root = v;
    lv_obj_set_style_bg_color(v, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* .bar */
    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_70, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 9, "Fotos", C_TEXTO, &lv_font_montserrat_14);
    lbl(bar, 205, 11, "1,248 elementos", C_MUTED, &lv_font_unscii_8);

    /* .tabs */
    for (int i = 0; i < 3; i++) {
        s->tabs[i] = lv_btn_create(v);
        lv_obj_set_pos(s->tabs[i], 10 + i * 74, 40);
        lv_obj_set_size(s->tabs[i], 68, 26);
        clean(s->tabs[i]);
        lv_obj_set_style_radius(s->tabs[i], 999, 0);
        lv_obj_set_style_bg_color(s->tabs[i], lv_color_hex(0x222E40), 0);
        lv_obj_set_style_bg_opa(s->tabs[i], LV_OPA_80, 0);
        lv_obj_t *t = lbl(s->tabs[i], 0, 7, nombres[i],
                          (i == 0) ? C_PINK_TX : C_MUTED, &lv_font_unscii_8);
        lv_obj_set_width(t, 68);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_add_event_cb(s->tabs[i], tab_click, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }
    tab_click(NULL);             /* deja el primer tab activo */

    /* .section Hoy */
    seccion(v, 70, "Hoy", "9 fotos");

    /* .grid: 9 miniaturas con degradado diagonal del HTML */
    for (int i = 0; i < 9; i++) {
        int col = i % 3, fil = i / 3;
        lv_obj_t *c = lv_btn_create(v);
        lv_obj_set_pos(c, 32 + col * 88, 88 + fil * 86);
        lv_obj_set_size(c, 80, 80);
        clean(c);
        degradado(c, FOTO_C[i][0], FOTO_C[i][1]);
        lv_obj_set_style_radius(c, 8, 0);
        if (i == 2) lbl(c, 52, 64, "HDR", C_TEXTO, &lv_font_unscii_8);
        if (i == 7) lbl(c, 58, 62, ">", C_TEXTO, &lv_font_montserrat_14);
        s->cells[i] = c;
        lv_obj_add_event_cb(c, celda_click, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    /* .section Albumes */
    seccion(v, 344, "Albumes", "Ver todo");

    /* .albums */
    static const char *album_n[3] = {"Camara", "Capturas", "Favoritos"};
    static const char *album_d[3] = {"Ultima: Hoy 09:12", "Ultima: Ayer",
                                     "Seleccionados"};
    static const char *album_c[3] = {"842", "126", "48"};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *a = lv_obj_create(v);
        lv_obj_set_pos(a, 10, 356 + i * 46);
        lv_obj_set_size(a, 300, 42);
        clean(a);
        lv_obj_set_style_bg_color(a, lv_color_hex(C_TARJ), 0);
        lv_obj_set_style_border_width(a, 1, 0);
        lv_obj_set_style_border_color(a, lv_color_hex(C_TARJ_BD), 0);
        lv_obj_set_style_radius(a, 12, 0);
        lv_obj_t *cover = lv_obj_create(a);
        lv_obj_set_pos(cover, 8, 4);
        lv_obj_set_size(cover, 34, 34);
        clean(cover);
        degradado(cover, PORT_C[i][0], PORT_C[i][1]);
        lv_obj_set_style_radius(cover, 10, 0);
        lbl(a, 50, 4, album_n[i], C_TEXTO, &lv_font_montserrat_14);
        lbl(a, 50, 22, album_d[i], C_MUTED, &lv_font_unscii_8);
        lv_obj_t *n = lbl(a, 250, 15, album_c[i], C_MUTED, &lv_font_unscii_8);
        lv_obj_set_width(n, 42);
        lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_RIGHT, 0);
        clean(n);
    }

    /* .footer */
    lv_obj_t *foot = lv_obj_create(v);
    lv_obj_set_pos(foot, 0, 450);
    lv_obj_set_size(foot, 320, 30);
    clean(foot);
    lv_obj_set_style_bg_color(foot, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_opa(foot, LV_OPA_90, 0);
    lv_obj_t *fl = lbl(foot, 0, 9, "Fotos       Albumes       Para ti",
                       C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(fl, 320);
    lv_obj_set_style_text_align(fl, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);
    return v;
}
