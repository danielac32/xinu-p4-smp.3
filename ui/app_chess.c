/* =====================================================================
 * app_chess.c — vista fiel a chess.html en 320x480.
 * Dos paneles de jugador con avatares y relojes, tablero 8x8 de 292 px
 * (casillas claras #E8DCC5 / oscuras #779556) con la posicion del HTML,
 * seleccion amarilla, pistas y capturas, y cuatro botones inferiores.
 * Piezas dibujadas en un canvas (las fuentes no traen los glyphs de
 * ajedrez).  Movimientos basicamente legales para ambos bandos, CPU
 * con prevision de capturas, deshacer, pistas, pausa y rendicion.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_BG1    0x121B2FUL
#define C_BG2    0x0B1220UL
#define C_BAR_BD 0x2A3444UL
#define C_TEXTO  0xEAF2FFUL
#define C_MUTED  0x9FB3D1UL
#define C_ACC    0x4DA3FFUL
#define C_VERDE  0x6EE7B7UL
#define C_CLARO  0xE8DCC5UL
#define C_OSCURO 0x779556UL
#define C_SEL    0xFACC15UL
#define C_HINT   0x223018UL
#define C_CAP    0xFB7185UL
#define C_BLANCA 0xF8FAFCUL
#define C_BLANCA_BD 0x475569UL
#define C_NEGRA  0x1E293BUL
#define C_NEGRA_BD 0xCBD5E1UL
#define C_PANEL  0x1A2539UL
#define C_BTN    0x202B3DUL
#define C_BTN_BD 0x2A3649UL

#define CELL 36
#define TAM  (8 * CELL)

typedef struct {
    char t[8][8];
    char undo[8][8];
    int sel, turno, pausa, rendido, fin, pistas;
    int reloj_cpu, reloj_blanco;
    lv_obj_t *cv, *estado, *timer_cpu, *timer_blanco;
    lv_obj_t *v;                /* vista raiz: permite destruir la instancia anterior */
    lv_obj_t *boton[4];
    void *buf;
    lv_timer_t *tm;
} ajedrez;

/* Tope de nodos de la busqueda de la CPU.  El tablero acota el barrido a
 * 8*8*8*8 = 4096 candidatos; el limite evita que cualquier cambio futuro
 * (o una posicion corrupta) deje la busqueda girando para siempre. */
#define MAX_NODOS 4096
static ajedrez *g_ch;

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

static void rect(lv_obj_t *cv, int x, int y, int w, int h,
                 uint32_t color, int radius, lv_opa_t opa)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    d.bg_opa = opa;
    d.radius = radius;
    d.border_width = 0;
    d.shadow_width = 0;
    lv_canvas_draw_rect(cv, x, y, w, h, &d);
}

static void polig(lv_obj_t *cv, const lv_point_t *p, int n, uint32_t color)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    d.bg_opa = LV_OPA_COVER;
    d.border_width = 0;
    d.shadow_width = 0;
    lv_canvas_draw_polygon(cv, p, n, &d);
}

