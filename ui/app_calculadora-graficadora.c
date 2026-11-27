/* =====================================================================
 * app_calculadora-graficadora.c — graficadora 2D funcional.
 * Permite definir varias ecuaciones y=f(x), cada una con color aleatorio,
 * verlas en un grafico con zoom (+/-) y eje. Soporta edicion y borrado.
 * Teclado estilo wifi-redes + fila de simbolos matematicos.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include <math.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_BG1    0x121B2FUL
#define C_BG2    0x0B1220UL
#define C_BAR_BD 0x2A3444UL
#define C_TEXTO  0xEAF2FFUL
#define C_MUTED  0x9FB3D1UL
#define C_FUNCS  0x1A2539UL
#define C_GRAF   0x08101DUL
#define C_GRAF_BD 0x2A3444UL
#define C_REJILLA 0x182231UL
#define C_EJE    0x5A6676UL
#define C_LEYENDA 0x0B1018UL
#define C_BTN    0x202B3DUL
#define C_BTN_BD 0x2A3649UL
#define C_KEYBG  0x0E1726UL

#define GW 280
#define GH 230
#define GX 20
#define GY 100

#define MAX_EQ 8
#define MAX_EXPR 64

static const uint32_t COLORS[] = {0x4DA3FFUL, 0x34D399UL, 0xFB7185UL,
                                  0xFBBF24UL, 0xA78BFAUL, 0x38BDF8UL,
                                  0xF472B6UL, 0x4ADE80UL};

typedef struct {
    char expr[MAX_EXPR];
    uint32_t color;
    int active;
} equation;

typedef struct {
    equation eqs[MAX_EQ];
    int neq;
    int edit_idx;  /* -1 = nueva, >=0 = editando */
    int xr, yr;
    lv_obj_t *cv;
    void *buf;
    lv_obj_t *list;
    lv_obj_t *panel;
    lv_obj_t *ta;
    lv_obj_t *kb;
    lv_obj_t *rx, *ry;
} graf;
static graf *g_graf;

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

/* ---- parser de expresiones y=f(x) ---- */
/* Preprocesa multiplicacion implicita: 2x -> 2*x, 2(x+1) -> 2*(x+1) */

static void preprocess(const char *src, char *dst, int dstsz)
{
    int i = 0, j = 0;
    int len = strlen(src);
    while (i < len && j < dstsz - 2)
    {
        char c = src[i];
        dst[j++] = c;
        /* insertar * si hace falta */
        if (i + 1 < len)
        {
            char next = src[i + 1];
            int c_is_digit = (c >= '0' && c <= '9');
            int c_is_var = (c == 'x' || c == 'X');
            int c_is_close = (c == ')');
            int next_is_digit = (next >= '0' && next <= '9');
            int next_is_var = (next == 'x' || next == 'X');
            int next_is_open = (next == '(');
            int next_is_func = (next == 's' || next == 'c' || next == 't' ||
                                next == 'a' || next == 'l');
            if ((c_is_digit || c_is_var || c_is_close) &&
                (next_is_digit || next_is_var || next_is_open || next_is_func))
            {
                dst[j++] = '*';
            }
        }
        i++;
    }
    dst[j] = '\0';
}

typedef struct { const char *s; int pos; double xval; } parser;

static void skipws(parser *p) { while (p->s[p->pos] == ' ' || p->s[p->pos] == '\t') p->pos++; }

static double parse_expr(parser *p);

