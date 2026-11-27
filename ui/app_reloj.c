/* =====================================================================
 * app_reloj.c — vista fiel a reloj.html (320x480).
 * Barra "Reloj / Alarma - Temporizador", 4 pildoras, hora grande,
 * fecha, reloj analogico de 120 px con agujas y lista de alarmas
 * con interruptores.  Las pildoras CRONO y TIMER son funcionales.
 * lv_timer de 100 ms mueve la hora, el cronometro y la cuenta atras;
 * se borra al eliminar la pantalla.
 * ===================================================================== */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP      0x121B2FUL
#define C_BOT      0x0B1220UL
#define C_BAR_BD   0x2A3344UL
#define C_TEXTO    0xEAF2FFUL
#define C_MUTED    0x9FB3D1UL
#define C_AZUL     0x4DA3FFUL
#define C_VERDE    0x34D399UL
#define C_GRIS     0x3A4557UL
#define C_BLANCO   0xFFFFFFUL
#define C_ROJO     0xFB7185UL
#define C_AGUJA_M  0x93C5FDUL
#define C_ROW      0x192334UL
#define C_ROW_BD   0x283347UL

static const unsigned char DIG[11][7] = {
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    {0x00,0x04,0x04,0x00,0x04,0x04,0x00}
};

typedef struct {
    lv_timer_t *tm;
    lv_obj_t *tabs[4];
    lv_obj_t *digitos;
    lv_obj_t *analogico;
    lv_obj_t *fecha;
    lv_obj_t *seccion;
    lv_obj_t *nueva;
    lv_obj_t *rows[4];
    lv_obj_t *tog[4];
    lv_obj_t *nota;
    lv_obj_t *sw_run, *sw_reset;
    lv_obj_t *tm_menos, *tm_mas, *tm_run;
    void *dig_buf, *ana_buf;
    int modo;
    int ticks;
    int hh, mm, ss;
    int sw_cs, sw_on;
    int tm_left, tm_on;
    int alarma[4];
} clock_state;

static clock_state *C;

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

static void pintar_digitos(const char *s)
{
    lv_draw_rect_dsc_t rd;
    int x = 42, i, d, r, c;
    if (!C || !C->digitos) return;
    lv_canvas_fill_bg(C->digitos, lv_color_hex(0x00FF00), LV_OPA_COVER);
    lv_draw_rect_dsc_init(&rd);
    rd.bg_color = lv_color_hex(C_BLANCO);
    rd.bg_opa = LV_OPA_COVER;
    rd.border_width = 0;
    rd.radius = 1;
    for (i = 0; i < 5 && s[i]; i++) {
        d = (s[i] == ':') ? 10 : (s[i] - '0');
        if (d < 0 || d > 10) d = 0;
        if (i == 2) x += 6;
        for (r = 0; r < 7; r++)
            for (c = 0; c < 5; c++)
                if (DIG[d][r] & (0x10 >> c))
                    lv_canvas_draw_rect(C->digitos, x + c * 6,
                                        r * 6, 6, 6, &rd);
        x += (i == 2) ? 12 : 5 * 6 + 6;
    }
}

static void mano(lv_draw_line_dsc_t *ld, int ang, int len)
{
    lv_point_t p[2];
    int16_t sn = lv_trigo_sin((int16_t)(ang % 360));
    int16_t cs = lv_trigo_cos((int16_t)(ang % 360));
    p[0].x = 60; p[0].y = 60;
    p[1].x = 60 + (len * sn) / 32767;
    p[1].y = 60 - (len * cs) / 32767;
    lv_canvas_draw_line(C->analogico, p, 2, ld);
}

static void pintar_analogico(void)
{
    lv_draw_line_dsc_t ld;
    lv_draw_rect_dsc_t rd;
    if (!C || !C->analogico) return;
    lv_canvas_fill_bg(C->analogico, lv_color_hex(0x00FF00), LV_OPA_COVER);
    lv_draw_line_dsc_init(&ld);
    ld.color = lv_color_hex(0x334155);
    ld.width = 2;
    ld.round_end = 1;
    for (int a = 0; a < 360; a += 30) mano(&ld, a, a % 90 ? 48 : 52);
    ld.width = 4;
    ld.color = lv_color_hex(C_BLANCO);
    mano(&ld, (C->hh % 12) * 30 + C->mm / 2, 28);
    ld.width = 3;
    ld.color = lv_color_hex(C_AGUJA_M);
    mano(&ld, C->mm * 6 + C->ss / 10, 40);
    ld.width = 2;
    ld.color = lv_color_hex(C_ROJO);
    mano(&ld, C->ss * 6, 46);
    lv_draw_rect_dsc_init(&rd);
    rd.bg_color = lv_color_hex(C_BLANCO);
    rd.bg_opa = LV_OPA_COVER;
    rd.border_width = 0;
    rd.radius = 3;
    lv_canvas_draw_rect(C->analogico, 57, 57, 6, 6, &rd);
}