static void pieza(lv_obj_t *cv, char p, int x, int y)
{
    int blanca = (p >= 'A' && p <= 'Z');
    uint32_t fill = blanca ? C_BLANCA : C_NEGRA;
    uint32_t edge = blanca ? C_BLANCA_BD : C_NEGRA_BD;
    int cx = x + CELL / 2;
    char q = (p >= 'a' && p <= 'z') ? p - 32 : p;

    /* base comun */
    rect(cv, cx - 10, y + 28, 20, 3, edge, 1, LV_OPA_COVER);
    rect(cv, cx - 8, y + 27, 16, 2, fill, 1, LV_OPA_COVER);

    switch (q) {
    case 'P': {
        rect(cv, cx - 6, y + 9, 12, 12, edge, 6, LV_OPA_COVER);
        rect(cv, cx - 5, y + 10, 10, 10, fill, 5, LV_OPA_COVER);
        lv_point_t p2[4] = {{cx - 7, y + 27}, {cx + 7, y + 27},
                            {cx + 4, y + 17}, {cx - 4, y + 17}};
        polig(cv, p2, 4, fill);
        break;
    }
    case 'R':
        rect(cv, cx - 7, y + 14, 14, 14, fill, 1, LV_OPA_COVER);
        rect(cv, cx - 9, y + 10, 18, 5, fill, 1, LV_OPA_COVER);
        rect(cv, cx - 9, y + 7, 5, 4, fill, 1, LV_OPA_COVER);
        rect(cv, cx - 2, y + 7, 4, 4, fill, 1, LV_OPA_COVER);
        rect(cv, cx + 5, y + 7, 4, 4, fill, 1, LV_OPA_COVER);
        break;
    case 'N': {
        lv_point_t p2[8] = {{cx - 8, y + 27}, {cx + 8, y + 27},
                            {cx + 6, y + 20}, {cx + 2, y + 13},
                            {cx - 3, y + 8},  {cx - 7, y + 13},
                            {cx - 3, y + 17}, {cx - 6, y + 21}};
        polig(cv, p2, 8, fill);
        rect(cv, cx - 1, y + 14, 2, 2, edge, 1, LV_OPA_COVER);
        break;
    }
    case 'B': {
        rect(cv, cx - 6, y + 7, 12, 12, edge, 6, LV_OPA_COVER);
        rect(cv, cx - 5, y + 8, 10, 10, fill, 5, LV_OPA_COVER);
        lv_point_t p2[4] = {{cx - 7, y + 27}, {cx + 7, y + 27},
                            {cx + 3, y + 16}, {cx - 3, y + 16}};
        polig(cv, p2, 4, fill);
        rect(cv, cx, y + 18, 2, 6, edge, 1, LV_OPA_COVER);
        break;
    }
    case 'Q': {
        /* La corona original de 7 vertices es concava (los valles de y+14
         * entre las puntas).  lv_draw_sw_polygon() de LVGL 8.3 solo
         * rasteriza poligonos convexos: con esos 7 puntos su bucle de
         * mascaras nunca incrementa mask_cnt y se queda girando para
         * siempre, colgando la UI al dibujar la reina inicial.
         * La misma silueta se descompone en 5 triangulos (area total
         * identica y bordes compartidos): aspecto inalterado, cero
         * bucles. */
        lv_point_t c1[3] = {{cx - 10, y + 18}, {cx - 7, y + 9},
                            {cx - 3, y + 14}};
        lv_point_t c2[3] = {{cx + 10, y + 18}, {cx - 10, y + 18},
                            {cx - 3, y + 14}};
        lv_point_t c3[3] = {{cx - 3, y + 14}, {cx, y + 7},
                            {cx + 3, y + 14}};
        lv_point_t c4[3] = {{cx + 10, y + 18}, {cx - 3, y + 14},
                            {cx + 3, y + 14}};
        lv_point_t c5[3] = {{cx + 3, y + 14}, {cx + 7, y + 9},
                            {cx + 10, y + 18}};
        polig(cv, c1, 3, fill);
        polig(cv, c2, 3, fill);
        polig(cv, c3, 3, fill);
        polig(cv, c4, 3, fill);
        polig(cv, c5, 3, fill);
        lv_point_t cue[4] = {{cx - 8, y + 27}, {cx + 8, y + 27},
                             {cx + 6, y + 18}, {cx - 6, y + 18}};
        polig(cv, cue, 4, fill);
        break;
    }
    default: {                              /* K */
        lv_point_t cue[4] = {{cx - 8, y + 27}, {cx + 8, y + 27},
                             {cx + 6, y + 17}, {cx - 6, y + 17}};
        polig(cv, cue, 4, fill);
        rect(cv, cx - 2, y + 5, 4, 13, fill, 1, LV_OPA_COVER);
        rect(cv, cx - 6, y + 9, 12, 4, fill, 1, LV_OPA_COVER);
        break;
    }
    }
}

static int color_pieza(char p)
{
    if (p >= 'A' && p <= 'Z') return 1;
    if (p >= 'a' && p <= 'z') return -1;
    return 0;
}

static int paso_libre(ajedrez *s, int sr, int sc, int dr, int dc)
{
    int sr2 = (dr > sr) ? 1 : ((dr < sr) ? -1 : 0);
    int sc2 = (dc > sc) ? 1 : ((dc < sc) ? -1 : 0);
    int r = sr + sr2, c = sc + sc2;
    while (r != dr || c != dc) {
        if (s->t[r][c] != ' ') return 0;
        r += sr2;
        c += sc2;
    }
    return 1;
}