static double parse_num(parser *p)
{
    skipws(p);
    int start = p->pos;
    while (p->s[p->pos] >= '0' && p->s[p->pos] <= '9') p->pos++;
    if (p->s[p->pos] == '.') { p->pos++; while (p->s[p->pos] >= '0' && p->s[p->pos] <= '9') p->pos++; }
    if (p->pos == start) return 0;
    char tmp[32]; int l = p->pos - start; if (l > 31) l = 31;
    memcpy(tmp, p->s + start, l); tmp[l] = '\0';
    /* parseo manual (atof no disponible) */
    double v = 0, frac = 0, div = 1;
    int i = 0, neg = 0, in_frac = 0;
    if (tmp[i] == '-') { neg = 1; i++; }
    if (tmp[i] == '+') i++;
    while (tmp[i] != '\0') {
        if (tmp[i] == '.') { in_frac = 1; i++; continue; }
        if (tmp[i] < '0' || tmp[i] > '9') break;
        if (in_frac) { div *= 10; frac += (tmp[i] - '0') / div; }
        else v = v * 10 + (tmp[i] - '0');
        i++;
    }
    v += frac;
    return neg ? -v : v;
}

static double parse_primary(parser *p)
{
    skipws(p);
    if (p->s[p->pos] == '(') { p->pos++; double v = parse_expr(p); skipws(p); if (p->s[p->pos] == ')') p->pos++; return v; }
    if (p->s[p->pos] == '-') { p->pos++; return -parse_primary(p); }
    if (p->s[p->pos] == '+') { p->pos++; return parse_primary(p); }
    const char *funcs[] = {"sin","cos","tan","sqrt","abs"};
    for (int i = 0; i < 5; i++)
    {
        int len = strlen(funcs[i]);
        if (strncmp(p->s + p->pos, funcs[i], len) == 0)
        {
            p->pos += len;
            skipws(p);
            if (p->s[p->pos] == '(') p->pos++;
            double a = parse_expr(p);
            skipws(p);
            if (p->s[p->pos] == ')') p->pos++;
            if (i == 0) return sin(a);
            if (i == 1) return cos(a);
            if (i == 2) return tan(a);
            if (i == 3) return (a >= 0) ? sqrt(a) : 0;
            return (a < 0) ? -a : a;
        }
    }
    if (p->s[p->pos] == 'x' || p->s[p->pos] == 'X') { p->pos++; return p->xval; }
    return parse_num(p);
}

static double parse_pow(parser *p)
{
    double base = parse_primary(p);
    skipws(p);
    if (p->s[p->pos] == '^') { p->pos++; double e = parse_pow(p); return pow(base, e); }
    return base;
}

static double parse_muldiv(parser *p)
{
    double v = parse_pow(p);
    for (;;) {
        skipws(p);
        if (p->s[p->pos] == '*') { p->pos++; v *= parse_pow(p); }
        else if (p->s[p->pos] == '/') { p->pos++; double d = parse_pow(p); v = (d != 0) ? v / d : 0; }
        else break;
    }
    return v;
}

static double parse_expr(parser *p)
{
    double v = parse_muldiv(p);
    for (;;) {
        skipws(p);
        if (p->s[p->pos] == '+') { p->pos++; v += parse_muldiv(p); }
        else if (p->s[p->pos] == '-') { p->pos++; v -= parse_muldiv(p); }
        else break;
    }
    return v;
}

static double eval_expr(const char *expr, double x)
{
    char buf[MAX_EXPR * 2];
    preprocess(expr, buf, sizeof(buf));
    parser p; p.s = buf; p.pos = 0; p.xval = x;
    if (!expr || !expr[0]) return 0;
    return parse_expr(&p);
}

/* ---- dibujo ---- */
static void row_click(lv_event_t *e);
static void del_eq(lv_event_t *e);

