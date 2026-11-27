/* =====================================================================
 * app_snake.c — vista fiel a snake.html:
 * barra 34 px "Snake / En juego", tres tarjetas (Puntos, Longitud,
 * Record), arena 16x16 sobre fondo #07140d con serpiente verde y comida
 * roja, D-pad de 4 flechas y botones laterales "Pausa" y "Reiniciar".
 * Reglas reales: come y crece, choque con pared o consigo mismo = fin.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP     0x121B2FUL
#define C_BOT     0x0B1220UL
#define C_BAR     0x1A2433UL
#define C_CARD    0x1A2433UL
#define C_TEXT    0xEAF2FFUL
#define C_MUTED   0x9FB3D1UL
#define C_VERDE   0x6EE7B7UL
#define C_BODY    0x10B981UL
#define C_HEAD    0x34D399UL
#define C_COMIDA  0xEF4444UL
#define C_BRILLO  0xFDA4AFUL
#define C_ARENA   0x07140DUL
#define C_REJILLA 0x0F1E16UL
#define C_BORDEA  0x1C3A2CUL
#define C_KEY     0x1E2633UL
#define C_KEYBD   0x2C394BUL

#define N    16
#define AW  300
#define AH  250
#define AX  10
#define AY  92

/* serpiente inicial: 3 celdas, cabeza en 6,4 */
static const int INI_X[3] = {6, 5, 4};
static const int INI_Y[3] = {4, 4, 4};

typedef struct {
    int cx[N * N], cy[N * N], len, dx, dy, fx, fy;
    int pts, rec, pausa, fin;
    lv_obj_t *v, *cv, *estado, *msg;
    lv_obj_t *pts_l, *len_l, *rec_l, *pausa_b;
    void *buf;
    lv_timer_t *tm;
} sn_state;
static sn_state *g_sn;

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
    lv_clean(l);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

static void comida(sn_state *s)
{
    int x, y, k;
    if (s->len >= N * N)
    {
        s->fx = -1;
        s->fy = -1;
        return;
    }
    do {
        x = rand() % N;
        y = rand() % N;
        k = 0;
        while (k < s->len && !(s->cx[k] == x && s->cy[k] == y)) k++;
    } while (k < s->len);
    s->fx = x;
    s->fy = y;
}

static void pintar(sn_state *s)
{
    lv_draw_rect_dsc_t d;
    int i, x, y;
    char b[16];

    lv_canvas_fill_bg(s->cv, lv_color_hex(C_ARENA), LV_OPA_COVER);
    lv_draw_rect_dsc_init(&d);
    d.radius = 0;
    d.border_width = 0;
    d.shadow_width = 0;
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = lv_color_hex(C_REJILLA);
    for (i = 1; i < N; i++)
    {
        int p = (i * AW) / N;
        int q = (i * AH) / N;
        lv_canvas_draw_rect(s->cv, p, 0, 1, AH, &d);
        lv_canvas_draw_rect(s->cv, 0, q, AW, 1, &d);
    }

    /* comida: circulo rojo con brillo en la esquina superior izquierda */
    if (s->fx >= 0 && s->fy >= 0)
    {
        x = (s->fx * AW) / N;
        y = (s->fy * AH) / N;
        d.bg_color = lv_color_hex(C_COMIDA);
        lv_canvas_draw_rect(s->cv, x + 6, y + 5, 7, 7, &d);
        d.bg_color = lv_color_hex(C_BRILLO);
        lv_canvas_draw_rect(s->cv, x + 8, y + 7, 3, 3, &d);
    }

    /* cuerpo: de la cola a la cabeza para que la cabeza quede encima */
    for (i = s->len - 1; i >= 0; i--)
    {
        x = (s->cx[i] * AW) / N + 1;
        y = (s->cy[i] * AH) / N + 1;
        d.radius = (i == 0) ? 5 : 4;
        d.bg_color = lv_color_hex(i == 0 ? C_HEAD : C_BODY);
        d.border_width = (i == 0) ? 0 : 1;
        d.border_color = lv_color_hex(C_HEAD);
        d.border_opa = LV_OPA_40;
        lv_canvas_draw_rect(s->cv, x, y, AW / N - 2, AH / N - 2, &d);
    }
    d.border_width = 0;

    snprintf(b, sizeof b, "%d", s->pts);
    lv_label_set_text(s->pts_l, b);
    snprintf(b, sizeof b, "%d", s->len);
    lv_label_set_text(s->len_l, b);
    snprintf(b, sizeof b, "%d", s->rec);
    lv_label_set_text(s->rec_l, b);
}

static void estado(sn_state *s)
{
    if (s->fin)
    {
        lv_label_set_text(s->estado, "FIN");
        lv_obj_set_style_text_color(s->estado, lv_color_hex(C_COMIDA), 0);
        lv_label_set_text(s->msg, "FIN - REINICIA");
        lv_obj_set_style_text_color(s->msg, lv_color_hex(C_COMIDA), 0);
    }
    else if (s->pausa)
    {
        lv_label_set_text(s->estado, "PAUSA");
        lv_obj_set_style_text_color(s->estado, lv_color_hex(C_MUTED), 0);
        lv_label_set_text(s->msg, "PAUSA");
        lv_obj_set_style_text_color(s->msg, lv_color_hex(C_MUTED), 0);
    }
    else
    {
        lv_label_set_text(s->estado, "EN JUEGO");
        lv_obj_set_style_text_color(s->estado, lv_color_hex(C_VERDE), 0);
        lv_label_set_text(s->msg, "");
    }
}

