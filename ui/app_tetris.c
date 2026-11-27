/**
 * @file app_tetris.c
 *
 * Tetris portado de examples/p4-elfsdk/apps/tetris/tetris.c (solo el diseno
 * y la logica LVGL).  Tablero 10x20 de 24 px (240x480) con columna derecha
 * para marcador, siguiente ficha y mandos.  Pintado en lv_canvas, gravedad
 * por lv_timer.  Los gestos de cierre los hace el dashboard (swipe arriba).
 */

#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

/* ---- medidas (igual que el ELF) ---- */
#define COLS 10
#define ROWS 20
#define CELL 24
#define ANCHO (COLS * CELL)      /* 240 px */
#define ALTO  (ROWS * CELL)      /* 480 px */
#define X_TAB 4
#define Y_TAB 0
#define PXW 64
#define PXH 48
#define PSZ 16

/* ---- estados ---- */
#define ESTADO_JUEGA 0
#define ESTADO_FIN   1

/* ---- colores (#RRGGBB) ---- */
#define C_FONDO_TOP 0x152238
#define C_FONDO_BOT 0x060C16
#define C_TABLERO   0x0B1622
#define C_REJILLA   0x182C44
#define C_BORDE     0x2F6ECE
#define C_TEXTO     0xE8D8B0
#define C_AMBER     0xFFB302
#define C_ROJO      0xE74C3C
#define C_GRIS      0x5D6D7E
#define C_I 0x2E86DE
#define C_O 0xE67E22
#define C_T 0x9B59B6
#define C_S 0x16A085
#define C_Z 0xC0392B
#define C_J 0x2471A3
#define C_L 0xE1A100

struct juego
{
    int b[COLS * ROWS];
    int ptipo;
    int sigi;
    int prot;
    int pcells[4][2];
    int pcol, prow;
    int score, nivel, lineas;
    int estado;
    int bajada;
    unsigned rnd;
    lv_obj_t *tab;
    lv_obj_t *prev;
    lv_obj_t *estado_lbl;
    lv_obj_t *marcador;
    void *buf;
    void *pbuf;
    void *dbuf;
    void *rbuf;
};

static struct juego *g_juego;

/* ---- piezas ---- */
static unsigned color_ficha(int tipo)
{
    switch (tipo)
    {
    case 1: return C_I;
    case 2: return C_O;
    case 3: return C_T;
    case 4: return C_S;
    case 5: return C_Z;
    case 6: return C_J;
    default: return C_L;
    }
}

static void ficha_base(int tipo, int c[4][2])
{
    switch (tipo)
    {
    case 1:
        c[0][0]=0;c[0][1]=0; c[1][0]=1;c[1][1]=0;
        c[2][0]=2;c[2][1]=0; c[3][0]=3;c[3][1]=0; break;
    case 2:
        c[0][0]=0;c[0][1]=0; c[1][0]=1;c[1][1]=0;
        c[2][0]=0;c[2][1]=1; c[3][0]=1;c[3][1]=1; break;
    case 3:
        c[0][0]=0;c[0][1]=1; c[1][0]=1;c[1][1]=1;
        c[2][0]=2;c[2][1]=1; c[3][0]=1;c[3][1]=0; break;
    case 4:
        c[0][0]=1;c[0][1]=0; c[1][0]=2;c[1][1]=0;
        c[2][0]=0;c[2][1]=1; c[3][0]=1;c[3][1]=1; break;
    case 5:
        c[0][0]=0;c[0][1]=0; c[1][0]=1;c[1][1]=0;
        c[2][0]=1;c[2][1]=1; c[3][0]=2;c[3][1]=1; break;
    case 6:
        c[0][0]=0;c[0][1]=0; c[1][0]=0;c[1][1]=1;
        c[2][0]=0;c[2][1]=2; c[3][0]=1;c[3][1]=2; break;
    default:
        c[0][0]=1;c[0][1]=0; c[1][0]=1;c[1][1]=1;
        c[2][0]=0;c[2][1]=2; c[3][0]=1;c[3][1]=2; break;
    }
}