static void repintar(graf *s)
{
    lv_canvas_fill_bg(s->cv, lv_color_hex(C_GRAF), LV_OPA_COVER);
    lv_draw_rect_dsc_t rd;
    lv_draw_rect_dsc_init(&rd);
    rd.bg_color = lv_color_hex(C_REJILLA);
    rd.bg_opa = LV_OPA_COVER;
    rd.border_width = 0; rd.radius = 0; rd.shadow_width = 0;
    for (int x = 24; x < GW; x += 24) lv_canvas_draw_rect(s->cv, x, 0, 1, GH, &rd);
    for (int y = 24; y < GH; y += 24) lv_canvas_draw_rect(s->cv, 0, y, GW, 1, &rd);

    lv_draw_line_dsc_t ad;
    lv_draw_line_dsc_init(&ad);
    ad.color = lv_color_hex(C_EJE); ad.width = 2;
    lv_point_t ex[2] = {{0, GH/2}, {GW, GH/2}};
    lv_point_t ey[2] = {{GW/2, 0}, {GW/2, GH}};
    lv_canvas_draw_line(s->cv, ex, 2, &ad);
    lv_canvas_draw_line(s->cv, ey, 2, &ad);

    for (int e = 0; e < s->neq; e++)
    {
        if (!s->eqs[e].active) continue;
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = lv_color_hex(s->eqs[e].color);
        d.width = 2;
        lv_point_t pts[GW];
        for (int i = 0; i < GW; i++)
        {
            double x = -s->xr + (2.0 * s->xr) * i / (GW - 1);
            double y = eval_expr(s->eqs[e].expr, x);
            int py = (int)((s->yr - y) * GH / (2.0 * s->yr));
            if (py < -100) py = -100;
            if (py > GH + 100) py = GH + 100;
            pts[i].x = i;
            pts[i].y = py;
        }
        lv_canvas_draw_line(s->cv, pts, GW, &d);
    }

    char b[40];
    snprintf(b, sizeof b, "X:[-%d,%d] Y:[-%d,%d]", s->xr, s->xr, s->yr, s->yr);
    lv_label_set_text(s->rx, b);
}

