/* =====================================================================
 * app_pantalla-bloqueo.c — vista fiel a pantalla-bloqueo.html (320x480).
 * Fondo degradado con dos halo radiales, reloj grande, fecha/tiempo,
 * tres notificaciones, cuatro puntos de PIN y teclado 3x3.
 * El toque introduce el PIN (1234): cuatro puntos se rellenan y el
 * mensaje cambia.  lv_timer mueve el reloj y se borra al salir.
 * ===================================================================== */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_BG1     0x0F172AUL
#define C_BG2     0x020617UL
#define C_MORADO  0x2E1065UL
#define C_AZUL    0x0C4A6EUL
#define C_TEXTO   0xE2E8F0UL
#define C_MUTED   0x9FB3D1UL
#define C_MUTED2  0x94A3B8UL
#define C_DOT     0x9AA6B7UL
#define C_BLANCO  0xFFFFFFUL
#define C_VERDE   0x6EE7B7UL
#define C_ROJO    0xFDA4AFUL
#define C_TARJ    0x2E3646UL
#define C_TARJ_BD 0x3B4558UL
#define C_KEY     0x2A3342UL

/* 5x7 para el reloj grande (el HTML pedia 56 px; escala 8 = 56 px) */
static const unsigned char DIGITO[11][7] = {
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, /* 0 */
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, /* 1 */
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, /* 2 */
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, /* 3 */
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, /* 4 */
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, /* 5 */
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, /* 6 */
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, /* 7 */
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, /* 8 */
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, /* 9 */
    {0x00,0x04,0x04,0x00,0x04,0x04,0x00}  /* : */
};

typedef struct {
    lv_timer_t *tm;
    lv_obj_t *cv;
    lv_obj_t *dots[4];
    lv_obj_t *hint;
    void *cv_buf;
    int hh, mm, ss, segundos;
    int pin_n;
    int msg_ticks;
    int msg_color;
} lock_state;

static lock_state *S;
static int pin_acum[4];          /* PIN del HTML; empieza con 1,2 */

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

