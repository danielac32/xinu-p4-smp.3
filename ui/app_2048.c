/* =====================================================================
 * app_2048.c — vista fiel a 2048.html en 320x480.
 * Barra 34 px, titulo amarillo, dos cajas de puntos, tablero 4x4 de
 * 292 px con los colores del HTML y los dos botones inferiores.
 * Tablero inicial = el del HTML (8.640 puntos, mejor 12.480).
 * Se mueve con gestos horizontales/abajo sobre el tablero y con el
 * minimo D-pad; "Nueva partida" y "Deshacer" son funcionales.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_BG1    0x121B2FUL
#define C_BG2    0x0B1220UL
#define C_BAR_BD 0x2A3444UL
#define C_TEXTO  0xEAF2FFUL
#define C_MUTED  0x9FB3D1UL
#define C_AMAR   0xFACC15UL
#define C_AMAR_T 0xFDE68AUL
#define C_BOX    0x1E293BUL
#define C_BOX_BD 0x2B3548UL
#define C_BOARD  0x1B2740UL
#define C_VACIO  0x222E45UL
#define C_BTN    0x202B3DUL
#define C_BTN_BD 0x2A3649UL
#define C_BTN_P  0x3A3218UL
#define C_BTN_PB 0x6B5C22UL

#define SZ 4
#define CEL 63
#define PASO 71                 /* CEL + gap de 8 px */
#define BX 14
#define BY 118

typedef struct {
    int t[SZ][SZ];
    int ant[SZ][SZ];
    int pts, best, hay_ant, ant_pts;
    lv_obj_t *cel[SZ][SZ];
    lv_obj_t *pts_l, *best_l, *msg;
    int x0, y0;
} estado;
static estado *g_2048;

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

static uint32_t color_ficha(int v)
{
    switch (v) {
    case 2:    return 0x334155UL;
    case 4:    return 0x475569UL;
    case 8:    return 0xFB923CUL;
    case 16:   return 0xF97316UL;
    case 32:   return 0xEF4444UL;
    case 64:   return 0xDC2626UL;
    case 128:  return 0xFACC15UL;
    case 256:  return 0xEAB308UL;
    case 512:  return 0x84CC16UL;
    case 1024: return 0x22C55EUL;
    default:   return 0x4DA3FFUL;      /* 2048 */
    }
}

static uint32_t color_texto(int v)
{
    if (v == 2)    return 0xE2E8F0UL;
    if (v >= 128 && v <= 512) return 0x3B2F00UL;
    if (v == 1024 || v >= 2048) return 0x0B1220UL;
    return 0xFFFFFFUL;
}

static void numero(char *b, int n)
{
    if (n >= 1000) snprintf(b, 24, "%d,%03d", n / 1000, n % 1000);
    else           snprintf(b, 24, "%d", n);
}

static void pintar(estado *s)
{
    char b[24];
    for (int r = 0; r < SZ; r++) {
        for (int c = 0; c < SZ; c++) {
            int v = s->t[r][c];
            lv_obj_t *q = s->cel[r][c];
            lv_obj_set_style_bg_color(q, lv_color_hex(v ? color_ficha(v) : C_VACIO), 0);
            lv_obj_t *l = lv_obj_get_child(q, 0);
            if (v) {
                snprintf(b, sizeof b, "%d", v);
                lv_label_set_text(l, b);
                lv_obj_set_style_text_font(l, (v >= 128) ? &lv_font_montserrat_14
                                                         : &lv_font_montserrat_18, 0);
                lv_obj_set_style_text_color(l, lv_color_hex(color_texto(v)), 0);
            } else {
                lv_label_set_text(l, "");
            }
        }
    }
    numero(b, s->pts);
    lv_label_set_text(s->pts_l, b);
    numero(b, s->best);
    lv_label_set_text(s->best_l, b);
}

static void nuevo_tile(estado *s)
{
    int libres[SZ * SZ], n = 0;
    for (int r = 0; r < SZ; r++)
        for (int c = 0; c < SZ; c++)
            if (!s->t[r][c]) libres[n++] = r * SZ + c;
    if (!n) return;
    int k = libres[rand() % n];
    s->t[k / SZ][k % SZ] = (rand() % 10 == 0) ? 4 : 2;
}