static void tick(lv_timer_t *t)
{
    sn_state *s = g_sn;
    int nx, ny, come, i, tope;
    (void)t;
    if (!s || s->fin || s->pausa) return;

    nx = s->cx[0] + s->dx;
    ny = s->cy[0] + s->dy;
    if (nx < 0 || nx >= N || ny < 0 || ny >= N)
    {
        s->fin = 1;
        estado(s);
        return;
    }
    come = (nx == s->fx && ny == s->fy);
    tope = come ? s->len : s->len - 1;
    for (i = 0; i < tope; i++)
    {
        if (s->cx[i] == nx && s->cy[i] == ny)
        {
            s->fin = 1;
            estado(s);
            return;
        }
    }

    if (come)
    {
        for (i = s->len; i > 0; i--)
        {
            s->cx[i] = s->cx[i - 1];
            s->cy[i] = s->cy[i - 1];
        }
        if (s->len < N * N) s->len++;
        s->pts += 10;
        if (s->pts > s->rec) s->rec = s->pts;
        comida(s);
    }
    else
    {
        for (i = s->len - 1; i > 0; i--)
        {
            s->cx[i] = s->cx[i - 1];
            s->cy[i] = s->cy[i - 1];
        }
    }
    s->cx[0] = nx;
    s->cy[0] = ny;
    pintar(s);
}

static void direccion(lv_event_t *e)
{
    sn_state *s = g_sn;
    int d;
    if (!s) return;
    d = (int)(intptr_t)lv_event_get_user_data(e);
    if (s->fin) return;
    if (d == 0 && s->dx != 0) { s->dx = 0;  s->dy = -1; }
    if (d == 1 && s->dx != 0) { s->dx = 0;  s->dy = 1;  }
    if (d == 2 && s->dy != 0) { s->dx = -1; s->dy = 0;  }
    if (d == 3 && s->dy != 0) { s->dx = 1;  s->dy = 0;  }
}

static void pausa_event(lv_event_t *e)
{
    sn_state *s = g_sn;
    lv_obj_t *b = e ? lv_event_get_target(e) : NULL;
    (void)e;
    if (!s || s->fin) return;
    s->pausa = !s->pausa;
    if (b && lv_obj_get_child_cnt(b) > 0)
        lv_label_set_text(lv_obj_get_child(b, 0), s->pausa ? "Seguir" : "Pausa");
    estado(s);
}

static void reiniciar(sn_state *s)
{
    int i;
    s->len = 3;
    s->dx = 1;
    s->dy = 0;
    s->pts = 0;
    s->pausa = 0;
    s->fin = 0;
    for (i = 0; i < 3; i++) { s->cx[i] = INI_X[i]; s->cy[i] = INI_Y[i]; }
    s->fx = 10;
    s->fy = 1;
    if (s->pausa_b && lv_obj_get_child_cnt(s->pausa_b) > 0)
        lv_label_set_text(lv_obj_get_child(s->pausa_b, 0), "Pausa");
    estado(s);
    pintar(s);
}

static void reiniciar_event(lv_event_t *e)
{
    (void)e;
    if (g_sn) reiniciar(g_sn);
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

static void borrar_estado(lv_event_t *e)
{
    sn_state *s = (sn_state *)lv_event_get_user_data(e);
    if (!s) return;
    if (s->buf) psram_free(s->buf);
    if (g_sn == s) g_sn = NULL;
    psram_free(s);
}

static lv_obj_t *boton(lv_obj_t *p, int x, int y, int w, int h,
                       const char *txt, uint32_t bg, uint32_t bd)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_clean(b);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(bd), 0);
    lv_obj_t *l = lv_label_create(b);
    lv_clean(l);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(C_TEXT), 0);
    lv_obj_center(l);
    return b;
}