static void rotar(int c[4][2])
{
    int nc[4][2];
    int k, minx = 99, miny = 99;
    for (k = 0; k < 4; k++)
    {
        int x = c[k][0];
        int y = c[k][1];
        nc[k][0] = y;
        nc[k][1] = -x;
        if (nc[k][0] < minx) minx = nc[k][0];
        if (nc[k][1] < miny) miny = nc[k][1];
    }
    for (k = 0; k < 4; k++)
    {
        c[k][0] = nc[k][0] - minx;
        c[k][1] = nc[k][1] - miny;
    }
}

/* ---- tablero ---- */
static int choca(const struct juego *m, int dx, int dy)
{
    int k;
    for (k = 0; k < 4; k++)
    {
        int x = m->pcol + m->pcells[k][0] + dx;
        int y = m->prow + m->pcells[k][1] + dy;
        if (x < 0 || x >= COLS || y >= ROWS) return 1;
        if (y >= 0 && m->b[y * COLS + x]) return 1;
    }
    return 0;
}

static int limpiar_lineas(struct juego *m)
{
    int r = ROWS - 1;
    int n = 0;
    while (r >= 0)
    {
        int c, llena = 1, rr;
        for (c = 0; c < COLS; c++)
        {
            if (0 == m->b[r * COLS + c]) { llena = 0; break; }
        }
        if (!llena) { r--; continue; }
        for (rr = r; rr > 0; rr--)
        {
            memcpy(&m->b[rr * COLS], &m->b[(rr - 1) * COLS], COLS * sizeof(int));
        }
        for (c = 0; c < COLS; c++) m->b[c] = 0;
        n++;
    }
    m->lineas += n;
    return n;
}

static void dibujar(struct juego *m);
static void dibujar_sig(struct juego *m);

static void nueva_ficha(struct juego *m)
{
    m->rnd = m->rnd * 1103515245u + 12345u;
    m->ptipo = m->sigi;
    m->sigi = (int)((m->rnd >> 16) % 7u) + 1;
    m->prot = 0;
    ficha_base(m->ptipo, m->pcells);
    m->pcol = 3;
    m->prow = 0;
    if (choca(m, 0, 0)) m->estado = ESTADO_FIN;
}

static void fijar(struct juego *m)
{
    int k, n;
    for (k = 0; k < 4; k++)
    {
        int x = m->pcol + m->pcells[k][0];
        int y = m->prow + m->pcells[k][1];
        if (x >= 0 && x < COLS && y >= 0 && y < ROWS)
            m->b[y * COLS + x] = m->ptipo;
    }
    n = limpiar_lineas(m);
    if (n > 0) m->score += 100 * n * m->nivel;
    m->nivel = m->lineas / 10 + 1;
    nueva_ficha(m);
    dibujar(m);
    dibujar_sig(m);
}

static void paso_gravedad(struct juego *m)
{
    if (choca(m, 0, 1)) fijar(m);
    else { m->prow++; dibujar(m); }
}

static void caer(struct juego *m)
{
    int d = 0;
    while (!choca(m, 0, 1)) { m->prow++; d++; }
    m->score += 2 * d;
    fijar(m);
}

static void mover(struct juego *m, int dx)
{
    if (!choca(m, dx, 0)) { m->pcol += dx; dibujar(m); }
}

static void girar(struct juego *m)
{
    int guard[4][2];
    memcpy(guard, m->pcells, sizeof(guard));
    rotar(m->pcells);
    if (choca(m, 0, 0))
    {
        memcpy(m->pcells, guard, sizeof(guard));
        return;
    }
    m->prot = (m->prot + 1) % 4;
    dibujar(m);
}

static int gravedad_ms(const struct juego *m)
{
    int ms = 700 - (m->nivel - 1) * 60;
    if (ms < 80) ms = 80;
    return ms;
}