static int legal(ajedrez *s, int sr, int sc, int dr, int dc)
{
    char p = s->t[sr][sc];
    if (!p || (sr == dr && sc == dc)) return 0;
    if (dr < 0 || dr > 7 || dc < 0 || dc > 7) return 0;
    char dst = s->t[dr][dc];
    int col = color_pieza(p);
    if (dst && color_pieza(dst) == col) return 0;
    int adr = (dr > sr) ? dr - sr : sr - dr;
    int adc = (dc > sc) ? dc - sc : sc - dc;
    char q = (p >= 'a' && p <= 'z') ? p - 32 : p;
    switch (q) {
    case 'P': {
        int dir = (col > 0) ? -1 : 1;
        int casa = (col > 0) ? 6 : 1;
        if (dc == sc && !dst && dr - sr == dir) return 1;
        if (dc == sc && !dst && dr - sr == 2 * dir && sr == casa &&
            s->t[sr + dir][sc] == ' ') return 1;
        if (adc == 1 && dr - sr == dir && dst) return 1;
        return 0;
    }
    case 'N':
        return (adr == 2 && adc == 1) || (adr == 1 && adc == 2);
    case 'B':
        if (adr != adc || adr == 0) return 0;
        return paso_libre(s, sr, sc, dr, dc);
    case 'R':
        if (adr && adc) return 0;
        return paso_libre(s, sr, sc, dr, dc);
    case 'Q':
        if (adr != adc && adr && adc) return 0;
        return paso_libre(s, sr, sc, dr, dc);
    default:
        return adr <= 1 && adc <= 1;
    }
}

static void dibujar(ajedrez *s)
{
    if (!s || !s->cv) return;
    lv_canvas_fill_bg(s->cv, lv_color_hex(C_CLARO), LV_OPA_COVER);
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            int x = c * CELL, y = r * CELL;
            uint32_t sq = ((r + c) & 1) ? C_OSCURO : C_CLARO;
            rect(s->cv, x, y, CELL, CELL, sq, 0, LV_OPA_COVER);
            int i = r * 8 + c;
            if (i == s->sel) {
                rect(s->cv, x, y, CELL, 3, C_SEL, 0, LV_OPA_COVER);
                rect(s->cv, x, y + CELL - 3, CELL, 3, C_SEL, 0, LV_OPA_COVER);
                rect(s->cv, x, y, 3, CELL, C_SEL, 0, LV_OPA_COVER);
                rect(s->cv, x + CELL - 3, y, 3, CELL, C_SEL, 0, LV_OPA_COVER);
            }
            if (s->pistas && s->sel >= 0 &&
                legal(s, s->sel / 8, s->sel % 8, r, c)) {
                rect(s->cv, x + 13, y + 13, 10, 10, C_HINT, 5, LV_OPA_60);
            }
            if (s->t[r][c] != ' ') pieza(s->cv, s->t[r][c], x, y);
        }
    }
}

static void relojes(ajedrez *s)
{
    char b[16];
    snprintf(b, sizeof b, "%02d:%02d", s->reloj_cpu / 60, s->reloj_cpu % 60);
    lv_label_set_text(s->timer_cpu, b);
    snprintf(b, sizeof b, "%02d:%02d", s->reloj_blanco / 60, s->reloj_blanco % 60);
    lv_label_set_text(s->timer_blanco, b);
}

static void tick(lv_timer_t *t)
{
    /* El estado viaja en el timer, no en una global: un timer huérfano de
     * una vista ya cerrada no debe tocar la instancia actual. */
    ajedrez *s = (ajedrez *)(t ? t->user_data : NULL);
    if (!s || g_ch != s) return;
    if (s->pausa || s->rendido || s->fin) return;
    if (s->turno == 0 && s->reloj_blanco > 0) s->reloj_blanco--;
    else if (s->turno == 1 && s->reloj_cpu > 0) s->reloj_cpu--;
    relojes(s);
}

static void mover_ficha(ajedrez *s, int sr, int sc, int dr, int dc)
{
    char cap = s->t[dr][dc];
    char p = s->t[sr][sc];
    s->t[dr][dc] = p;
    s->t[sr][sc] = ' ';
    /* coronacion */
    if (p == 'P' && dr == 0) s->t[dr][dc] = 'Q';
    if (p == 'p' && dr == 7) s->t[dr][dc] = 'q';
    if (cap == 'K' || cap == 'k') s->fin = 1;
}

static int valor_pieza(char p)
{
    char q = (p >= 'a' && p <= 'z') ? p - 32 : p;
    if (q == 'P') return 1;
    if (q == 'N' || q == 'B') return 3;
    if (q == 'R') return 5;
    if (q == 'Q') return 9;
    return 0;
}

