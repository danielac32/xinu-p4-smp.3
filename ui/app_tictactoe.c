/* =====================================================================
 * app_tictactoe.c — vista fiel a tictactoe.html:
 * barra "Tic Tac Toe / Modo: 1 jugador", tres tarjetas de marcador,
 * estado del turno, tablero 3x3 de celdas redondeadas (X azul, O rosa,
 * linea ganadora verde) y dos botones Nueva partida / Reiniciar marcador.
 * Reglas completas: turnos, victoria por filas/columnas/diagonales,
 * empate e IA minimax; empieza con la partida ganada del HTML.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP    0x121B2FUL
#define C_BOT    0x0B1220UL
#define C_BAR    0x1A2433UL
#define C_CARD   0x1A2433UL
#define C_TEXT   0xEAF2FFUL
#define C_MUTED  0x9FB3D1UL
#define C_X      0x60A5FAUL
#define C_O      0xFB7185UL
#define C_WING   0x1D3B34UL
#define C_WINB   0x4D9980UL
#define C_CELL   0x1B2533UL
#define C_BD     0x2A3444UL
#define C_PRI    0x1D3A5CUL
#define C_PRIB   0x3D6FA3UL
#define C_OK     0x6EE7B7UL

static const int LIN[8][3] = {
    {0,1,2}, {3,4,5}, {6,7,8},
    {0,3,6}, {1,4,7}, {2,5,8},
    {0,4,8}, {2,4,6}
};

typedef struct {
    char t[9];
    int sx, se, so, turno, fin, win[3];
    lv_obj_t *v;
    lv_obj_t *cel[9], *cl[9];
    lv_obj_t *estado, *sx_l, *se_l, *so_l;
} tt_state;
static tt_state *g_tt;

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
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    return l;
}

static char ganador(const char *b)
{
    int i;
    for (i = 0; i < 8; i++)
        if (b[LIN[i][0]] != ' ' &&
            b[LIN[i][0]] == b[LIN[i][1]] &&
            b[LIN[i][1]] == b[LIN[i][2]]) return b[LIN[i][0]];
    return 0;
}

static int lleno(const char *b)
{
    int i;
    for (i = 0; i < 9; i++) if (b[i] == ' ') return 0;
    return 1;
}

static void linea_ganadora(tt_state *s)
{
    int i;
    s->win[0] = s->win[1] = s->win[2] = -1;
    for (i = 0; i < 8; i++)
    {
        if (s->t[LIN[i][0]] != ' ' &&
            s->t[LIN[i][0]] == s->t[LIN[i][1]] &&
            s->t[LIN[i][1]] == s->t[LIN[i][2]])
        {
            s->win[0] = LIN[i][0];
            s->win[1] = LIN[i][1];
            s->win[2] = LIN[i][2];
            return;
        }
    }
}

static int minimax(char *b, char turno, int prof)
{
    char g = ganador(b);
    int i, sc, mejor;
    if (g == 'X') return -10 + prof;
    if (g == 'O') return 10 - prof;
    if (lleno(b)) return 0;
    if (turno == 'O')
    {
        mejor = -100;
        for (i = 0; i < 9; i++)
        {
            if (b[i] != ' ') continue;
            b[i] = 'O';
            sc = minimax(b, 'X', prof + 1);
            b[i] = ' ';
            if (sc > mejor) mejor = sc;
        }
        return mejor;
    }
    mejor = 100;
    for (i = 0; i < 9; i++)
    {
        if (b[i] != ' ') continue;
        b[i] = 'X';
        sc = minimax(b, 'O', prof + 1);
        b[i] = ' ';
        if (sc < mejor) mejor = sc;
    }
    return mejor;
}

static int mejor_cpu(const char *tab)
{
    char b[9];
    int i, sc, mejor = -100, jug = -1;
    memcpy(b, tab, 9);
    for (i = 0; i < 9; i++)
    {
        if (b[i] != ' ') continue;
        b[i] = 'O';
        sc = minimax(b, 'X', 0);
        b[i] = ' ';
        if (sc > mejor) { mejor = sc; jug = i; }
    }
    return jug;
}

static void marcar(tt_state *s, const char *txt, uint32_t c)
{
    lv_label_set_text(s->estado, txt);
    lv_obj_set_style_text_color(s->estado, lv_color_hex(c), 0);
}

static void pintar(tt_state *s)
{
    char b[8];
    int i, j, gana;
    for (i = 0; i < 9; i++)
    {
        gana = 0;
        for (j = 0; j < 3; j++) if (s->win[j] == i) gana = 1;
        lv_label_set_text(s->cl[i], s->t[i] == ' ' ? "" :
                          (s->t[i] == 'X' ? "X" : "O"));
        lv_obj_set_style_text_color(s->cl[i],
            lv_color_hex(s->t[i] == 'X' ? C_X : C_O), 0);
        lv_obj_set_style_bg_color(s->cel[i],
            lv_color_hex(gana ? C_WING : C_CELL), 0);
        lv_obj_set_style_border_color(s->cel[i],
            lv_color_hex(gana ? C_WINB : C_BD), 0);
    }
    snprintf(b, sizeof b, "%d", s->sx); lv_label_set_text(s->sx_l, b);
    snprintf(b, sizeof b, "%d", s->se); lv_label_set_text(s->se_l, b);
    snprintf(b, sizeof b, "%d", s->so); lv_label_set_text(s->so_l, b);
}

static void nueva_partida(tt_state *s)
{
    int i;
    for (i = 0; i < 9; i++) s->t[i] = ' ';
    s->win[0] = s->win[1] = s->win[2] = -1;
    s->turno = 0;
    s->fin = 0;
    pintar(s);
    marcar(s, "Turno: Jugador X", C_X);
}

static void celda_event(lv_event_t *e)
{
    tt_state *s = g_tt;
    int i, m;
    char g;
    if (!s) return;
    i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || i > 8) return;
    if (s->fin)
    {
        nueva_partida(s);
        return;
    }
    if (s->turno != 0) return;
    if (s->t[i] != ' ') return;

    s->t[i] = 'X';
    g = ganador(s->t);
    if (g == 'X')
    {
        s->sx++;
        linea_ganadora(s);
        s->fin = 1;
        pintar(s);
        marcar(s, "Ganaste!", C_OK);
        return;
    }
    if (lleno(s->t))
    {
        s->se++;
        s->fin = 1;
        pintar(s);
        marcar(s, "Empate", C_MUTED);
        return;
    }

    s->turno = 1;
    m = mejor_cpu(s->t);
    if (m >= 0) s->t[m] = 'O';
    g = ganador(s->t);
    if (g == 'O')
    {
        s->so++;
        linea_ganadora(s);
        s->fin = 1;
        pintar(s);
        marcar(s, "CPU gana", C_O);
    }
    else if (lleno(s->t))
    {
        s->se++;
        s->fin = 1;
        pintar(s);
        marcar(s, "Empate", C_MUTED);
    }
    else
    {
        s->turno = 0;
        pintar(s);
        marcar(s, "Turno: Jugador X", C_X);
    }
}

static void nueva_event(lv_event_t *e)
{
    (void)e;
    if (g_tt) nueva_partida(g_tt);
}

static void reset_event(lv_event_t *e)
{
    (void)e;
    if (!g_tt) return;
    g_tt->sx = g_tt->se = g_tt->so = 0;
    nueva_partida(g_tt);
}

static void borrar_estado(lv_event_t *e)
{
    tt_state *s = (tt_state *)lv_event_get_user_data(e);
    if (g_tt == s) g_tt = NULL;
    psram_free(s);
}

lv_obj_t *app_tictactoe(lv_obj_t *parent)
{
    tt_state *s;
    lv_obj_t *v, *bar, *board;
    static const char *nom[3] = { "Jugador (X)", "Empates", "CPU (O)" };
    static const uint32_t col[3] = { C_X, C_MUTED, C_O };
    int i;

    if (g_tt && g_tt->v) lv_obj_del(g_tt->v);
    s = (tt_state *)psram_malloc(sizeof(tt_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_tt = s;
    s->sx = 3; s->se = 1; s->so = 2;
    /* tablero del HTML: diagonal X ganadora */
    {
        const char ini[9] = { 'X','O','X','O','X',' ','O',' ','X' };
        memcpy(s->t, ini, 9);
    }
    s->fin = 1;
    s->win[0] = 0; s->win[1] = 4; s->win[2] = 8;

    v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    s->v = v;
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0); lv_obj_set_size(bar, 320, 34); lv_clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_50, 0);
    lbl(bar, 10, 0, "Tic Tac Toe", C_TEXT, &lv_font_montserrat_14);
    lbl(bar, 190, 2, "Modo: 1 jugador", C_MUTED, &lv_font_unscii_8);

    /* marcador */
    for (i = 0; i < 3; i++)
    {
        lv_obj_t *c = lv_obj_create(v);
        lv_obj_set_pos(c, 14 + i * 100, 46); lv_obj_set_size(c, 94, 58); lv_clean(c);
        lv_obj_set_style_radius(c, 12, 0);
        lv_obj_set_style_bg_color(c, lv_color_hex(C_CARD), 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(C_BAR), 0);
        lbl(c, 5, 8, nom[i], C_MUTED, &lv_font_unscii_8);
        if (i == 0) s->sx_l = lbl(c, 34, 26, "3", col[i], &lv_font_montserrat_18);
        else if (i == 1) s->se_l = lbl(c, 34, 26, "1", col[i], &lv_font_montserrat_18);
        else s->so_l = lbl(c, 34, 26, "2", col[i], &lv_font_montserrat_18);
    }

    s->estado = lbl(v, 0, 112, "Ganaste!", C_OK, &lv_font_montserrat_14);
    lv_obj_set_width(s->estado, 320);
    lv_obj_set_style_text_align(s->estado, LV_TEXT_ALIGN_CENTER, 0);

    /* tablero 260x260 con celdas de 81 y hueco de 8 */
    board = lv_obj_create(v);
    lv_obj_set_pos(board, 30, 140); lv_obj_set_size(board, 260, 260); lv_clean(board);
    lv_obj_set_style_bg_opa(board, LV_OPA_TRANSP, 0);
    for (i = 0; i < 9; i++)
    {
        int cx = i % 3, cy = i / 3;
        lv_obj_t *c = lv_btn_create(board);
        lv_obj_set_pos(c, cx * 89, cy * 89); lv_obj_set_size(c, 81, 81); lv_clean(c);
        lv_obj_set_style_radius(c, 16, 0);
        lv_obj_set_style_bg_color(c, lv_color_hex(C_CELL), 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(C_BD), 0);
        s->cel[i] = c;
        s->cl[i] = lv_label_create(c);
        lv_clean(s->cl[i]);
        lv_obj_clear_flag(s->cl[i], LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(s->cl[i], "");
        lv_obj_set_style_text_font(s->cl[i], &lv_font_montserrat_26, 0);
        lv_obj_set_style_text_color(s->cl[i], lv_color_hex(C_X), 0);
        lv_obj_center(s->cl[i]);
        lv_obj_add_event_cb(c, celda_event, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    /* acciones */
    {
        lv_obj_t *bn = lv_btn_create(v);
        lv_obj_set_pos(bn, 14, 418); lv_obj_set_size(bn, 142, 42); lv_clean(bn);
        lv_obj_set_style_radius(bn, 12, 0);
        lv_obj_set_style_bg_color(bn, lv_color_hex(C_PRI), 0);
        lv_obj_set_style_border_width(bn, 1, 0);
        lv_obj_set_style_border_color(bn, lv_color_hex(C_PRIB), 0);
        lv_obj_t *l = lv_label_create(bn);
        lv_clean(l);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(l, "Nueva partida");
        lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(C_TEXT), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(bn, nueva_event, LV_EVENT_CLICKED, NULL);

        lv_obj_t *br = lv_btn_create(v);
        lv_obj_set_pos(br, 164, 418); lv_obj_set_size(br, 142, 42); lv_clean(br);
        lv_obj_set_style_radius(br, 12, 0);
        lv_obj_set_style_bg_color(br, lv_color_hex(C_CARD), 0);
        lv_obj_set_style_border_width(br, 1, 0);
        lv_obj_set_style_border_color(br, lv_color_hex(C_BD), 0);
        l = lv_label_create(br);
        lv_clean(l);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(l, "Reiniciar marcador");
        lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(C_TEXT), 0);
        lv_obj_center(l);
        lv_obj_add_event_cb(br, reset_event, LV_EVENT_CLICKED, NULL);
    }

    pintar(s);
    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, s);
    return v;
}