/* ---- pintura ---- */
static void celda(lv_obj_t *tab, int x, int y, int size, unsigned color, lv_opa_t opa)
{
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = 3;
    dsc.border_width = 0;
    dsc.shadow_width = 0;
    dsc.bg_opa = opa;
    dsc.bg_color = lv_color_hex(color);
    lv_canvas_draw_rect(tab, x, y, size, size, &dsc);
}

static void rejilla(lv_obj_t *tab)
{
    lv_draw_rect_dsc_t dsc;
    int i;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = 0; dsc.border_width = 0; dsc.shadow_width = 0;
    dsc.bg_opa = LV_OPA_COVER;
    dsc.bg_color = lv_color_hex(C_REJILLA);
    for (i = 1; i < COLS; i++) lv_canvas_draw_rect(tab, i*CELL, 0, 1, ALTO, &dsc);
    for (i = 1; i < ROWS; i++) lv_canvas_draw_rect(tab, 0, i*CELL, ANCHO, 1, &dsc);
}

static void marco(lv_obj_t *tab)
{
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = 0; dsc.border_width = 0; dsc.shadow_width = 0;
    dsc.bg_opa = LV_OPA_COVER;
    dsc.bg_color = lv_color_hex(C_BORDE);
    lv_canvas_draw_rect(tab, 0, 0, ANCHO, 2, &dsc);
    lv_canvas_draw_rect(tab, 0, ALTO-2, ANCHO, 2, &dsc);
    lv_canvas_draw_rect(tab, 0, 0, 2, ALTO, &dsc);
    lv_canvas_draw_rect(tab, ANCHO-2, 0, 2, ALTO, &dsc);
}

static void dibujar(struct juego *m)
{
    int r, c, k;
    lv_canvas_fill_bg(m->tab, lv_color_hex(C_TABLERO), LV_OPA_COVER);
    rejilla(m->tab);
    marco(m->tab);
    for (r = 0; r < ROWS; r++)
    {
        for (c = 0; c < COLS; c++)
        {
            int v = m->b[r*COLS + c];
            if (0 == v) continue;
            celda(m->tab, c*CELL+1, r*CELL+1, CELL-2, color_ficha(v), LV_OPA_COVER);
        }
    }
    if (ESTADO_JUEGA == m->estado)
    {
        int d = 0;
        while (!choca(m, 0, d+1)) d++;
        if (d > 0)
        {
            for (k = 0; k < 4; k++)
            {
                int x = m->pcol + m->pcells[k][0];
                int y = m->prow + m->pcells[k][1] + d;
                if (y < 0) continue;
                celda(m->tab, x*CELL+2, y*CELL+2, CELL-4, color_ficha(m->ptipo), LV_OPA_20);
            }
        }
        for (k = 0; k < 4; k++)
        {
            int x = m->pcol + m->pcells[k][0];
            int y = m->prow + m->pcells[k][1];
            if (y < 0) continue;
            celda(m->tab, x*CELL+1, y*CELL+1, CELL-2, color_ficha(m->ptipo), LV_OPA_COVER);
        }
    }
}

static void dibujar_sig(struct juego *m)
{
    int c[4][2];
    int k, minx=99, maxx=-99, miny=99, maxy=-99;
    int dx, dy, offx, offy;
    ficha_base(m->sigi, c);
    for (k = 0; k < 4; k++)
    {
        if (c[k][0] < minx) minx = c[k][0];
        if (c[k][0] > maxx) maxx = c[k][0];
        if (c[k][1] < miny) miny = c[k][1];
        if (c[k][1] > maxy) maxy = c[k][1];
    }
    dx = maxx-minx+1;
    dy = maxy-miny+1;
    offx = (PXW - dx*PSZ)/2 - minx*PSZ;
    offy = (PXH - dy*PSZ)/2 - miny*PSZ;
    lv_canvas_fill_bg(m->prev, lv_color_hex(C_TABLERO), LV_OPA_COVER);
    for (k = 0; k < 4; k++)
    {
        celda(m->prev, offx + c[k][0]*PSZ + 1, offy + c[k][1]*PSZ + 1,
              PSZ-2, color_ficha(m->sigi), LV_OPA_COVER);
    }
}

