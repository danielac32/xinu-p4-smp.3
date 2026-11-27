/* =====================================================================
 * app_grabadora-voz.c — vista fiel a grabadora-voz.html (320x480).
 * Degradado morado, estado "Grabando...", cronometro, 18 barras de onda,
 * tres botones circulares y lista de grabaciones con mini-barra.
 * Temporizador: cuenta la grabacion, mueve la onda y avanza la reproduccion.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define BG_TOP   0x171225UL
#define BG_MID   0x121B2FUL
#define BG_BOT   0x0B1220UL
#define TEXTO    0xEAF2FFUL
#define MUTED    0x9FB3D1UL
#define ROSA     0xFB7185UL
#define ROSA2    0xF43F5EUL
#define AZUL     0x4DA3FFUL
#define AZUL_BD  0x93C5FDUL
#define ITEM_BG  0x151F30UL
#define ITEM_BD  0x222E41UL
#define BTN_BG   0x1E2839UL
#define BTN_BD   0x273349UL

static const int BASE[18] = { 12,24,38,20,46,30,50,26,40,18,34,22,
                              46,38,50,20,30,24 };

typedef struct {
    int seg, tick, grabando, pausa, etiqueta, play_idx, play_prog;
    unsigned rnd;
    lv_timer_t *tm;
    lv_obj_t *dot, *state, *time, *main;
    lv_obj_t *pause_l, *main_l;
    lv_obj_t *onda[18];
    lv_obj_t *fila[4], *play[4], *barra[4];
    lv_obj_t *nom_l[4], *fec_l[4], *dur_l[4];
    char nom[4][28], fec[4][24], dur[4][10];
} rec_st;

static void sensible(rec_st *s);

static void lv_clean(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static lv_obj_t *lbl(lv_obj_t *p, int x, int y, const char *t,
                     uint32_t c, const lv_font_t *f, int w)
{
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    if (w) {
        lv_obj_set_width(l, w);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(l, LV_OBJ_FLAG_EVENT_BUBBLE);
    return l;
}

static lv_obj_t *caja(lv_obj_t *p, int x, int y, int w, int h, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_clean(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    return o;
}

static lv_obj_t *circulo(lv_obj_t *p, int x, int y, int d, uint32_t c)
{
    lv_obj_t *o = caja(p, x, y, d, d, c);
    lv_obj_set_style_radius(o, 999, 0);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static void tiempo(char *b, int seg)
{
    snprintf(b, 10, "%02d:%02d", seg / 60, seg % 60);
}

static void pintar_estado(rec_st *s)
{
    if (s->etiqueta > 0) {
        lv_label_set_text(s->state, "Etiqueta anadida");
        lv_obj_set_style_text_color(s->state, lv_color_hex(0xFCD34DUL), 0);
    } else if (s->grabando && !s->pausa) {
        lv_label_set_text(s->state, "Grabando...");
        lv_obj_set_style_text_color(s->state, lv_color_hex(ROSA), 0);
    } else if (s->grabando && s->pausa) {
        lv_label_set_text(s->state, "En pausa");
        lv_obj_set_style_text_color(s->state, lv_color_hex(0xFCD34DUL), 0);
    } else {
        lv_label_set_text(s->state, "Detenida");
        lv_obj_set_style_text_color(s->state, lv_color_hex(MUTED), 0);
    }
    if (s->grabando && !s->pausa)
        lv_obj_clear_flag(s->dot, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(s->dot, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(s->pause_l, s->pausa ? ">" : "II");
}

static void tick(lv_timer_t *t)
{
    rec_st *s = (rec_st *)t->user_data;
    if (!s) return;
    s->tick++;
    if (s->etiqueta > 0 && --s->etiqueta == 0) pintar_estado(s);

    /* nivel simulado: la altura base mas una variacion pseudoaleatoria */
    for (int i = 0; i < 18; i++)
    {
        s->rnd = s->rnd * 1103515245u + 12345u;
        int h = BASE[i] + (int)((s->rnd >> 17) % 9u) - 4;
        if (h < 4) h = 4;
        if (h > 50) h = 50;
        if (s->grabando && !s->pausa) {
            lv_obj_set_height(s->onda[i], h);
            lv_obj_set_y(s->onda[i], 148 - h);
        }
    }

    if (s->grabando && !s->pausa)
    {
        s->seg++;
        char b[10];
        tiempo(b, s->seg);
        lv_label_set_text(s->time, b);
    }

    if (s->play_idx >= 0)
    {
        s->play_prog += 2;
        if (s->play_prog > 100) s->play_prog = 0;
        lv_obj_set_width(s->barra[s->play_idx], 54 * s->play_prog / 100);
        if (s->play_prog == 0)
        {
            lv_label_set_text(s->play[s->play_idx], ">");
            s->play_idx = -1;
        }
    }
}