static void refresh_list(graf *s)
{
    if (!s->list) return;
    lv_obj_clean(s->list);
    for (int i = 0; i < s->neq; i++)
    {
        if (!s->eqs[i].active) continue;
        lv_obj_t *row = lv_obj_create(s->list);
        lv_obj_set_size(row, 296, 26);
        limpio(row);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x141F30UL), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 6, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x202B3AUL), 0);
        lv_obj_set_user_data(row, (void *)(intptr_t)i);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row, row_click, LV_EVENT_CLICKED, s);

        /* color dot */
        lv_obj_t *dot = lv_obj_create(row);
        lv_obj_set_pos(dot, 6, 8); lv_obj_set_size(dot, 10, 10);
        limpio(dot); lv_obj_set_style_radius(dot, 5, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(s->eqs[i].color), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lbl(row, 22, 6, s->eqs[i].expr, C_TEXTO, &lv_font_unscii_8);

        /* delete button */
        lv_obj_t *del = lv_btn_create(row);
        lv_obj_set_pos(del, 260, 3); lv_obj_set_size(del, 30, 20);
        lv_obj_set_style_pad_all(del, 0, 0);
        lv_obj_set_style_border_width(del, 0, 0);
        lv_obj_set_style_outline_width(del, 0, 0);
        lv_obj_set_style_shadow_width(del, 0, 0);
        lv_obj_clear_flag(del, LV_OBJ_FLAG_SCROLLABLE);
        /* NO bubble: para que el toque no se propague a la fila */
        lv_obj_set_style_radius(del, 4, 0);
        lv_obj_set_style_bg_color(del, lv_color_hex(0x3A4557UL), 0);
        lv_obj_set_style_bg_opa(del, LV_OPA_COVER, 0);
        lv_obj_add_flag(del, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *dll = lv_label_create(del);
        lv_obj_set_pos(dll, 0, 4);
        lv_label_set_text(dll, "X");
        lv_obj_set_style_text_font(dll, &lv_font_unscii_8, 0);
        lv_obj_set_style_text_color(dll, lv_color_hex(C_TEXTO), 0);
        lv_obj_clear_flag(dll, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(del, (void *)(intptr_t)i);
        lv_obj_add_event_cb(del, del_eq, LV_EVENT_CLICKED, s);
    }
}

static void row_click(lv_event_t *e)
{
    graf *s = (graf *)lv_event_get_user_data(e);
    if (!s) return;
    int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    if (idx < 0 || idx >= s->neq || !s->eqs[idx].active) return;
    /* edit */
    s->edit_idx = idx;
    if (s->panel) lv_obj_clear_flag(s->panel, LV_OBJ_FLAG_HIDDEN);
    if (s->ta) {
        lv_textarea_set_text(s->ta, s->eqs[idx].expr);
        lv_keyboard_set_textarea(s->kb, s->ta);
        lv_obj_clear_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
    }
}

static void del_eq(lv_event_t *e)
{
    graf *s = (graf *)lv_event_get_user_data(e);
    if (!s) return;
    int idx = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    if (idx < 0 || idx >= s->neq) return;
    /* remove */
    for (int i = idx; i < s->neq - 1; i++) s->eqs[i] = s->eqs[i + 1];
    s->neq--;
    if (s->neq < 0) s->neq = 0;
    refresh_list(s);
    repintar(s);
}

static void zoom_in(lv_event_t *e)
{
    (void)e;
    if (!g_graf) return;
    if (g_graf->xr > 2) g_graf->xr /= 2;
    if (g_graf->yr > 1) g_graf->yr /= 2;
    repintar(g_graf);
}

static void zoom_out(lv_event_t *e)
{
    (void)e;
    if (!g_graf) return;
    if (g_graf->xr < 100) g_graf->xr *= 2;
    if (g_graf->yr < 50) g_graf->yr *= 2;
    repintar(g_graf);
}

static void add_eq_click(lv_event_t *e)
{
    (void)e;
    if (!g_graf) return;
    if (g_graf->neq >= MAX_EQ) return;
    g_graf->edit_idx = -1;
    if (g_graf->panel) lv_obj_clear_flag(g_graf->panel, LV_OBJ_FLAG_HIDDEN);
    if (g_graf->ta) {
        lv_textarea_set_text(g_graf->ta, "");
        lv_keyboard_set_textarea(g_graf->kb, g_graf->ta);
        lv_obj_clear_flag(g_graf->kb, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ok_eq(lv_event_t *e)
{
    (void)e;
    if (!g_graf) return;
    if (!g_graf->ta) return;
    const char *t = lv_textarea_get_text(g_graf->ta);
    if (!t || !t[0]) return;
    if (g_graf->edit_idx >= 0)
    {
        snprintf(g_graf->eqs[g_graf->edit_idx].expr, MAX_EXPR, "%s", t);
    }
    else
    {
        int idx = g_graf->neq;
        if (idx >= MAX_EQ) return;
        snprintf(g_graf->eqs[idx].expr, MAX_EXPR, "%s", t);
        g_graf->eqs[idx].color = COLORS[rand() % 8];
        g_graf->eqs[idx].active = 1;
        g_graf->neq++;
    }
    if (g_graf->panel) lv_obj_add_flag(g_graf->panel, LV_OBJ_FLAG_HIDDEN);
    if (g_graf->kb) lv_obj_add_flag(g_graf->kb, LV_OBJ_FLAG_HIDDEN);
    refresh_list(g_graf);
    repintar(g_graf);
}

static void cancel_eq(lv_event_t *e)
{
    (void)e;
    if (!g_graf) return;
    if (g_graf->panel) lv_obj_add_flag(g_graf->panel, LV_OBJ_FLAG_HIDDEN);
    if (g_graf->kb) lv_obj_add_flag(g_graf->kb, LV_OBJ_FLAG_HIDDEN);
}

static void kb_ready(lv_event_t *e)
{
    (void)e;
    ok_eq(NULL);
}

static void ta_focus(lv_event_t *e)
{
    (void)e;
    if (!g_graf || !g_graf->kb || !g_graf->ta) return;
    lv_keyboard_set_textarea(g_graf->kb, g_graf->ta);
    lv_obj_clear_flag(g_graf->kb, LV_OBJ_FLAG_HIDDEN);
}

static void borrar(lv_event_t *e)
{
    (void)e;
    if (g_graf && g_graf->buf) psram_free(g_graf->buf);
    if (g_graf) psram_free(g_graf);
    g_graf = NULL;
}

/* symbol button handler */
static void sym_click(lv_event_t *e)
{
    if (!g_graf || !g_graf->ta) return;
    lv_obj_t *btn = lv_event_get_target(e);
    const char *sym = (const char *)lv_obj_get_user_data(btn);
    if (!sym) return;
    lv_textarea_add_text(g_graf->ta, sym);
}

lv_obj_t *app_calculadora_graficadora(lv_obj_t *parent)
{
    graf *s = (graf *)psram_malloc(sizeof(graf));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_graf = s;
    s->xr = 10;
    s->yr = 5;
    s->neq = 0;
    s->edit_idx = -1;
    s->buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(GW, GH));
    if (!s->buf) { psram_free(s); g_graf = NULL; return NULL; }

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    limpio(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_BG1), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);

    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0); lv_obj_set_size(bar, 320, 34); limpio(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 10, "Graficadora", C_TEXTO, NULL);
    lbl(bar, 250, 10, "y=f(x)", C_MUTED, &lv_font_unscii_8);

    /* lista de ecuaciones (scrollable) */
    s->list = lv_obj_create(v);
    lv_obj_set_pos(s->list, 10, 40);
    lv_obj_set_size(s->list, 300, 50);
    limpio(s->list);
    lv_obj_set_style_bg_opa(s->list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s->list, 0, 0);
    lv_obj_set_flex_flow(s->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(s->list, 4, 0);
    lv_obj_set_scroll_dir(s->list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s->list, LV_SCROLLBAR_MODE_AUTO);

    /* grafico */
    s->cv = lv_canvas_create(v);
    lv_obj_set_pos(s->cv, GX, GY);
    lv_obj_set_size(s->cv, GW, GH);
    limpio(s->cv);
    lv_canvas_set_buffer(s->cv, s->buf, GW, GH, LV_IMG_CF_TRUE_COLOR);

    /* rangos */
    s->rx = lbl(v, 10, GY + GH + 4, "X:[-10,10]", C_MUTED, &lv_font_unscii_8);
    s->ry = lbl(v, 160, GY + GH + 4, "Y:[-5,5]", C_MUTED, &lv_font_unscii_8);

    /* botones */
    static const char *ctl[] = {"+", "-", "Agregar"};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *b = lv_btn_create(v);
        lv_obj_set_pos(b, 10 + i * 104, 432);
        lv_obj_set_size(b, 98, 36);
        limpio(b);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(C_BTN), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(C_BTN_BD), 0);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, ctl[i]);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(C_TEXTO), 0);
        lv_obj_center(l);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        if (i == 0) lv_obj_add_event_cb(b, zoom_in, LV_EVENT_CLICKED, NULL);
        else if (i == 1) lv_obj_add_event_cb(b, zoom_out, LV_EVENT_CLICKED, NULL);
        else lv_obj_add_event_cb(b, add_eq_click, LV_EVENT_CLICKED, NULL);
    }

    /* panel de entrada (oculto) */
    s->panel = lv_obj_create(v);
    lv_obj_set_pos(s->panel, 8, 90);
    lv_obj_set_size(s->panel, 304, 160);
    limpio(s->panel);
    lv_obj_set_style_bg_color(s->panel, lv_color_hex(C_KEYBG), 0);
    lv_obj_set_style_bg_opa(s->panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s->panel, 1, 0);
    lv_obj_set_style_border_color(s->panel, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_radius(s->panel, 10, 0);
    lbl(s->panel, 10, 6, "Ecuacion y=f(x):", C_TEXTO, NULL);

    s->ta = lv_textarea_create(s->panel);
    lv_obj_set_pos(s->ta, 10, 26);
    lv_obj_set_size(s->ta, 284, 34);
    limpio(s->ta);
    lv_obj_set_style_bg_color(s->ta, lv_color_hex(0x162136UL), 0);
    lv_obj_set_style_border_width(s->ta, 1, 0);
    lv_obj_set_style_border_color(s->ta, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_radius(s->ta, 8, 0);
    lv_obj_set_style_pad_left(s->ta, 8, 0);
    lv_obj_set_style_pad_top(s->ta, 6, 0);
    lv_obj_set_style_text_font(s->ta, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s->ta, lv_color_hex(C_TEXTO), 0);
    lv_textarea_set_one_line(s->ta, true);
    lv_obj_add_event_cb(s->ta, ta_focus, LV_EVENT_FOCUSED, s);

    /* fila de simbolos matematicos */
    static const char *syms[] = {"^", "*", "/", "(", ")", "sin", "cos", "tan", "sqrt", "abs"};
    for (int i = 0; i < 10; i++) {
        lv_obj_t *sb = lv_btn_create(s->panel);
        int col = i % 5, row = i / 5;
        lv_obj_set_pos(sb, 4 + col * 58, 64 + row * 26);
        lv_obj_set_size(sb, 54, 22);
        limpio(sb);
        lv_obj_set_style_radius(sb, 4, 0);
        lv_obj_set_style_bg_color(sb, lv_color_hex(0x2A3A52UL), 0);
        lv_obj_set_style_bg_opa(sb, LV_OPA_COVER, 0);
        lv_obj_add_flag(sb, LV_OBJ_FLAG_CLICKABLE);
        lbl(sb, 0, 4, syms[i], C_TEXTO, &lv_font_unscii_8);
        lv_obj_set_user_data(sb, (void *)syms[i]);
        lv_obj_add_event_cb(sb, sym_click, LV_EVENT_CLICKED, s);
    }

    /* botones OK/Cancelar en panel */
    lv_obj_t *bok = lv_btn_create(s->panel);
    lv_obj_set_pos(bok, 8, 116); lv_obj_set_size(bok, 138, 30);
    limpio(bok); lv_obj_set_style_radius(bok, 8, 0);
    lv_obj_set_style_bg_color(bok, lv_color_hex(0x1B5E3AUL), 0);
    lv_obj_set_style_bg_opa(bok, LV_OPA_COVER, 0);
    lv_obj_add_flag(bok, LV_OBJ_FLAG_CLICKABLE);
    lbl(bok, 0, 7, "OK", C_TEXTO, &lv_font_montserrat_14);
    lv_obj_add_event_cb(bok, ok_eq, LV_EVENT_CLICKED, s);

    lv_obj_t *bcan = lv_btn_create(s->panel);
    lv_obj_set_pos(bcan, 156, 116); lv_obj_set_size(bcan, 138, 30);
    limpio(bcan); lv_obj_set_style_radius(bcan, 8, 0);
    lv_obj_set_style_bg_color(bcan, lv_color_hex(0x3A4557UL), 0);
    lv_obj_set_style_bg_opa(bcan, LV_OPA_COVER, 0);
    lv_obj_add_flag(bcan, LV_OBJ_FLAG_CLICKABLE);
    lbl(bcan, 0, 7, "Cancelar", C_TEXTO, &lv_font_montserrat_14);
    lv_obj_add_event_cb(bcan, cancel_eq, LV_EVENT_CLICKED, s);

    lv_obj_add_flag(s->panel, LV_OBJ_FLAG_HIDDEN);

    /* teclado (patron wifi-redes) */
    s->kb = lv_keyboard_create(v);
    lv_obj_set_size(s->kb, 320, 230);
    lv_obj_align(s->kb, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_keyboard_set_mode(s->kb, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(s->kb, s->ta);
    lv_obj_add_event_cb(s->kb, kb_ready, LV_EVENT_READY, s);
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);

    repintar(s);
    refresh_list(s);
    return v;
}