static void poner_estado(struct juego *m, const char *txt, unsigned rgb)
{
    lv_label_set_text(m->estado_lbl, txt);
    lv_obj_set_style_text_color(m->estado_lbl, lv_color_hex(rgb), 0);
}

static void poner_marcador(struct juego *m)
{
    char buf[48];
    snprintf(buf, sizeof(buf), "PTS %d\nNIV %d\nLIN %d", m->score, m->nivel, m->lineas);
    lv_label_set_text(m->marcador, buf);
}

static void refrescar(struct juego *m)
{
    poner_marcador(m);
    if (ESTADO_FIN == m->estado) poner_estado(m, "FIN", C_ROJO);
}

/* ---- interfaz ---- */
static void flecha_abajo(struct juego *m, lv_obj_t *btn, int w, int h)
{
    void *b = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
    lv_obj_t *cv;
    lv_draw_rect_dsc_t dsc;
    lv_point_t p[3];
    int cx = w/2;
    if (NULL == b) return;
    lv_obj_set_style_pad_all(btn, 0, 0);
    cv = lv_canvas_create(btn);
    lv_canvas_set_buffer(cv, b, w, h, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(cv, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(cv, LV_OBJ_FLAG_CLICKABLE);
    lv_canvas_fill_bg(cv, lv_color_hex(C_I), LV_OPA_COVER);
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius=0; dsc.border_width=0; dsc.shadow_width=0;
    dsc.bg_opa=LV_OPA_COVER; dsc.bg_color=lv_color_hex(0xFFFFFF);
    lv_canvas_draw_rect(cv, cx-11, 4, 22, 15, &dsc);
    p[0].x=cx-24; p[0].y=20; p[1].x=cx+24; p[1].y=20; p[2].x=cx; p[2].y=h-2;
    lv_canvas_draw_polygon(cv, p, 3, &dsc);
    m->dbuf = b;
}

static void flecha_gira(struct juego *m, lv_obj_t *btn, int w, int h)
{
    void *b = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(w, h));
    lv_obj_t *cv;
    lv_draw_arc_dsc_t adsc;
    lv_draw_rect_dsc_t dsc;
    lv_point_t p[3];
    int cx=w/2, cy=h/2;
    float r;
    if (NULL == b) return;
    lv_obj_set_style_pad_all(btn, 0, 0);
    cv = lv_canvas_create(btn);
    lv_canvas_set_buffer(cv, b, w, h, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(cv, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(cv, LV_OBJ_FLAG_CLICKABLE);
    lv_canvas_fill_bg(cv, lv_color_hex(C_T), LV_OPA_COVER);
    r = (float)(h/2) - 7.0f;
    lv_draw_arc_dsc_init(&adsc);
    adsc.width=7; adsc.color=lv_color_hex(0xFFFFFF); adsc.opa=LV_OPA_COVER;
    lv_canvas_draw_arc(cv, cx, cy, (lv_coord_t)r, 250, 60, &adsc);
    lv_canvas_draw_arc(cv, cx, cy, (lv_coord_t)r, 70, 240, &adsc);
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius=0; dsc.border_width=0; dsc.shadow_width=0;
    dsc.bg_opa=LV_OPA_COVER; dsc.bg_color=lv_color_hex(0xFFFFFF);
    {
        float s=0.866f, c=0.5f;
        int tx=(int)(cx+r*s), ty=(int)(cy-r*c);
        p[0].x=tx+10;p[0].y=ty+13; p[1].x=tx+9;p[1].y=ty-7; p[2].x=tx-10;p[2].y=ty;
        lv_canvas_draw_polygon(cv, p, 3, &dsc);
    }
    {
        float s=-0.866f, c=-0.5f;
        int tx=(int)(cx+r*s), ty=(int)(cy-r*c);
        p[0].x=tx-10;p[0].y=ty-13; p[1].x=tx-9;p[1].y=ty+7; p[2].x=tx+10;p[2].y=ty;
        lv_canvas_draw_polygon(cv, p, 3, &dsc);
    }
    m->rbuf = b;
}

static lv_obj_t *rotulo(lv_obj_t *raiz, const char *txt, int x, int y, unsigned rgb)
{
    lv_obj_t *l = lv_label_create(raiz);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(l, lv_color_hex(rgb), 0);
    lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, txt);
    return l;
}

/* ---- eventos de mando ---- */
static void boton_cae_event(lv_event_t *e)
{
    struct juego *m = g_juego;
    (void)e;
    if (m && ESTADO_JUEGA == m->estado) { caer(m); refrescar(m); }
}
static void boton_rot_event(lv_event_t *e)
{
    struct juego *m = g_juego;
    (void)e;
    if (m && ESTADO_JUEGA == m->estado) girar(m);
}
/* Swipe horizontal sobre la app = mover la ficha, igual que UI_DIR_LEFT/RIGHT
 * del ELF.  Se registra en la SCREEN RAIZ con el mismo patron del gesto de
 * salida del dashboard (que si funciona), no en el canvas. */
static int tet_sw_x0, tet_sw_x1;
static void tablero_event(lv_event_t *e)
{
    struct juego *m = g_juego;
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *in = lv_event_get_indev(e);
    if (!m || !in) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    if (code == LV_EVENT_PRESSED)
    {
        tet_sw_x0 = tet_sw_x1 = p.x;
    }
    else if (code == LV_EVENT_PRESSING)
    {
        tet_sw_x1 = p.x;
    }
    else if (code == LV_EVENT_RELEASED)
    {
        tet_sw_x1 = p.x;
        int dx = tet_sw_x1 - tet_sw_x0;
        int adx = dx < 0 ? -dx : dx;
        if (ESTADO_JUEGA == m->estado && adx >= 30) mover(m, dx > 0 ? 1 : -1);
    }
}

/* ---- gravedad por timer ---- */
static void gravedad_timer(lv_timer_t *t)
{
    struct juego *m = g_juego;
    (void)t;
    if (!m || ESTADO_JUEGA != m->estado) return;
    m->bajada += 100;                 /* lv_timer cada 100 ms */
    if (m->bajada >= gravedad_ms(m))
    {
        m->bajada = 0;
        paso_gravedad(m);
        refrescar(m);
    }
}

/* ---- partida ---- */
static void reiniciar(struct juego *m)
{
    memset(m->b, 0, sizeof(m->b));
    m->score=0; m->nivel=1; m->lineas=0; m->bajada=0; m->estado=ESTADO_JUEGA;
    m->rnd=0x1234567u;
    m->rnd = m->rnd*1103515245u + 12345u;
    m->sigi = (int)((m->rnd >> 16) % 7u) + 1;
    nueva_ficha(m);
    poner_estado(m, "JUEGA", C_TEXTO);
    poner_marcador(m);
    dibujar(m);
    dibujar_sig(m);
}

/* ---- arranque ---- */
static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

lv_obj_t *app_tetris(lv_obj_t *parent)
{
    struct juego *m = (struct juego *)psram_malloc(sizeof(struct juego));
    if (NULL == m) return NULL;
    memset(m, 0, sizeof(struct juego));
    g_juego = m;

    /* buffers canvas en PSRAM, como el ELF */
    m->buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(ANCHO, ALTO));
    if (NULL == m->buf) { psram_free(m); return NULL; }
    memset(m->buf, 0, LV_CANVAS_BUF_SIZE_TRUE_COLOR(ANCHO, ALTO));
    m->pbuf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(PXW, PXH));
    if (NULL == m->pbuf) { psram_free(m->buf); psram_free(m); return NULL; }
    memset(m->pbuf, 0, LV_CANVAS_BUF_SIZE_TRUE_COLOR(PXW, PXH));

    /* raiz = screen de la app: parent NULL -> lv_obj_create la crea como screen */
    lv_obj_t *raiz = lv_obj_create(parent);
    lv_obj_set_size(raiz, 320, 480);
    lv_obj_clear_flag(raiz, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(raiz, 0, 0);
    lv_obj_set_style_border_width(raiz, 0, 0);
    lv_obj_set_style_bg_color(raiz, lv_color_hex(C_FONDO_TOP), 0);
    lv_obj_set_style_bg_grad_color(raiz, lv_color_hex(C_FONDO_BOT), 0);
    lv_obj_set_style_bg_grad_dir(raiz, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(raiz, LV_OPA_COVER, 0);

    /* canvas tablero */
    m->tab = lv_canvas_create(raiz);
    /* CRITICO: si el canvas queda SCROLLABLE, lv_indev.c:1123 descarta el
     * swipe (scroll_obj != NULL) y LV_EVENT_GESTURE nunca se dispara. */
    lv_obj_clear_flag(m->tab, LV_OBJ_FLAG_SCROLLABLE);
    lv_canvas_set_buffer(m->tab, m->buf, ANCHO, ALTO, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(m->tab, LV_ALIGN_TOP_LEFT, X_TAB, Y_TAB);
    lv_canvas_fill_bg(m->tab, lv_color_hex(C_TABLERO), LV_OPA_COVER);
    /* que los eventos del tablero suban hasta la screen raiz */
    lv_obj_add_flag(m->tab, LV_OBJ_FLAG_EVENT_BUBBLE);

    /* siguiente ficha */
    m->prev = lv_canvas_create(raiz);
    lv_canvas_set_buffer(m->prev, m->pbuf, PXW, PXH, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(m->prev, LV_ALIGN_TOP_LEFT, 252, 140);
    lv_canvas_fill_bg(m->prev, lv_color_hex(C_TABLERO), LV_OPA_COVER);

    /* rotulos */
    rotulo(raiz, "TETRIS", 252, 6, C_AMBER);
    m->estado_lbl = rotulo(raiz, "JUEGA", 252, 22, C_TEXTO);
    m->marcador = rotulo(raiz, "PTS 0\nNIV 1\nLIN 0", 252, 40, C_TEXTO);
    rotulo(raiz, "SIGUIENTE", 252, 112, C_GRIS);
    rotulo(raiz, "BOT=GIRA", 252, 384, C_GRIS);

    /* mandos: CAE (azul) y GIRA (morado) con flechas canvas */
    lv_obj_t *b_cae = lv_btn_create(raiz);
    lv_obj_set_pos(b_cae, 252, 210);
    lv_obj_set_size(b_cae, 64, 48);
    lv_obj_set_style_pad_all(b_cae, 0, 0);
    lv_obj_set_style_border_width(b_cae, 0, 0);
    lv_obj_set_style_radius(b_cae, 0, 0);
    lv_obj_set_style_bg_color(b_cae, lv_color_hex(C_I), 0);
    flecha_abajo(m, b_cae, 64, 48);
    lv_obj_add_event_cb(b_cae, boton_cae_event, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(b_cae, LV_OBJ_FLAG_EVENT_BUBBLE);

    lv_obj_t *b_rot = lv_btn_create(raiz);
    lv_obj_set_pos(b_rot, 252, 268);
    lv_obj_set_size(b_rot, 64, 48);
    lv_obj_set_style_pad_all(b_rot, 0, 0);
    lv_obj_set_style_border_width(b_rot, 0, 0);
    lv_obj_set_style_radius(b_rot, 0, 0);
    lv_obj_set_style_bg_color(b_rot, lv_color_hex(C_T), 0);
    flecha_gira(m, b_rot, 64, 48);
    lv_obj_add_event_cb(b_rot, boton_rot_event, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(b_rot, LV_OBJ_FLAG_EVENT_BUBBLE);

    /* gesto de mover: en la screen raiz, igual que el gesto de salir */
    lv_obj_add_event_cb(raiz, tablero_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(raiz, tablero_event, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(raiz, tablero_event, LV_EVENT_RELEASED, NULL);

    reiniciar(m);
    lv_timer_t *tm = lv_timer_create(gravedad_timer, 100, NULL);
    lv_obj_add_event_cb(raiz, borrar_timer, LV_EVENT_DELETE, tm);
    return raiz;
}