lv_obj_t *app_snake(lv_obj_t *parent)
{
    sn_state *s;
    lv_obj_t *v, *bar, *stats, *arena, *dpad, *pad, *cir;
    static const char *tit[3] = { "Puntos", "Longitud", "Record" };
    int i;

    if (g_sn && g_sn->v) lv_obj_del(g_sn->v);
    s = (sn_state *)psram_malloc(sizeof(sn_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_sn = s;
    s->rec = 245;
    s->buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(AW, AH));
    if (!s->buf) { psram_free(s); g_sn = NULL; return NULL; }

    v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    s->v = v;
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* barra superior */
    bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0); lv_obj_set_size(bar, 320, 34); lv_clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_50, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 0, "Snake", C_TEXT, &lv_font_montserrat_14);
    cir = lv_obj_create(bar);
    lv_obj_set_pos(cir, 226, 14); lv_obj_set_size(cir, 6, 6); lv_clean(cir);
    lv_obj_set_style_radius(cir, 3, 0);
    lv_obj_set_style_bg_color(cir, lv_color_hex(C_VERDE), 0);
    s->estado = lbl(bar, 238, 0, "EN JUEGO", C_VERDE, &lv_font_unscii_8);

    /* tres tarjetas de estadisticas */
    stats = lv_obj_create(v);
    lv_obj_set_pos(stats, 10, 42); lv_obj_set_size(stats, 300, 42); lv_clean(stats);
    lv_obj_set_style_bg_opa(stats, LV_OPA_TRANSP, 0);
    for (i = 0; i < 3; i++)
    {
        lv_obj_t *c = lv_obj_create(stats);
        lv_obj_set_pos(c, i * 102, 0); lv_obj_set_size(c, 94, 42); lv_clean(c);
        lv_obj_set_style_radius(c, 10, 0);
        lv_obj_set_style_bg_color(c, lv_color_hex(C_CARD), 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(C_BAR), 0);
        lbl(c, 27, 4, tit[i], C_MUTED, &lv_font_unscii_8);
        if (i == 0) s->pts_l = lbl(c, 36, 20, "0", C_TEXT, &lv_font_montserrat_14);
        else if (i == 1) s->len_l = lbl(c, 38, 20, "3", C_TEXT, &lv_font_montserrat_14);
        else s->rec_l = lbl(c, 36, 20, "245", C_VERDE, &lv_font_montserrat_14);
    }

    /* arena 16x16 dibujada en un canvas (mas fiel y mas ligera que 256 objetos) */
    arena = lv_obj_create(v);
    lv_obj_set_pos(arena, AX - 1, AY - 1); lv_obj_set_size(arena, AW + 2, AH + 2);
    lv_clean(arena);
    lv_obj_set_style_radius(arena, 14, 0);
    lv_obj_set_style_bg_color(arena, lv_color_hex(C_ARENA), 0);
    lv_obj_set_style_border_width(arena, 1, 0);
    lv_obj_set_style_border_color(arena, lv_color_hex(C_BORDEA), 0);
    s->cv = lv_canvas_create(arena);
    lv_obj_set_pos(s->cv, 1, 1);
    lv_obj_set_size(s->cv, AW, AH);
    lv_canvas_set_buffer(s->cv, s->buf, AW, AH, LV_IMG_CF_TRUE_COLOR);
    lv_clean(s->cv);
    s->msg = lbl(arena, 86, AH / 2 - 12, "", C_COMIDA, &lv_font_montserrat_18);

    /* D-pad inferior: Pausa | 4 flechas | Reiniciar */
    dpad = lv_obj_create(v);
    lv_obj_set_pos(dpad, 0, 350); lv_obj_set_size(dpad, 320, 130); lv_clean(dpad);
    lv_obj_set_style_bg_color(dpad, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_opa(dpad, LV_OPA_50, 0);
    lv_obj_set_style_border_width(dpad, 1, 0);
    lv_obj_set_style_border_color(dpad, lv_color_hex(C_BAR), 0);
    lv_obj_set_style_border_side(dpad, LV_BORDER_SIDE_TOP, 0);

    lv_obj_t *bp = boton(dpad, 8, 45, 60, 40, "Pausa", 0x15304A, 0x2C5A82);
    s->pausa_b = bp;
    lv_obj_add_event_cb(bp, pausa_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *br = boton(dpad, 252, 45, 60, 40, "Reiniciar", 0x15304A, 0x2C5A82);
    lv_obj_add_event_cb(br, reiniciar_event, LV_EVENT_CLICKED, NULL);

    pad = lv_obj_create(dpad);
    lv_obj_set_pos(pad, 100, 10); lv_obj_set_size(pad, 120, 110); lv_clean(pad);
    lv_obj_set_style_bg_opa(pad, LV_OPA_TRANSP, 0);
    {
        static const char *sym[4] = { LV_SYMBOL_UP, LV_SYMBOL_DOWN,
                                      LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT };
        int px[4] = { 43, 43, 0, 86 };
        int py[4] = { 0, 76, 38, 38 };
        for (i = 0; i < 4; i++)
        {
            lv_obj_t *k = lv_btn_create(pad);
            lv_obj_set_pos(k, px[i], py[i]); lv_obj_set_size(k, 34, 34); lv_clean(k);
            lv_obj_set_style_radius(k, 8, 0);
            lv_obj_set_style_bg_color(k, lv_color_hex(C_KEY), 0);
            lv_obj_set_style_border_width(k, 1, 0);
            lv_obj_set_style_border_color(k, lv_color_hex(C_KEYBD), 0);
            lv_obj_t *l = lv_label_create(k);
            lv_clean(l);
            lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
            lv_label_set_text(l, sym[i]);
            lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
            lv_obj_set_style_text_color(l, lv_color_hex(C_TEXT), 0);
            lv_obj_center(l);
            lv_obj_add_event_cb(k, direccion, LV_EVENT_CLICKED,
                                (void *)(intptr_t)i);
        }
    }

    reiniciar(s);
    s->tm = lv_timer_create(tick, 180, NULL);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s->tm);
    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, s);
    return v;
}
