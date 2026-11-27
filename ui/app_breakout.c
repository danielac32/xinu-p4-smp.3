/* =====================================================================
 * app_breakout.c — vista fiel a breakout.html:
 * degradado azul oscuro, barra "Breakout / Nivel 3", 3 tarjetas
 * (Puntuacion / Record / Bloques), campo con 6 filas de ladrillos,
 * pelota blanca, paleta degradada y pista "Desliza para mover...".
 * Sin botones: la paleta se mueve deslizando (como indica el HTML).
 * Reglas: gana al romper todos los ladrillos; pierde al agotar 3 vidas.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define BG1       0x121B2FUL
#define BG2       0x0B1220UL
#define CARD_BG   0x1A2433UL
#define CARD_BD   0x202B3AUL
#define TEXTO     0xEAF2FFUL
#define MUTED     0x9FB3D1UL
#define VERDE     0x6EE7B7UL
#define GAME_BG   0x08101DUL
#define GAME_BD   0x202B3AUL
#define PAD1      0x4DA3FFUL
#define PAD2      0x93C5FDUL
#define BLANCO    0xFFFFFFUL

#define COLS 8
#define ROWS 6
#define FIELD_X 10
#define FIELD_Y 88
#define FIELD_W 300
#define FIELD_H 348
#define BW 31                 /* (280 - 7*4) / 8 */
#define BH 14
#define BGAP 4
#define BX0 12                /* (300 - (8*31+7*4)) / 2 */
#define BY0 10
#define PAD_W 70
#define PAD_H 10
#define PAD_Y (FIELD_H - 16 - PAD_H)
#define BALL_S 10

/* colores por fila del HTML: rojo, naranja, amarillo, verde, cian, morado */
static const uint32_t FILA_COL[ROWS] = {
    0xFB7185UL, 0xFB923CUL, 0xFACC15UL, 0x4ADE80UL, 0x22D3EEUL, 0xA78BFAUL
};
/* distribucion del HTML (32 ladrillos) */
static const int PATRON[ROWS][COLS] = {
    {1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1},
    {1,1,0,1,1,0,1,1},
    {1,0,0,1,1,0,0,1},
    {1,1,0,0,0,0,1,1},
    {1,0,0,0,0,0,0,1}
};

typedef struct {
    int bx, by, bdx, bdy;
    int pal_x;
    int pts, rec, bloques, vidas, fin;
    lv_obj_t *brick[ROWS][COLS];
    lv_obj_t *ball, *pad;
    lv_obj_t *pts_l, *rec_l, *blo_l, *vidas_l, *msg;
    lv_timer_t *timer;
} brk_state;
static brk_state *g_brk;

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

static void hud(brk_state *s)
{
    char b[16];
    snprintf(b, sizeof b, "%d", s->pts);
    lv_label_set_text(s->pts_l, b);
    snprintf(b, sizeof b, "%d", s->rec);
    lv_label_set_text(s->rec_l, b);
    snprintf(b, sizeof b, "%d", s->bloques);
    lv_label_set_text(s->blo_l, b);
    snprintf(b, sizeof b, "%d", s->vidas);
    lv_label_set_text(s->vidas_l, b);
}

static int quedan(brk_state *s)
{
    int n = 0;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            if (s->brick[r][c] && !lv_obj_has_flag(s->brick[r][c], LV_OBJ_FLAG_HIDDEN)) n++;
    return n;
}

static void nueva_pelota(brk_state *s)
{
    s->bx = 145;
    s->by = 250;
    s->bdx = 2;
    s->bdy = -2;
}