static void actualizar_hora(void)
{
    char b[8];
    if (!C) return;
    snprintf(b, sizeof b, "%02d:%02d", C->hh, C->mm);
    pintar_digitos(b);
    pintar_analogico();
}

static void poner_toggle(int i)
{
    if (!C || i < 0 || i > 3) return;
    lv_obj_set_style_bg_color(C->tog[i],
        lv_color_hex(C->alarma[i] ? C_VERDE : C_GRIS), 0);
    lv_obj_set_x(lv_obj_get_child(C->tog[i], 0),
                 C->alarma[i] ? 16 : 2);
}

static void tick(lv_timer_t *t)
{
    char b[16];
    (void)t;
    if (!C) return;
    C->ticks++;
    if (C->ticks % 10 == 0) {
        C->ss++;
        if (C->ss >= 60) { C->ss = 0; C->mm++; }
        if (C->mm >= 60) { C->mm = 0; C->hh = (C->hh + 1) % 24; }
        if (C->modo == 0) actualizar_hora();
        if (C->modo == 3 && C->tm_on) {
            C->tm_left--;
            if (C->tm_left <= 0) { C->tm_left = 0; C->tm_on = 0; }
            snprintf(b, sizeof b, "%02d:%02d",
                     C->tm_left / 60, C->tm_left % 60);
            pintar_digitos(b);
        }
    }
    if (C->modo == 2 && C->sw_on) {
        C->sw_cs++;
        snprintf(b, sizeof b, "%02d:%02d",
                 (C->sw_cs / 100) % 60, C->sw_cs % 100);
        pintar_digitos(b);
    }
}

