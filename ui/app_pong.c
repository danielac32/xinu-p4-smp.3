/* =====================================================================
 * app_pong.c — vista fiel a pong.html + reglas estandar (primero a 11).
 * Barra 34 px, marcador grande con ":", etiquetas TU/CPU, cancha con red
 * discontinua, dos palas (blanca / verde), pelota redonda y dos botones
 * ARRIBA/ABAJO en la franja inferior.  Sin botones extra.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

/* colores del HTML */
#define C_BG_TOP   0x13263FUL   /* radial-gradient centro */
#define C_BG_BOT   0x0B1220UL   /* radial-gradient borde  */
#define C_BAR_BD   0x1A2638UL
#define C_TEXT     0xEAF2FFUL
#define C_MUTED    0x9FB3D1UL
#define C_ACC      0x4DA3FFUL
#define C_ACC2     0x6EE7B7UL
#define C_BTN_BG   0x1A2433UL
#define C_BTN_BD   0x202B3AUL
#define C_COURT_BD 0x2A3444UL
#define C_COURT_BG 0x0D1624UL
#define C_NET      0x8899AAUL

/* cancha (court-wrap: padding 8px 14px) */
#define CW 292
#define CH 304
#define PX 14
#define PY 96
/* palas: 8x56 */
#define PW 8
#define PH 56
#define P1X 10
#define P2X (CW - 10 - PW)
/* pelota: 12x12 */
#define BW 12
#define WIN 11

typedef struct {
    int bx, by, bdx, bdy;
    int p1, p2;                 /* y de las palas dentro de la cancha */
    int s1, s2, fin;
    lv_obj_t *ball, *pad1, *pad2, *m1, *m2, *msg;
    lv_timer_t *timer;
} pong_state;
static pong_state *g_pg;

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

static void act(pong_state *s)
{
    lv_obj_set_pos(s->ball, s->bx, s->by);
    lv_obj_set_y(s->pad1, s->p1);
    lv_obj_set_y(s->pad2, s->p2);
    char b[8];
    snprintf(b, sizeof b, "%d", s->s1);
    lv_label_set_text(s->m1, b);
    snprintf(b, sizeof b, "%d", s->s2);
    lv_label_set_text(s->m2, b);
}

static void nueva_pelota(pong_state *s, int a_la_derecha)
{
    s->bx = (CW - BW) / 2;
    s->by = 150;
    s->bdx = a_la_derecha ? 3 : -3;
    s->bdy = 2;
}

static void tick(lv_timer_t *t)
{
    pong_state *s = g_pg;
    (void)t;
    if (!s || s->fin) return;

    s->bx += s->bdx;
    s->by += s->bdy;

    /* paredes arriba/abajo */
    if (s->by < 2)             { s->by = 2;             s->bdy = -s->bdy; }
    if (s->by > CH - BW - 2)   { s->by = CH - BW - 2;   s->bdy = -s->bdy; }

    /* pala izquierda (blanca): x = P1X .. P1X+PW */
    if (s->bdx < 0 && s->bx >= P1X - BW && s->bx <= P1X + PW &&
        s->by + BW >= s->p1 && s->by <= s->p1 + PH)
    {
        s->bdx = -s->bdx;
        s->bx = P1X + PW + 1;
        int centro = s->p1 + PH / 2;
        s->bdy = (s->by + BW / 2 - centro) / 4;
        if (s->bdy == 0) s->bdy = 1;
    }

    /* pala derecha (verde): x = P2X .. P2X+PW */
    if (s->bdx > 0 && s->bx >= P2X - BW && s->bx <= P2X + PW &&
        s->by + BW >= s->p2 && s->by <= s->p2 + PH)
    {
        s->bdx = -s->bdx;
        s->bx = P2X - 1;
        int centro = s->p2 + PH / 2;
        s->bdy = (s->by + BW / 2 - centro) / 4;
        if (s->bdy == 0) s->bdy = -1;
    }

    /* puntos: se pasa la pala */
    if (s->bx < -BW)
    {
        s->s2++;
        nueva_pelota(s, 1);
    }
    if (s->bx > CW)
    {
        s->s1++;
        nueva_pelota(s, 0);
    }

    /* primera a 11 */
    if (s->s1 >= WIN || s->s2 >= WIN)
    {
        s->fin = 1;
        lv_label_set_text(s->msg, s->s1 >= WIN ? "GANASTE" : "CPU GANA");
        lv_obj_set_style_text_color(s->msg, lv_color_hex(C_ACC2), 0);
    }

    /* IA: sigue el centro de la pelota con una pequeña zona muerta */
    int objetivo = s->by + BW / 2;
    if (s->p2 + PH / 2 < objetivo - 4) s->p2 += 3;
    else if (s->p2 + PH / 2 > objetivo + 4) s->p2 -= 3;
    if (s->p2 < 2) s->p2 = 2;
    if (s->p2 > CH - PH - 2) s->p2 = CH - PH - 2;

    act(s);
}