static void tick(lv_timer_t *t)
{
    brk_state *s = g_brk;
    (void)t;
    if (!s || s->fin) return;

    s->bx += s->bdx;
    s->by += s->bdy;

    /* paredes laterales y techo */
    if (s->bx < 0 || s->bx > FIELD_W - BALL_S) s->bdx = -s->bdx;
    if (s->by < 0) s->bdy = -s->bdy;

    /* paleta */
    if (s->bdy > 0 && s->by + BALL_S >= PAD_Y && s->by <= PAD_Y + PAD_H &&
        s->bx + BALL_S >= s->pal_x && s->bx <= s->pal_x + PAD_W)
    {
        s->by = PAD_Y - BALL_S;
        s->bdy = -s->bdy;
    }

    /* ladrillos */
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            lv_obj_t *b = s->brick[r][c];
            if (!b || lv_obj_has_flag(b, LV_OBJ_FLAG_HIDDEN)) continue;
            int x = BX0 + c * (BW + BGAP);
            int y = BY0 + r * (BH + BGAP);
            if (s->bx + BALL_S >= x && s->bx <= x + BW &&
                s->by + BALL_S >= y && s->by <= y + BH)
            {
                lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
                s->bdy = -s->bdy;
                s->pts += 10;
                if (s->pts > s->rec) s->rec = s->pts;
                s->bloques--;
                hud(s);
            }
        }
    }

    /* gana al romper todos */
    if (quedan(s) == 0)
    {
        s->fin = 1;
        lv_label_set_text(s->msg, "GANASTE!");
        lv_obj_set_style_text_color(s->msg, lv_color_hex(VERDE), 0);
    }

    /* pierde una vida al caer la pelota */
    if (s->by > FIELD_H)
    {
        s->vidas--;
        if (s->vidas <= 0)
        {
            s->fin = 1;
            lv_label_set_text(s->msg, "GAME OVER");
            lv_obj_set_style_text_color(s->msg, lv_color_hex(0xFB7185), 0);
        }
        else
        {
            nueva_pelota(s);
        }
        hud(s);
    }

    lv_obj_set_pos(s->ball, s->bx, s->by);
    lv_obj_set_x(s->pad, s->pal_x);
}