static void btn_pausa(lv_event_t *e)
{
    rec_st *s = (rec_st *)lv_event_get_user_data(e);
    if (!s || !s->grabando) return;
    s->pausa = !s->pausa;
    s->etiqueta = 0;
    pintar_estado(s);
}

static void btn_principal(lv_event_t *e)
{
    rec_st *s = (rec_st *)lv_event_get_user_data(e);
    if (!s) return;
    char b[10];
    if (s->grabando)
    {
        /* guardar la grabacion actual como primer elemento de la lista */
        for (int i = 3; i > 0; i--)
        {
            snprintf(s->nom[i], sizeof(s->nom[i]), "%s", s->nom[i-1]);
            snprintf(s->fec[i], sizeof(s->fec[i]), "%s", s->fec[i-1]);
            snprintf(s->dur[i], sizeof(s->dur[i]), "%s", s->dur[i-1]);
        }
        snprintf(s->nom[0], sizeof(s->nom[0]), "Nueva grabacion");
        snprintf(s->fec[0], sizeof(s->fec[0]), "Hoy - ahora");
        tiempo(b, s->seg);
        snprintf(s->dur[0], sizeof(s->dur[0]), "%s", b);
        sensible(s);
        s->grabando = 0;
        s->pausa = 0;
        s->seg = 0;
        lv_label_set_text(s->time, "00:00");
    }
    else
    {
        s->grabando = 1;
        s->pausa = 0;
        s->seg = 0;
        lv_label_set_text(s->time, "00:00");
    }
    s->etiqueta = 0;
    pintar_estado(s);
}

static void btn_etiqueta(lv_event_t *e)
{
    rec_st *s = (rec_st *)lv_event_get_user_data(e);
    if (!s) return;
    s->etiqueta = 8;
    pintar_estado(s);
}

/* actualiza nombre, fecha, duracion e icono de las cuatro filas */
static void sensible(rec_st *s)
{
    for (int i = 0; i < 4; i++)
    {
        lv_obj_t *f = s->fila[i];
        lv_label_set_text(s->nom_l[i], s->nom[i]);
        lv_label_set_text(s->fec_l[i], s->fec[i]);
        lv_label_set_text(s->dur_l[i], s->dur[i]);
        lv_obj_set_style_bg_color(f, lv_color_hex(i == s->play_idx ? 0x1B2A40UL : ITEM_BG), 0);
    }
}