static int comprimir(int *v)
{
    int tmp[SZ], n = 0, pts = 0;
    for (int i = 0; i < SZ; i++) if (v[i]) tmp[n++] = v[i];
    for (int i = 0; i < n - 1; i++) {
        if (tmp[i] == tmp[i + 1]) {
            tmp[i] *= 2;
            pts += tmp[i];
            for (int j = i + 1; j < n - 1; j++) tmp[j] = tmp[j + 1];
            n--;
        }
    }
    for (int i = 0; i < SZ; i++) v[i] = (i < n) ? tmp[i] : 0;
    return pts;
}

static void mover(estado *s, int dir)      /* 0 izq, 1 der, 2 arriba, 3 abajo */
{
    memcpy(s->ant, s->t, sizeof s->ant);
    s->ant_pts = s->pts;
    s->hay_ant = 1;
    int pts = 0;
    for (int i = 0; i < SZ; i++) {
        int v[SZ];
        if (dir < 2)
            for (int j = 0; j < SZ; j++) v[j] = s->t[j][i];
        else
            for (int j = 0; j < SZ; j++) v[j] = s->t[i][j];
        pts += comprimir(v);
        if (dir == 1 || dir == 3)
            for (int j = 0; j < SZ; j++) v[j] = v[SZ - 1 - j];
        if (dir < 2)
            for (int j = 0; j < SZ; j++) s->t[j][i] = v[j];
        else
            for (int j = 0; j < SZ; j++) s->t[i][j] = v[j];
    }
    if (memcmp(s->ant, s->t, sizeof s->ant) == 0) {
        s->hay_ant = 0;
        return;
    }
    s->pts += pts;
    if (s->pts > s->best) s->best = s->pts;
    nuevo_tile(s);
    if (s->pts >= 2048)
        lv_label_set_text(s->msg, "2048! Sigue sumando fichas");
    pintar(s);
}

static void tablero_event(lv_event_t *e)
{
    estado *s = g_2048;
    lv_indev_t *in = lv_event_get_indev(e);
    if (!s || !in) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        s->x0 = p.x;
        s->y0 = p.y;
    } else if (code == LV_EVENT_RELEASED) {
        int dx = p.x - s->x0, dy = p.y - s->y0;
        int adx = (dx < 0) ? -dx : dx, ady = (dy < 0) ? -dy : dy;
        /* El dashboard cierra con swipe arriba: aqui solo gestos
         * horizontales y hacia abajo; para subir esta el D-pad. */
        if (adx >= 26 && adx > ady) mover(s, dx < 0 ? 0 : 1);
        else if (ady >= 26 && dy > 0 && ady > adx) mover(s, 3);
    }
}

static void dir_event(lv_event_t *e)
{
    if (g_2048) mover(g_2048, (int)(intptr_t)lv_event_get_user_data(e));
}

static void nueva_event(lv_event_t *e)
{
    estado *s = g_2048;
    (void)e;
    if (!s) return;
    memset(s->t, 0, sizeof s->t);
    s->pts = 0;
    s->hay_ant = 0;
    lv_label_set_text(s->msg, "Sigue asi! Estas a una combinacion del 2048");
    nuevo_tile(s);
    nuevo_tile(s);
    pintar(s);
}

static void deshacer_event(lv_event_t *e)
{
    estado *s = g_2048;
    (void)e;
    if (!s || !s->hay_ant) return;
    memcpy(s->t, s->ant, sizeof s->t);
    s->pts = s->ant_pts;
    s->hay_ant = 0;
    pintar(s);
}

static lv_obj_t *boton(lv_obj_t *padre, int x, int y, int w, int h,
                       const char *txt, uint32_t bg, uint32_t bd,
                       uint32_t fg, const lv_font_t *f, lv_event_cb_t cb,
                       void *ud)
{
    lv_obj_t *b = lv_btn_create(padre);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    limpio(b);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(bd), 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(fg), 0);
    lv_obj_center(l);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    return b;
}