static lv_obj_t *lbl_centro(lv_obj_t *p, int y, int w, const char *t,
                            uint32_t c, const lv_font_t *f)
{
    lv_obj_t *l = lbl(p, (320 - w) / 2, y, t, c, f);
    lv_obj_set_width(l, w);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

static void pintar_reloj(void)
{
    char buf[6];
    int scale = 8;
    int x = 16, i, d, r, c;    /* 208 px de ancho dentro del canvas de 240 */
    lv_draw_rect_dsc_t rd;
    if (!S || !S->cv) return;
    snprintf(buf, sizeof buf, "%02d:%02d", S->hh, S->mm);
    lv_canvas_fill_bg(S->cv, lv_color_hex(0x00FF00), LV_OPA_COVER);
    lv_draw_rect_dsc_init(&rd);
    rd.bg_color = lv_color_hex(C_BLANCO);
    rd.bg_opa = LV_OPA_COVER;
    rd.border_width = 0;
    rd.radius = 1;
    for (i = 0; i < 5; i++) {
        d = (buf[i] == ':') ? 10 : (buf[i] - '0');
        if (d < 0 || d > 10) d = 0;
        if (i == 2) x += 8;          /* separador mas estrecho */
        for (r = 0; r < 7; r++)
            for (c = 0; c < 5; c++)
                if (DIGITO[d][r] & (0x10 >> c))
                    lv_canvas_draw_rect(S->cv, x + c * scale,
                                        r * scale, scale, scale, &rd);
        x += (i == 2) ? 16 : 5 * scale + scale;
    }
}

static void mensaje(const char *t, uint32_t col)
{
    if (!S) return;
    lv_label_set_text(S->hint, t);
    lv_obj_set_style_text_color(S->hint, lv_color_hex(col), 0);
    S->msg_ticks = 3;
}

static void pintar_dots(void)
{
    int i;
    if (!S) return;
    for (i = 0; i < 4; i++) {
        if (i < S->pin_n) {
            lv_obj_set_style_bg_color(S->dots[i], lv_color_hex(C_BLANCO), 0);
            lv_obj_set_style_bg_opa(S->dots[i], LV_OPA_COVER, 0);
        } else {
            lv_obj_set_style_bg_opa(S->dots[i], LV_OPA_TRANSP, 0);
        }
    }
}

static void tick(lv_timer_t *t)
{
    (void)t;
    if (!S) return;
    S->segundos++;
    S->ss = S->segundos % 60;
    S->mm = 41 + (S->segundos / 60) % 60;
    S->hh = (9 + (S->segundos / 3600)) % 24;
    pintar_reloj();
    if (S->msg_ticks > 0) {
        S->msg_ticks--;
        if (S->msg_ticks == 0) {
            mensaje("Introduce el PIN para desbloquear", C_TEXTO);
            S->msg_ticks = 0;
            S->pin_n = 0;
            pintar_dots();
        }
    }
}

/* acumula el PIN y lo comprueba al cuarto digito */
static void tecla_pin(lv_event_t *e)
{
    int d = (int)(intptr_t)lv_event_get_user_data(e);
    int ok;
    if (!S) return;
    if (S->pin_n >= 4) { S->pin_n = 0; }
    pin_acum[S->pin_n] = d;
    S->pin_n++;
    pintar_dots();
    if (S->pin_n < 4) {
        mensaje("Introduce el PIN para desbloquear", C_TEXTO);
        S->msg_ticks = 0;
        return;
    }
    ok = (pin_acum[0] == 1 && pin_acum[1] == 2 &&
          pin_acum[2] == 3 && pin_acum[3] == 4);
    if (ok) {
        mensaje("DESBLOQUEADO", C_VERDE);
    } else {
        mensaje("PIN INCORRECTO", C_ROJO);
    }
}

static void toque_fondo(lv_event_t *e)
{
    if (!S) return;
    if (lv_event_get_code(e) != LV_EVENT_RELEASED) return;
    if (lv_event_get_target(e) != lv_event_get_current_target(e)) return;
    if (S->msg_ticks == 0)
        mensaje("Desliza para acceso rapido", C_MUTED2);
}

static void borrar(lv_event_t *e)
{
    lock_state *s = (lock_state *)lv_event_get_user_data(e);
    if (!s) return;
    if (s->tm) lv_timer_del(s->tm);
    if (s->cv_buf) psram_free(s->cv_buf);
    if (S == s) S = NULL;
    psram_free(s);
}

static lv_obj_t *nota(lv_obj_t *p, int y, const char *title,
                      const char *body, const char *when)
{
    lv_obj_t *n = lv_obj_create(p);
    lv_obj_set_pos(n, 10, y);
    lv_obj_set_size(n, 300, 52);
    clean(n);
    lv_obj_set_style_bg_color(n, lv_color_hex(C_TARJ), 0);
    lv_obj_set_style_bg_opa(n, LV_OPA_80, 0);
    lv_obj_set_style_border_width(n, 1, 0);
    lv_obj_set_style_border_color(n, lv_color_hex(C_TARJ_BD), 0);
    lv_obj_set_style_radius(n, 14, 0);
    lbl(n, 10, 5, title, C_TEXTO, &lv_font_montserrat_14);
    lbl(n, 10, 22, body, C_TEXTO, &lv_font_unscii_8);
    lv_obj_t *w = lbl(n, 210, 22, when, C_MUTED2, &lv_font_unscii_8);
    lv_obj_set_width(w, 80);
    lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_RIGHT, 0);
    clean(w);
    return n;
}