static void item_event(lv_event_t *e)
{
    rec_st *s = (rec_st *)lv_event_get_user_data(e);
    if (!s) return;
    int i = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    if (s->play_idx == i) {
        lv_label_set_text(s->play[i], ">");
        s->play_idx = -1;
    } else {
        if (s->play_idx >= 0) {
            lv_label_set_text(s->play[s->play_idx], ">");
            lv_obj_set_width(s->barra[s->play_idx], 54 * 35 / 100);
        }
        s->play_idx = i;
        s->play_prog = 35;
        lv_label_set_text(s->play[i], "II");
    }
    sensible(s);
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

static void borrar_estado(lv_event_t *e)
{
    rec_st *s = (rec_st *)lv_event_get_user_data(e);
    if (s) psram_free(s);
}

lv_obj_t *app_grabadora_voz(lv_obj_t *parent)
{
    rec_st *s = (rec_st *)psram_malloc(sizeof(*s));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    s->play_idx = 0;
    s->play_prog = 35;
    snprintf(s->nom[0], sizeof(s->nom[0]), "Nota reunion");
    snprintf(s->fec[0], sizeof(s->fec[0]), "Hoy - 09:15");
    snprintf(s->dur[0], sizeof(s->dur[0]), "01:12");
    snprintf(s->nom[1], sizeof(s->nom[1]), "Idea proyecto");
    snprintf(s->fec[1], sizeof(s->fec[1]), "Ayer - 18:40");
    snprintf(s->dur[1], sizeof(s->dur[1]), "00:48");
    snprintf(s->nom[2], sizeof(s->nom[2]), "Recordatorio compras");
    snprintf(s->fec[2], sizeof(s->fec[2]), "17 Nov - 12:05");
    snprintf(s->dur[2], sizeof(s->dur[2]), "00:23");
    snprintf(s->nom[3], sizeof(s->nom[3]), "Clase guitarra");
    snprintf(s->fec[3], sizeof(s->fec[3]), "16 Nov - 20:10");
    snprintf(s->dur[3], sizeof(s->dur[3]), "03:34");

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(BG_MID), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(BG_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);

    /* franja superior morada del degradado */
    lv_obj_t *top = caja(v, 0, 0, 320, 180, BG_TOP);
    lv_obj_set_style_bg_grad_color(top, lv_color_hex(BG_MID), 0);
    lv_obj_set_style_bg_grad_dir(top, LV_GRAD_DIR_VER, 0);

    /* .bar */
    lv_obj_t *bar = caja(v, 0, 0, 320, 34, BG_TOP);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x202B3AUL), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 9, "Grabadora de voz", TEXTO, &lv_font_montserrat_14, 0);
    lbl(bar, 208, 12, "12 grabaciones", MUTED, &lv_font_unscii_8, 0);

    /* .recorder */
    s->dot = caja(v, 124, 43, 8, 8, ROSA);
    lv_obj_set_style_radius(s->dot, 999, 0);
    s->state = lbl(v, 140, 39, "Grabando...", ROSA,
                   &lv_font_unscii_8, 110);
    s->time = lbl(v, 0, 56, "00:42", TEXTO, &lv_font_montserrat_26, 320);

    for (int i = 0; i < 18; i++)
        s->onda[i] = caja(v, 98 + i * 7, 148 - BASE[i], 4, BASE[i], ROSA);

    /* .controls */
    lv_obj_t *b1 = circulo(v, 71, 162, 42, BTN_BG);
    lv_obj_set_style_border_width(b1, 1, 0);
    lv_obj_set_style_border_color(b1, lv_color_hex(BTN_BD), 0);
    s->pause_l = lbl(b1, 0, 12, "II", TEXTO, &lv_font_montserrat_14, 42);
    lv_obj_add_event_cb(b1, btn_pausa, LV_EVENT_CLICKED, s);

    s->main = circulo(v, 131, 154, 58, ROSA2);
    s->main_l = lbl(s->main, 0, 16, "[]", TEXTO, &lv_font_montserrat_18, 58);
    lv_obj_add_event_cb(s->main, btn_principal, LV_EVENT_CLICKED, s);

    lv_obj_t *b3 = circulo(v, 207, 162, 42, BTN_BG);
    lv_obj_set_style_border_width(b3, 1, 0);
    lv_obj_set_style_border_color(b3, lv_color_hex(BTN_BD), 0);
    lbl(b3, 0, 12, "TAG", TEXTO, &lv_font_unscii_8, 42);
    lv_obj_add_event_cb(b3, btn_etiqueta, LV_EVENT_CLICKED, s);

    /* .list-head */
    caja(v, 0, 221, 320, 1, 0x202B3AUL);
    lbl(v, 14, 228, "Reproductor / Grabaciones", MUTED,
        &lv_font_unscii_8, 0);
    lbl(v, 244, 228, "Recientes", MUTED, &lv_font_unscii_8, 0);

    /* .list */
    static const char *ini[4] = { "II", ">", ">", ">" };
    for (int i = 0; i < 4; i++)
    {
        lv_obj_t *f = caja(v, 10, 250 + i * 55, 300, 50,
                           i == 0 ? 0x1B2A40UL : ITEM_BG);
        lv_obj_set_style_radius(f, 12, 0);
        lv_obj_set_style_border_width(f, 1, 0);
        lv_obj_set_style_border_color(f, lv_color_hex(ITEM_BD), 0);
        lv_obj_add_flag(f, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(f, (void *)(intptr_t)i);
        s->fila[i] = f;
        lv_obj_t *pl = circulo(f, 8, 8, 34, i == 0 ? AZUL : 0x1D3A57UL);
        s->play[i] = lbl(pl, 0, 10, ini[i], i == 0 ? TEXTO : AZUL_BD,
                         &lv_font_unscii_8, 34);
        s->nom_l[i] = lbl(f, 52, 5, s->nom[i], TEXTO,
                          &lv_font_montserrat_14, 0);
        s->fec_l[i] = lbl(f, 52, 24, s->fec[i], MUTED,
                          &lv_font_unscii_8, 0);
        s->dur_l[i] = lbl(f, 248, 5, s->dur[i], MUTED,
                          &lv_font_unscii_8, 0);
        caja(f, 248, 26, 54, 4, 0x202B3AUL);
        s->barra[i] = caja(f, 248, 26, i == 0 ? 18 : 0, 4, AZUL);
        lv_obj_add_event_cb(f, item_event, LV_EVENT_CLICKED, s);
    }

    pintar_estado(s);
    s->tm = lv_timer_create(tick, 250, s);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s->tm);
    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, s);
    return v;
}