/* deslizar para mover la paleta, como dice la pista del HTML */
static int sw_x0, pal_x0;
static void deslizar(lv_event_t *e)
{
    brk_state *s = g_brk;
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *in = lv_event_get_indev(e);
    if (!s || !in) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    if (code == LV_EVENT_PRESSED)
    {
        sw_x0 = p.x;
        pal_x0 = s->pal_x;
    }
    else if (code == LV_EVENT_PRESSING)
    {
        s->pal_x = pal_x0 + (p.x - sw_x0);
        if (s->pal_x < 0) s->pal_x = 0;
        if (s->pal_x > FIELD_W - PAD_W) s->pal_x = FIELD_W - PAD_W;
    }
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

lv_obj_t *app_breakout(lv_obj_t *parent)
{
    brk_state *s = (brk_state *)malloc(sizeof(brk_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_brk = s;
    nueva_pelota(s);
    s->pal_x = 110;
    s->vidas = 3;
    s->rec = 8120;               /* record del HTML */
    s->bloques = 0;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            s->bloques += PATRON[r][c];

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(BG1), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(BG2), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* barra: Breakout | Nivel 3 */
    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0); lv_obj_set_size(bar, 320, 34); lv_clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(BG2), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_50, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(CARD_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 0, "Breakout", TEXTO, &lv_font_montserrat_14);
    lbl(bar, 250, 2, "Nivel 3", VERDE, &lv_font_unscii_8);

    /* HUD: tres tarjetas */
    lv_obj_t *hudbox = lv_obj_create(v);
    lv_obj_set_pos(hudbox, 10, 38); lv_obj_set_size(hudbox, 300, 44); lv_clean(hudbox);
    lv_obj_set_style_bg_opa(hudbox, LV_OPA_TRANSP, 0);
    static const char *titulos[3] = { "Puntuacion", "Record", "Bloques" };
    for (int i = 0; i < 3; i++)
    {
        lv_obj_t *card = lv_obj_create(hudbox);
        lv_obj_set_pos(card, i * 102, 0); lv_obj_set_size(card, 94, 44); lv_clean(card);
        lv_obj_set_style_radius(card, 10, 0);
        lv_obj_set_style_bg_color(card, lv_color_hex(CARD_BG), 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_border_color(card, lv_color_hex(CARD_BD), 0);
        lbl(card, 0, 2, titulos[i], MUTED, &lv_font_unscii_8);
        /* centro aproximado de la tarjeta */
        lv_obj_t *val = lbl(card, 30, 18, "0", TEXTO, &lv_font_montserrat_14);
        if (i == 0) s->pts_l = val;
        else if (i == 1) s->rec_l = val;
        else s->blo_l = val;
    }
    /* el valor del record se alinea a la derecha dentro de su tarjeta */
    lv_obj_set_x(s->rec_l, 38);

    /* campo de juego */
    lv_obj_t *campo = lv_obj_create(v);
    lv_obj_set_pos(campo, FIELD_X, FIELD_Y);
    lv_obj_set_size(campo, FIELD_W, FIELD_H);
    lv_clean(campo);
    lv_obj_set_style_radius(campo, 14, 0);
    lv_obj_set_style_bg_color(campo, lv_color_hex(GAME_BG), 0);
    lv_obj_set_style_border_width(campo, 1, 0);
    lv_obj_set_style_border_color(campo, lv_color_hex(GAME_BD), 0);

    /* vidas en la esquina superior derecha del campo */
    s->vidas_l = lbl(campo, FIELD_W - 46, 10, "3", VERDE, &lv_font_unscii_8);

    /* ladrillos */
    for (int r = 0; r < ROWS; r++)
    {
        for (int c = 0; c < COLS; c++)
        {
            lv_obj_t *b = lv_obj_create(campo);
            lv_obj_set_pos(b, BX0 + c * (BW + BGAP), BY0 + r * (BH + BGAP));
            lv_obj_set_size(b, BW, BH);
            lv_clean(b);
            lv_obj_set_style_radius(b, 4, 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(FILA_COL[r]), 0);
            if (!PATRON[r][c]) lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
            s->brick[r][c] = b;
        }
    }

    /* pelota blanca 10x10 redonda */
    s->ball = lv_obj_create(campo);
    lv_obj_set_pos(s->ball, s->bx, s->by);
    lv_obj_set_size(s->ball, BALL_S, BALL_S);
    lv_clean(s->ball);
    lv_obj_set_style_radius(s->ball, 5, 0);
    lv_obj_set_style_bg_color(s->ball, lv_color_hex(BLANCO), 0);

    /* paleta degradada */
    s->pad = lv_obj_create(campo);
    lv_obj_set_pos(s->pad, s->pal_x, PAD_Y);
    lv_obj_set_size(s->pad, PAD_W, PAD_H);
    lv_clean(s->pad);
    lv_obj_set_style_radius(s->pad, 999, 0);
    lv_obj_set_style_bg_color(s->pad, lv_color_hex(PAD1), 0);
    lv_obj_set_style_bg_grad_color(s->pad, lv_color_hex(PAD2), 0);
    lv_obj_set_style_bg_grad_dir(s->pad, LV_GRAD_DIR_HOR, 0);

    /* mensaje de fin */
    s->msg = lbl(campo, 88, FIELD_H / 2, "", VERDE, &lv_font_montserrat_18);

    /* pista inferior */
    lv_obj_t *hint = lv_obj_create(v);
    lv_obj_set_pos(hint, 0, 446); lv_obj_set_size(hint, 320, 34); lv_clean(hint);
    lv_obj_set_style_bg_color(hint, lv_color_hex(BG2), 0);
    lv_obj_set_style_bg_opa(hint, LV_OPA_50, 0);
    lv_obj_set_style_border_width(hint, 1, 0);
    lv_obj_set_style_border_color(hint, lv_color_hex(CARD_BD), 0);
    lv_obj_set_style_border_side(hint, LV_BORDER_SIDE_TOP, 0);
    lbl(hint, 36, 2, "Desliza para mover la paleta", MUTED, &lv_font_unscii_8);

    /* deslizar sobre la pantalla mueve la paleta */
    lv_obj_add_event_cb(v, deslizar, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(v, deslizar, LV_EVENT_PRESSING, NULL);

    hud(s);
    s->timer = lv_timer_create(tick, 25, NULL);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s->timer);
    return v;
}