lv_obj_t *app_pantalla_bloqueo(lv_obj_t *parent)
{
    static const int digitos[9] = {1,2,3,4,5,6,7,8,9};
    lock_state *s = (lock_state *)psram_malloc(sizeof(lock_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    S = s;
    s->hh = 9; s->mm = 41;

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_BG1), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* halos de los degradados radiales del HTML */
    lv_obj_t *halo = lv_obj_create(v);
    lv_obj_set_pos(halo, -70, -70);
    lv_obj_set_size(halo, 230, 230);
    clean(halo);
    lv_obj_set_style_bg_color(halo, lv_color_hex(C_MORADO), 0);
    lv_obj_set_style_bg_opa(halo, LV_OPA_50, 0);
    lv_obj_set_style_radius(halo, 999, 0);
    halo = lv_obj_create(v);
    lv_obj_set_pos(halo, 180, 320);
    lv_obj_set_size(halo, 220, 220);
    clean(halo);
    lv_obj_set_style_bg_color(halo, lv_color_hex(C_AZUL), 0);
    lv_obj_set_style_bg_opa(halo, LV_OPA_40, 0);
    lv_obj_set_style_radius(halo, 999, 0);

    /* .bar */
    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    clean(bar);
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, 0);
    lbl(bar, 10, 10, "WI-FI", C_TEXTO, &lv_font_unscii_8);
    lv_obj_t *bat = lbl(bar, 250, 10, "76%", C_TEXTO, &lv_font_unscii_8);
    lv_obj_set_width(bat, 60);
    lv_obj_set_style_text_align(bat, LV_TEXT_ALIGN_RIGHT, 0);
    clean(bat);

    /* .top: hora de 56 px dibujada en canvas */
    s->cv_buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_CHROMA_KEYED(240, 56));
    if (s->cv_buf) {
        s->cv = lv_canvas_create(v);
        lv_canvas_set_buffer(s->cv, s->cv_buf, 240, 56,
                             LV_IMG_CF_TRUE_COLOR_CHROMA_KEYED);
        lv_obj_set_pos(s->cv, 40, 44);
        clean(s->cv);
        pintar_reloj();
    }
    lbl_centro(v, 108, 300, "Jueves, 19 de noviembre",
               C_TEXTO, &lv_font_montserrat_14);
    lbl_centro(v, 128, 300, "24C - SOLEADO", C_MUTED, &lv_font_unscii_8);

    /* .notifications */
    nota(v, 150, "Reproduciendo",
         "Lofi Focus Mix - Reproductor", "Ahora");
    nota(v, 208, "Recordatorio",
         "13:30 - Respaldo de archivos", "En 3 h 49 min");
    nota(v, 266, "Actualizacion",
         "Firmware v1.2.5 disponible", "Hace 20 min");

    /* .unlock: cuatro puntos */
    for (int i = 0; i < 4; i++) {
        s->dots[i] = lv_obj_create(v);
        lv_obj_set_pos(s->dots[i], 121 + i * 22, 330);
        lv_obj_set_size(s->dots[i], 12, 12);
        clean(s->dots[i]);
        lv_obj_set_style_radius(s->dots[i], 999, 0);
        lv_obj_set_style_border_width(s->dots[i], 2, 0);
        lv_obj_set_style_border_color(s->dots[i], lv_color_hex(C_DOT), 0);
        lv_obj_set_style_bg_opa(s->dots[i], LV_OPA_TRANSP, 0);
    }
    /* el HTML muestra dos puntos llenos: ya llevamos 1 y 2 del PIN 1234 */
    pin_acum[0] = 1;
    pin_acum[1] = 2;
    s->pin_n = 2;
    pintar_dots();

    /* teclado 3x3 */
    for (int i = 0; i < 9; i++) {
        int col = i % 3, fil = i / 3;
        lv_obj_t *k = lv_btn_create(v);
        lv_obj_set_pos(k, 50 + col * 76, 350 + fil * 36);
        lv_obj_set_size(k, 68, 32);
        clean(k);
        lv_obj_set_style_bg_color(k, lv_color_hex(C_KEY), 0);
        lv_obj_set_style_bg_opa(k, LV_OPA_70, 0);
        lv_obj_set_style_radius(k, 10, 0);
        lv_obj_t *t = lv_label_create(k);
        char b[2];
        b[0] = (char)('0' + digitos[i]); b[1] = 0;
        lv_label_set_text(t, b);
        lv_obj_set_style_text_font(t, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(t, lv_color_hex(C_TEXTO), 0);
        lv_obj_center(t);
        clean(t);
        lv_obj_add_event_cb(k, tecla_pin, LV_EVENT_CLICKED,
                            (void *)(intptr_t)digitos[i]);
    }
    s->hint = lbl_centro(v, 460, 300, "Introduce el PIN para desbloquear",
                         C_TEXTO, &lv_font_unscii_8);
    lbl_centro(v, 472, 300, "Desliza para acceso rapido",
               C_MUTED2, &lv_font_unscii_8);

    lv_obj_add_event_cb(v, toque_fondo, LV_EVENT_RELEASED, NULL);
    s->tm = lv_timer_create(tick, 1000, NULL);
    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);
    return v;
}