static void CPU_juega(ajedrez *s)
{
    /* Antes se guardaban todos los movimientos en movs[64][4], pero una
     * posicion con piezas sueltas genera mas de 64 (medidos 73 en partidas
     * normales).  Escribir fuera del array pisaba las variables locales y
     * la direccion de retorno: la busqueda no volvia y colgaba la UI.
     * Ahora solo se conserva el mejor movimiento: cero riesgo de desborde
     * y exactamente el mismo criterio de eleccion. */
    int mr = -1, mc = -1, mdr = -1, mdc = -1;
    int valor = -1, nodos = 0;
    int agotado = 0;

    for (int r = 0; r < 8 && !agotado; r++) {
        for (int c = 0; c < 8 && !agotado; c++) {
            char p = s->t[r][c];
            if (p < 'a' || p > 'z') continue;
            for (int dr = 0; dr < 8 && !agotado; dr++) {
                for (int dc = 0; dc < 8; dc++) {
                    if (!legal(s, r, c, dr, dc)) continue;
                    if (++nodos > MAX_NODOS) { agotado = 1; break; }
                    char cap = s->t[dr][dc];
                    int v = cap ? valor_pieza(cap) : 0;
                    v += (7 - dr);       /* preferir avanzar */
                    v += rand() % 3;
                    if (v > valor) {
                        valor = v;
                        mr = r; mc = c; mdr = dr; mdc = dc;
                    }
                }
            }
        }
    }
    if (mr >= 0) {
        mover_ficha(s, mr, mc, mdr, mdc);
        if (s->reloj_cpu > 0) s->reloj_cpu--;
    }
    if (s->fin) {
        lv_label_set_text(s->estado, "Ganaste");
    } else {
        int rey = 0;
        for (int r = 0; r < 8 && !rey; r++)
            for (int c = 0; c < 8; c++) if (s->t[r][c] == 'K') { rey = 1; break; }
        if (!rey) {
            s->fin = 1;
            lv_label_set_text(s->estado, "CPU gana");
        }
    }
    relojes(s);
}

static void celda_event(lv_event_t *e)
{
    /* El indice esta en el user_data del EVENTO (lv_obj_add_event_cb), no
     * en el del objeto: leer el del objeto daba siempre 0. */
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    lv_event_stop_bubbling(e);   /* los CLICKED no deben subir a la raiz */
    ajedrez *s = g_ch;
    if (!s || s->pausa || s->rendido || s->fin || s->turno != 0) return;
    int r = i / 8, c = i % 8;
    if (s->sel < 0) {
        if (s->t[r][c] >= 'A' && s->t[r][c] <= 'Z') s->sel = i;
        dibujar(s);
        return;
    }
    if (i == s->sel) {
        s->sel = -1;
        dibujar(s);
        return;
    }
    if (!legal(s, s->sel / 8, s->sel % 8, r, c)) {
        s->sel = (s->t[r][c] >= 'A' && s->t[r][c] <= 'Z') ? i : -1;
        dibujar(s);
        return;
    }
    memcpy(s->undo, s->t, sizeof s->undo);
    mover_ficha(s, s->sel / 8, s->sel % 8, r, c);
    s->sel = -1;
    s->turno = 1;
    lv_label_set_text(s->estado, "CPU piensa...");
    dibujar(s);
    if (!s->fin) CPU_juega(s);
    s->turno = 0;
    if (!s->fin) lv_label_set_text(s->estado, "Tu turno");
    dibujar(s);
}

static void accion_event(lv_event_t *e)
{
    /* Igual que en las celdas: la accion va en el user_data del evento. */
    int op = (int)(intptr_t)lv_event_get_user_data(e);
    lv_event_stop_bubbling(e);
    ajedrez *s = g_ch;
    if (!s) return;
    if (op == 0) {                       /* Deshacer */
        memcpy(s->t, s->undo, sizeof s->t);
        s->fin = 0;
        s->rendido = 0;
        s->pausa = 0;
        s->turno = 0;
        s->sel = -1;
        lv_label_set_text(s->estado, "Tu turno");
    } else if (op == 1) {                /* Pistas */
        s->pistas = !s->pistas;
        lv_obj_set_style_text_color(s->boton[1],
            lv_color_hex(s->pistas ? C_SEL : C_TEXTO), 0);
    } else if (op == 2) {                /* Pausa */
        s->pausa = !s->pausa;
        lv_label_set_text(s->estado, s->pausa ? "En pausa" : "Tu turno");
    } else {                             /* Rendir */
        s->rendido = 1;
        s->fin = 1;
        lv_label_set_text(s->estado, "Rendido");
    }
    dibujar(s);
}