static void cb_tab(lv_event_t *e)
{
    int n = e ? (int)(intptr_t)lv_event_get_user_data(e) : 0;
    if (!C) return;
    C->modo = n;
    for (int i = 0; i < 4; i++) {
        if (i == n) {
            lv_obj_set_style_bg_color(C->tabs[i], lv_color_hex(0x1D3450), 0);
            lv_obj_set_style_border_width(C->tabs[i], 1, 0);
            lv_obj_set_style_border_color(C->tabs[i], lv_color_hex(C_AZUL), 0);
        } else {
            lv_obj_set_style_bg_color(C->tabs[i], lv_color_hex(0x1A2433), 0);
            lv_obj_set_style_border_width(C->tabs[i], 0, 0);
        }
    }
    /* reloj analogico y fecha solo en la pildora Reloj */
    if (C->digitos) lv_obj_set_y(C->digitos, (n == 2 || n == 3) ? 110 : 76);
    if (n == 0) lv_obj_clear_flag(C->fecha, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(C->fecha, LV_OBJ_FLAG_HIDDEN);
    if (n == 0) lv_obj_clear_flag(C->analogico, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(C->analogico, LV_OBJ_FLAG_HIDDEN);

    /* lista de alarmas: modo 0 abajo, modo 1 arriba, oculta en 2 y 3 */
    int ysec = (n == 0) ? 276 : (n == 1) ? 86 : 276;
    int yrow = (n == 0) ? 290 : (n == 1) ? 102 : 290;
    lv_obj_set_y(C->seccion, ysec);
    for (int i = 0; i < 4; i++) lv_obj_set_y(C->rows[i], yrow + i * 46);
    lv_obj_set_y(C->nueva, ysec);
    if (n == 0 || n == 1) {
        lv_obj_clear_flag(C->seccion, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(C->nueva, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < 4; i++)
            lv_obj_clear_flag(C->rows[i], LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(C->seccion, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(C->nueva, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < 4; i++)
            lv_obj_add_flag(C->rows[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* controles de cronometro / temporizador */
    if (n == 2) {
        lv_obj_clear_flag(C->sw_run, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(C->sw_reset, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(C->sw_run, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(C->sw_reset, LV_OBJ_FLAG_HIDDEN);
    }
    if (n == 3) {
        lv_obj_clear_flag(C->tm_menos, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(C->tm_mas, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(C->tm_run, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(C->tm_menos, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(C->tm_mas, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(C->tm_run, LV_OBJ_FLAG_HIDDEN);
    }
    if (C->nota) {
        if (n == 1) { lv_obj_clear_flag(C->nota, LV_OBJ_FLAG_HIDDEN);
                      lv_obj_set_y(C->nota, 300); }
        else if (n == 2) { lv_obj_clear_flag(C->nota, LV_OBJ_FLAG_HIDDEN);
                           lv_obj_set_y(C->nota, 290); }
        else if (n == 3) { lv_obj_clear_flag(C->nota, LV_OBJ_FLAG_HIDDEN);
                           lv_obj_set_y(C->nota, 290); }
        else lv_obj_add_flag(C->nota, LV_OBJ_FLAG_HIDDEN);
    }
    if (n == 2) {
        int cs = C->sw_cs;
        char b[16];
        snprintf(b, sizeof b, "%02d:%02d", (cs / 100) % 60, cs % 100);
        pintar_digitos(b);
    } else if (n == 3) {
        char b[16];
        snprintf(b, sizeof b, "%02d:%02d", C->tm_left / 60, C->tm_left % 60);
        pintar_digitos(b);
    } else if (n == 0) {
        actualizar_hora();
    }
}

static void cb_alarma(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (!C) return;
    C->alarma[i] = !C->alarma[i];
    poner_toggle(i);
}
static void cb_nueva(lv_event_t *e)
{
    (void)e;
    if (!C) return;
    C->alarma[3] = 1;
    poner_toggle(3);
    lv_obj_clear_flag(C->rows[3], LV_OBJ_FLAG_HIDDEN);
}
static void cb_sw_run(lv_event_t *e)
{
    (void)e;
    if (C) C->sw_on = !C->sw_on;
}
static void cb_sw_reset(lv_event_t *e)
{
    (void)e;
    if (!C) return;
    C->sw_on = 0; C->sw_cs = 0;
    pintar_digitos("00:00");
}
static void cb_tm_menos(lv_event_t *e)
{
    (void)e;
    char b[16];
    if (!C) return;
    C->tm_left += 60;
    snprintf(b, sizeof b, "%02d:%02d", C->tm_left / 60, C->tm_left % 60);
    pintar_digitos(b);
}
static void cb_tm_mas(lv_event_t *e)
{
    (void)e;
    char b[16];
    if (!C) return;
    C->tm_left -= 60;
    if (C->tm_left < 0) C->tm_left = 0;
    snprintf(b, sizeof b, "%02d:%02d", C->tm_left / 60, C->tm_left % 60);
    pintar_digitos(b);
}
static void cb_tm_run(lv_event_t *e)
{
    (void)e;
    if (C) C->tm_on = !C->tm_on;
}
static void borrar(lv_event_t *e)
{
    clock_state *s = (clock_state *)lv_event_get_user_data(e);
    if (!s) return;
    if (s->tm) lv_timer_del(s->tm);
    if (s->dig_buf) psram_free(s->dig_buf);
    if (s->ana_buf) psram_free(s->ana_buf);
    if (C == s) C = NULL;
    psram_free(s);
}

static lv_obj_t *btn_texto(lv_obj_t *p, int x, int y, int w,
                           const char *t, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, 34);
    clean(b);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1D3450), 0);
    lv_obj_t *l = lbl(b, 0, 9, t, C_TEXTO, &lv_font_unscii_8);
    lv_obj_set_width(l, w);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    return b;
}

lv_obj_t *app_reloj(lv_obj_t *parent)
{
    static const char *pestanas[4] = {"RELOJ", "ALARMA", "CRONO", "TIMER"};
    clock_state *s = (clock_state *)psram_malloc(sizeof(clock_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    s->hh = 9; s->mm = 41;
    s->alarma[0] = 1; s->alarma[1] = 1; s->alarma[2] = 0; s->alarma[3] = 0;
    s->tm_left = 30;
    C = s;

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* .bar */
    lv_obj_t *bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_70, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 9, "Reloj", C_TEXTO, &lv_font_montserrat_14);
    lbl(bar, 200, 11, "Alarma - Temporizador", C_MUTED, &lv_font_unscii_8);

    /* .tabs */
    for (int i = 0; i < 4; i++) {
        s->tabs[i] = lv_btn_create(v);
        lv_obj_set_pos(s->tabs[i], 10 + i * 76, 40);
        lv_obj_set_size(s->tabs[i], 72, 28);
        clean(s->tabs[i]);
        lv_obj_set_style_radius(s->tabs[i], 10, 0);
        lv_obj_set_style_bg_color(s->tabs[i], lv_color_hex(0x1A2433), 0);
        lv_obj_t *t = lbl(s->tabs[i], 0, 9, pestanas[i], C_MUTED,
                          &lv_font_unscii_8);
        lv_obj_set_width(t, 72);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_add_event_cb(s->tabs[i], cb_tab, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    /* hora grande en canvas con la tipografia bitmap del diseno */
    s->dig_buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_CHROMA_KEYED(240, 44));
    if (s->dig_buf) {
        s->digitos = lv_canvas_create(v);
        lv_canvas_set_buffer(s->digitos, s->dig_buf, 240, 44,
                             LV_IMG_CF_TRUE_COLOR_CHROMA_KEYED);
        lv_obj_set_pos(s->digitos, 40, 76);
        clean(s->digitos);
    }
    s->fecha = lbl(v, 0, 124, "Jueves, 19 de noviembre - Casa",
                   C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(s->fecha, 320);
    lv_obj_set_style_text_align(s->fecha, LV_TEXT_ALIGN_CENTER, 0);

    /* reloj analogico */
    s->ana_buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_CHROMA_KEYED(120, 120));
    if (s->ana_buf) {
        s->analogico = lv_canvas_create(v);
        lv_canvas_set_buffer(s->analogico, s->ana_buf, 120, 120,
                             LV_IMG_CF_TRUE_COLOR_CHROMA_KEYED);
        lv_obj_set_pos(s->analogico, 100, 148);
        clean(s->analogico);
        pintar_analogico();
    }

    /* .section proximas alarmas */
    s->seccion = lv_obj_create(v);
    lv_obj_set_pos(s->seccion, 12, 276);
    lv_obj_set_size(s->seccion, 296, 12);
    clean(s->seccion);
    lv_obj_set_style_bg_opa(s->seccion, LV_OPA_TRANSP, 0);
    lbl(s->seccion, 0, 0, "Proximas alarmas", C_MUTED, &lv_font_unscii_8);
    s->nueva = lbl(s->seccion, 220, 0, "+ Nueva", C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(s->nueva, 76);
    lv_obj_set_style_text_align(s->nueva, LV_TEXT_ALIGN_RIGHT, 0);

    static const char *horas[4] = {"07:00", "13:30", "22:00", "06:30"};
    static const char *det[4] = {"Lun-Vie - Despertar", "Hoy - Recordatorio",
                                 "Diaria - Dormir", "Nueva alarma"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *r = lv_btn_create(v);
        lv_obj_set_pos(r, 10, 290 + i * 46);
        lv_obj_set_size(r, 300, 42);
        clean(r);
        lv_obj_set_style_bg_color(r, lv_color_hex(C_ROW), 0);
        lv_obj_set_style_border_width(r, 1, 0);
        lv_obj_set_style_border_color(r, lv_color_hex(C_ROW_BD), 0);
        lv_obj_set_style_radius(r, 12, 0);
        lbl(r, 12, 4, horas[i], C_TEXTO, &lv_font_montserrat_18);
        lbl(r, 12, 26, det[i], C_MUTED, &lv_font_unscii_8);
        lv_obj_t *tog = lv_obj_create(r);
        lv_obj_set_pos(tog, 250, 11);
        lv_obj_set_size(tog, 34, 20);
        clean(tog);
        lv_obj_set_style_radius(tog, 999, 0);
        lv_obj_set_style_bg_color(tog, lv_color_hex(C_GRIS), 0);
        lv_obj_t *knob = lv_obj_create(tog);
        lv_obj_set_pos(knob, 2, 2);
        lv_obj_set_size(knob, 16, 16);
        clean(knob);
        lv_obj_set_style_radius(knob, 999, 0);
        lv_obj_set_style_bg_color(knob, lv_color_hex(C_BLANCO), 0);
        s->tog[i] = tog;
        s->rows[i] = r;
        lv_obj_add_event_cb(r, cb_alarma, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
        poner_toggle(i);
    }
    lv_obj_add_flag(s->rows[3], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s->nueva, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s->nueva, cb_nueva, LV_EVENT_CLICKED, NULL);

    /* controles de cronometro y temporizador (ocultos al inicio) */
    s->sw_run = btn_texto(v, 30, 200, 120, "INICIO/PARAR", cb_sw_run);
    s->sw_reset = btn_texto(v, 170, 200, 120, "RESET", cb_sw_reset);
    s->tm_menos = btn_texto(v, 20, 200, 88, "-1 MIN", cb_tm_menos);
    s->tm_mas = btn_texto(v, 116, 200, 88, "+1 MIN", cb_tm_mas);
    s->tm_run = btn_texto(v, 212, 200, 88, "INICIO", cb_tm_run);
    s->nota = lbl(v, 0, 290, "TOCA PARA CAMBIAR", C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(s->nota, 320);
    lv_obj_set_style_text_align(s->nota, LV_TEXT_ALIGN_CENTER, 0);

    actualizar_hora();
    cb_tab(NULL);                 /* deja activa la pildora Reloj (user_data NULL) */
    s->tm = lv_timer_create(tick, 100, NULL);
    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);
    return v;
}