lv_obj_t *app_2048(lv_obj_t *parent)
{
    estado *s = (estado *)malloc(sizeof(estado));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_2048 = s;

    /* tablero y marcadores del HTML */
    const int ini[SZ][SZ] = {
        {2, 0, 4, 8},
        {0, 16, 32, 4},
        {2, 64, 128, 16},
        {4, 256, 512, 1024}
    };
    memcpy(s->t, ini, sizeof ini);
    s->pts = 8640;
    s->best = 12480;

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    limpio(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_BG1), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);

    /* barra superior */
    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    limpio(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 8, "2048", C_TEXTO, NULL);
    lbl(bar, 202, 10, "Desliza para combinar", C_MUTED, &lv_font_unscii_8);

    /* titulo y cajas de puntos */
    lbl(v, 14, 42, "2048", C_AMAR, &lv_font_montserrat_26);
    lbl(v, 14, 78, "Une fichas iguales", C_MUTED, &lv_font_unscii_8);

    const int sx[2] = {158, 238};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *box = lv_obj_create(v);
        lv_obj_set_pos(box, sx[i], 44);
        lv_obj_set_size(box, 72, 40);
        limpio(box);
        lv_obj_set_style_bg_color(box, lv_color_hex(C_BOX), 0);
        lv_obj_set_style_border_width(box, 1, 0);
        lv_obj_set_style_border_color(box, lv_color_hex(C_BOX_BD), 0);
        lv_obj_set_style_radius(box, 10, 0);
        lbl(box, 8, 4, i ? "MEJOR" : "PUNTOS", C_MUTED, &lv_font_unscii_8);
    }
    s->pts_l = lbl(v, 166, 64, "", C_TEXTO, &lv_font_montserrat_14);
    s->best_l = lbl(v, 246, 64, "", C_TEXTO, &lv_font_montserrat_14);

    s->msg = lbl(v, 14, 98, "Sigue asi! Estas a una combinacion del 2048",
                 C_MUTED, &lv_font_montserrat_14);

    /* tablero 292x292: padding 8 y hueco de 8 => fichas de 63 */
    lv_obj_t *board = lv_obj_create(v);
    lv_obj_set_pos(board, BX, BY);
    lv_obj_set_size(board, 292, 292);
    limpio(board);
    lv_obj_set_style_bg_color(board, lv_color_hex(C_BOARD), 0);
    lv_obj_set_style_radius(board, 14, 0);
    lv_obj_add_event_cb(board, tablero_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(board, tablero_event, LV_EVENT_RELEASED, NULL);
    for (int r = 0; r < SZ; r++) {
        for (int c = 0; c < SZ; c++) {
            lv_obj_t *q = lv_obj_create(board);
            lv_obj_set_pos(q, 8 + c * PASO, 8 + r * PASO);
            lv_obj_set_size(q, CEL, CEL);
            limpio(q);
            lv_obj_set_style_bg_color(q, lv_color_hex(C_VACIO), 0);
            lv_obj_set_style_radius(q, 10, 0);
            lv_obj_t *l = lv_label_create(q);
            lv_label_set_text(l, "");
            lv_obj_center(l);
            lv_obj_set_style_text_font(l, &lv_font_montserrat_18, 0);
            lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
            s->cel[r][c] = q;
        }
    }

    /* minimo D-pad para subir/bajar sin chocar con el swipe de cierre */
    int dpos[4] = {100, 134, 168, 202};
    const char *dtxt[4] = {"<", "^", "v", ">"};
    for (int d = 0; d < 4; d++)
        boton(v, dpos[d], 414, 30, 22, dtxt[d], C_BTN, C_BTN_BD,
              C_TEXTO, &lv_font_unscii_8, dir_event, (void *)(intptr_t)d);

    /* botones del HTML */
    boton(v, 14, 440, 142, 36, "Nueva partida", C_BTN_P, C_BTN_PB,
          C_AMAR_T, &lv_font_montserrat_14, nueva_event, NULL);
    boton(v, 164, 440, 142, 36, "Deshacer", C_BTN, C_BTN_BD,
          C_TEXTO, &lv_font_montserrat_14, deshacer_event, NULL);

    pintar(s);
    return v;
}