/* Se registran en la vista, en este orden: primero se para el timer y
 * despues se libera el estado.  Asi el timer nunca queda corriendo sobre
 * memoria ya liberada (use-after-free). */
static void borrar_timer(lv_event_t *e)
{
    ajedrez *s = (ajedrez *)lv_event_get_user_data(e);
    if (!s) return;
    if (s->tm) {
        lv_timer_del(s->tm);
        s->tm = NULL;            /* evita un segundo borrado del mismo timer */
    }
}

static void borrar_estado(lv_event_t *e)
{
    ajedrez *s = (ajedrez *)lv_event_get_user_data(e);
    if (!s) return;
    if (g_ch == s) g_ch = NULL;
    free(s);
}

/* El canvas usa un buffer externo de PSRAM: se libera al borrar el propio
 * canvas, no antes, para que ningun dibujo acceda a el ya liberado. */
static void borrar_buffer(lv_event_t *e)
{
    void *buf = lv_event_get_user_data(e);
    if (buf) psram_free(buf);
}

lv_obj_t *app_chess(lv_obj_t *parent)
{
    /* El dashboard cierra con swipe cargando otra pantalla, sin borrar la
     * vista.  Si se vuelve a abrir ajedrez hay que cerrar la instancia
     * anterior: si no, se acumulan timers, estados y buffers de PSRAM
     * (166 KB por partida) y el lv_timer_handler acaba ahogado. */
    if (g_ch && g_ch->v) lv_obj_del(g_ch->v);

    ajedrez *s = (ajedrez *)malloc(sizeof(ajedrez));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_ch = s;

    /* posicion del HTML: negras arriba, blancas abajo, peon e4/e5 */
    const char *tras = "RNBQKBNR";
    for (int c = 0; c < 8; c++) {
        s->t[0][c] = tras[c] + 32;      /* negras en la fila 8 */
        s->t[7][c] = tras[c];           /* blancas en la fila 1 */
    }
    for (int c = 0; c < 8; c++) {
        s->t[1][c] = 'p';
        s->t[6][c] = 'P';
    }
    s->t[4][4] = 'p';                   /* e5: peon negro */
    s->t[3][4] = 'P';                   /* e4: peon blanco */
    s->t[1][4] = ' ';                   /* e7 vacia, como en el HTML */
    s->t[6][4] = ' ';                   /* e2 seleccionada y vacia */
    s->sel = 6 * 8 + 4;
    s->turno = 0;
    memcpy(s->undo, s->t, sizeof s->undo);
    s->reloj_cpu = 9 * 60 + 42;
    s->reloj_blanco = 8 * 60 + 17;

    lv_obj_t *v = lv_obj_create(parent);
    if (!v) { g_ch = NULL; free(s); return NULL; }
    s->v = v;
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s);
    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, s);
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
    lbl(bar, 10, 10, "Ajedrez", C_TEXTO, NULL);
    lbl(bar, 208, 10, "Clasica - vs CPU", C_MUTED, &lv_font_unscii_8);

    /* jugador negro */
    lv_obj_t *pc = lv_obj_create(v);
    lv_obj_set_pos(pc, 4, 36);
    lv_obj_set_size(pc, 312, 44);
    limpio(pc);
    lv_obj_t *av = lv_obj_create(pc);
    lv_obj_set_pos(av, 6, 8);
    lv_obj_set_size(av, 28, 28);
    limpio(av);
    lv_obj_set_style_radius(av, 14, 0);
    lv_obj_set_style_bg_color(av, lv_color_hex(0x64748B), 0);
    lv_obj_set_style_bg_grad_color(av, lv_color_hex(0x334155), 0);
    lv_obj_set_style_bg_grad_dir(av, LV_GRAD_DIR_VER, 0);
    lbl(av, 9, 5, "k", C_TEXTO, &lv_font_montserrat_18);
    lbl(pc, 42, 5, "CPU (Negras)", C_TEXTO, &lv_font_montserrat_14);
    lbl(pc, 42, 25, "Nivel medio", C_MUTED, &lv_font_unscii_8);
    lv_obj_t *tc = lv_obj_create(pc);
    lv_obj_set_pos(tc, 248, 8);
    lv_obj_set_size(tc, 58, 26);
    limpio(tc);
    lv_obj_set_style_radius(tc, 8, 0);
    lv_obj_set_style_bg_color(tc, lv_color_hex(0x202B3D), 0);
    s->timer_cpu = lbl(tc, 8, 5, "", C_TEXTO, &lv_font_montserrat_14);

    /* tablero: 2 px de borde + 288 px de canvas */
    lv_obj_t *tab = lv_obj_create(v);
    lv_obj_set_pos(tab, 14, 82);
    lv_obj_set_size(tab, 292, 292);
    limpio(tab);
    lv_obj_set_style_bg_opa(tab, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(tab, 2, 0);
    lv_obj_set_style_border_color(tab, lv_color_hex(0x2A3444), 0);
    lv_obj_set_style_radius(tab, 10, 0);

    /* 288x288 a true color: LV_CANVAS_BUF_SIZE_TRUE_COLOR calcula exactamente
     * el tamano que espera lv_canvas_set_buffer (ancho * alto * 2). */
    s->buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(TAM, TAM));
    if (!s->buf) {
        lv_obj_del(v);            /* dispara borrar_timer y borrar_estado */
        return NULL;
    }
    s->cv = lv_canvas_create(tab);
    lv_obj_set_pos(s->cv, 2, 2);
    lv_obj_set_size(s->cv, TAM, TAM);
    limpio(s->cv);
    lv_canvas_set_buffer(s->cv, s->buf, TAM, TAM, LV_IMG_CF_TRUE_COLOR);
    lv_obj_add_event_cb(s->cv, borrar_buffer, LV_EVENT_DELETE, s->buf);

    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            lv_obj_t *q = lv_obj_create(tab);
            lv_obj_set_pos(q, 2 + c * CELL, 2 + r * CELL);
            lv_obj_set_size(q, CELL, CELL);
            limpio(q);
            lv_obj_set_style_bg_opa(q, LV_OPA_TRANSP, 0);
            lv_obj_add_event_cb(q, celda_event, LV_EVENT_CLICKED,
                                (void *)(intptr_t)(r * 8 + c));
        }
    }

    /* jugador blanco */
    lv_obj_t *pb = lv_obj_create(v);
    lv_obj_set_pos(pb, 4, 380);
    lv_obj_set_size(pb, 312, 44);
    limpio(pb);
    lv_obj_t *av2 = lv_obj_create(pb);
    lv_obj_set_pos(av2, 6, 8);
    lv_obj_set_size(av2, 28, 28);
    limpio(av2);
    lv_obj_set_style_radius(av2, 14, 0);
    lv_obj_set_style_bg_color(av2, lv_color_hex(0xE2E8F0), 0);
    lv_obj_set_style_bg_grad_color(av2, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_bg_grad_dir(av2, LV_GRAD_DIR_VER, 0);
    lbl(av2, 9, 5, "K", 0x111111UL, &lv_font_montserrat_18);
    lbl(pb, 42, 5, "Tu (Blancas)", C_TEXTO, &lv_font_montserrat_14);
    s->estado = lbl(pb, 42, 25, "Tu turno", C_VERDE, &lv_font_unscii_8);
    lv_obj_t *tb = lv_obj_create(pb);
    lv_obj_set_pos(tb, 248, 8);
    lv_obj_set_size(tb, 58, 26);
    limpio(tb);
    lv_obj_set_style_radius(tb, 8, 0);
    lv_obj_set_style_bg_color(tb, lv_color_hex(0x1C3A32), 0);
    s->timer_blanco = lbl(tb, 8, 5, "", C_VERDE, &lv_font_montserrat_14);

    static const char *acc[] = {"Deshacer", "Pistas", "Pausa", "Rendir"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = lv_btn_create(v);
        lv_obj_set_pos(b, 10 + i * 77, 432);
        lv_obj_set_size(b, 70, 34);
        limpio(b);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(C_BTN), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(C_BTN_BD), 0);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, acc[i]);
        lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(C_TEXTO), 0);
        lv_obj_center(l);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        s->boton[i] = l;
        lv_obj_add_event_cb(b, accion_event, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    relojes(s);
    dibujar(s);
    /* El estado viaja en el timer: el callback no depende de una global que
     * otra vista puede sobreescribir.  borrar_timer ya esta registrado en v. */
    s->tm = lv_timer_create(tick, 1000, s);
    return v;
}