static void mover_event(lv_event_t *e)
{
    pong_state *s = g_pg;
    if (!s || s->fin) return;
    s->p1 += (int)(intptr_t)lv_event_get_user_data(e);
    if (s->p1 < 2) s->p1 = 2;
    if (s->p1 > CH - PH - 2) s->p1 = CH - PH - 2;
    act(s);
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

lv_obj_t *app_pong(lv_obj_t *parent)
{
    pong_state *s = (pong_state *)malloc(sizeof(pong_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_pg = s;
    s->p1 = 90; s->p2 = 150;
    nueva_pelota(s, 1);

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_BG_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BG_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* barra 34 px: "Pong" | "Primero a 11" */
    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    lv_clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BG_BOT), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_50, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 0, "Pong", C_TEXT, &lv_font_montserrat_14);
    lbl(bar, 208, 2, "Primero a 11", C_MUTED, &lv_font_unscii_8);

    /* marcador: 34px weight 800, separador azul con opacidad */
    s->m1 = lbl(v, 110, 38, "0", C_TEXT, &lv_font_montserrat_26);
    lv_obj_t *sep = lbl(v, 152, 44, ":", C_ACC, &lv_font_montserrat_18);
    lv_obj_set_style_text_opa(sep, LV_OPA_60, 0);
    s->m2 = lbl(v, 172, 38, "0", C_TEXT, &lv_font_montserrat_26);

    /* etiquetas TÚ / CPU */
    lbl(v, 120, 82, "TU", C_MUTED, &lv_font_unscii_8);
    lbl(v, 190, 82, "CPU", C_MUTED, &lv_font_unscii_8);

    /* cancha con borde y fondo translucido */
    lv_obj_t *court = lv_obj_create(v);
    lv_obj_set_pos(court, PX, PY);
    lv_obj_set_size(court, CW, CH);
    lv_clean(court);
    lv_obj_set_style_radius(court, 14, 0);
    lv_obj_set_style_bg_color(court, lv_color_hex(C_COURT_BG), 0);
    lv_obj_set_style_border_width(court, 2, 0);
    lv_obj_set_style_border_color(court, lv_color_hex(C_COURT_BD), 0);

    /* red discontinua: 8 px de linea, 8 px de hueco */
    for (int y = 10; y < CH - 10; y += 16)
    {
        lv_obj_t *seg = lv_obj_create(court);
        lv_obj_set_pos(seg, CW / 2 - 1, y);
        lv_obj_set_size(seg, 2, 8);
        lv_clean(seg);
        lv_obj_set_style_bg_color(seg, lv_color_hex(C_NET), 0);
        lv_obj_set_style_bg_opa(seg, LV_OPA_60, 0);
    }

    /* palas: p1 blanca, p2 verde (las del HTML) */
    s->pad1 = lv_obj_create(court);
    lv_obj_set_pos(s->pad1, P1X, s->p1);
    lv_obj_set_size(s->pad1, PW, PH);
    lv_clean(s->pad1);
    lv_obj_set_style_radius(s->pad1, 4, 0);
    lv_obj_set_style_bg_color(s->pad1, lv_color_hex(C_TEXT), 0);

    s->pad2 = lv_obj_create(court);
    lv_obj_set_pos(s->pad2, P2X, s->p2);
    lv_obj_set_size(s->pad2, PW, PH);
    lv_clean(s->pad2);
    lv_obj_set_style_radius(s->pad2, 4, 0);
    lv_obj_set_style_bg_color(s->pad2, lv_color_hex(C_ACC2), 0);

    /* pelota blanca redonda 12x12 */
    s->ball = lv_obj_create(court);
    lv_obj_set_pos(s->ball, s->bx, s->by);
    lv_obj_set_size(s->ball, BW, BW);
    lv_clean(s->ball);
    lv_obj_set_style_radius(s->ball, 6, 0);
    lv_obj_set_style_bg_color(s->ball, lv_color_hex(0xFFFFFF), 0);

    /* mensaje de fin centrado en la cancha */
    s->msg = lbl(court, 60, CH / 2 - 12, "", C_ACC2, &lv_font_montserrat_18);

    /* controles: grid de 2 botones ▲ ▼, sin botones extra */
    lv_obj_t *ctr = lv_obj_create(v);
    lv_obj_set_pos(ctr, 14, 416);
    lv_obj_set_size(ctr, 292, 64);
    lv_clean(ctr);
    lv_obj_set_style_bg_opa(ctr, LV_OPA_TRANSP, 0);

    lv_obj_t *bu = lv_btn_create(ctr);
    lv_obj_set_pos(bu, 0, 8);
    lv_obj_set_size(bu, 141, 48);
    lv_clean(bu);
    lv_obj_set_style_radius(bu, 12, 0);
    lv_obj_set_style_bg_color(bu, lv_color_hex(C_BTN_BG), 0);
    lv_obj_set_style_border_width(bu, 1, 0);
    lv_obj_set_style_border_color(bu, lv_color_hex(C_BTN_BD), 0);
    lv_obj_t *lu = lv_label_create(bu);
    lv_obj_set_style_text_font(lu, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lu, lv_color_hex(C_TEXT), 0);
    lv_label_set_text(lu, LV_SYMBOL_UP);
    lv_obj_center(lu);
    lv_obj_add_event_cb(bu, mover_event, LV_EVENT_CLICKED, (void *)-10);

    lv_obj_t *bd = lv_btn_create(ctr);
    lv_obj_set_pos(bd, 151, 8);
    lv_obj_set_size(bd, 141, 48);
    lv_clean(bd);
    lv_obj_set_style_radius(bd, 12, 0);
    lv_obj_set_style_bg_color(bd, lv_color_hex(C_BTN_BG), 0);
    lv_obj_set_style_border_width(bd, 1, 0);
    lv_obj_set_style_border_color(bd, lv_color_hex(C_BTN_BD), 0);
    lv_obj_t *ld = lv_label_create(bd);
    lv_obj_set_style_text_font(ld, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(ld, lv_color_hex(C_TEXT), 0);
    lv_label_set_text(ld, LV_SYMBOL_DOWN);
    lv_obj_center(ld);
    lv_obj_add_event_cb(bd, mover_event, LV_EVENT_CLICKED, (void *)10);

    act(s);
    s->timer = lv_timer_create(tick, 25, NULL);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s->timer);
    return v;
}
