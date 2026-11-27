/* =====================================================================
 * app_calendario.c — vista fiel a calendario.html en 320x480.
 * Barra "Calendario / Sincronizado", cabecera con nav, dias de la
 * semana L..D, rejilla 7x6 con puntos verdes de evento, dia 19
 * seleccionado y agenda de tres eventos con barras azul/verde/naranja.
 * Las flechas navegan meses y tocar un dia cambia la agenda.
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
#define C_DIM    0x55657DUL
#define C_ACC    0x4DA3FFUL
#define C_HOY    0x1E3A5FUL
#define C_HOY_BD 0x3B6FA8UL
#define C_EVENTO 0x34D399UL
#define C_NARAN  0xFB923CUL
#define C_TARJ   0x1A2436UL
#define C_LINEA  0x2A3444UL

static const char *MESES[12] = {
    "Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio",
    "Julio", "Agosto", "Septiembre", "Octubre", "Noviembre", "Diciembre"
};
static const char *DIAS[7] = {"Domingo", "Lunes", "Martes", "Miercoles",
                              "Jueves", "Viernes", "Sabado"};
static const int EVENTOS[] = {3, 6, 11, 18, 21, 26, 30};

typedef struct {
    int anio, mes, sel, anadido;
    lv_obj_t *cas[42], *num[42], *punto[42];
    lv_obj_t *titulo, *ag_titulo, *ag[3], *ag_txt[3], *ag_sub[3];
} calend;
static calend *g_cal;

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

static int bisiesto(int a)
{
    return (a % 4 == 0 && a % 100 != 0) || (a % 400 == 0);
}

static int dias_mes(int a, int m)
{
    static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && bisiesto(a)) return 29;
    return d[m - 1];
}

/* primer dia del mes: 0 = lunes, 6 = domingo (Zeller) */
static int primer_lunes(int a, int m)
{
    int q = 1, mm = m, yy = a;
    if (mm < 3) { mm += 12; yy--; }
    int K = yy % 100, J = yy / 100;
    int h = (q + 13 * (mm + 1) / 5 + K + K / 4 + J / 4 + 5 * J) % 7;
    return (h + 5) % 7;
}

static int dia_semana(int a, int m, int d)
{
    int mm = m, yy = a;
    if (mm < 3) { mm += 12; yy--; }
    int K = yy % 100, J = yy / 100;
    int h = (d + 13 * (mm + 1) / 5 + K + K / 4 + J / 4 + 5 * J) % 7;
    return (h + 5) % 7;          /* 0 = lunes */
}

static int con_evento(int d)
{
    for (unsigned i = 0; i < sizeof(EVENTOS) / sizeof(EVENTOS[0]); i++)
        if (EVENTOS[i] == d) return 1;
    return 0;
}

static void agenda(calend *s)
{
    char b[64];
    snprintf(b, sizeof b, "%s %d%s", DIAS[dia_semana(s->anio, s->mes, s->sel)],
             s->sel, s->anadido ? " - Evento anadido" : " - Agenda");
    lv_label_set_text(s->ag_titulo, b);

    static const char *tit[] = {
        "09:00 - Revision dashboard UI",
        "13:30 - Respaldo de archivos",
        "18:00 - Actualizar firmware OTA"
    };
    static const char *sub[] = {
        "Diseno y pruebas en pantalla 3.5",
        "Gestor de archivos / SD",
        "Sistema - WiFi requerido"
    };
    static const char *tit2[] = {
        "09:30 - Revisar tareas",
        "13:00 - Copia de seguridad",
        "18:30 - Sync de dispositivos"
    };
    static const char *sub2[] = {
        "Lista de pendientes del dia",
        "Gestor de archivos / SD",
        "Conexion Wi-Fi requerida"
    };
    int Tipico = (s->anio == 2026 && s->mes == 11 && s->sel == 19);
    for (int i = 0; i < 3; i++) {
        lv_label_set_text(s->ag_txt[i], Tipico ? tit[i] : tit2[i]);
        lv_label_set_text(s->ag_sub[i], Tipico ? sub[i] : sub2[i]);
    }
}

static void pintar(calend *s)
{
    char b[64];
    snprintf(b, sizeof b, "%s %d", MESES[s->mes - 1], s->anio);
    lv_label_set_text(s->titulo, b);

    int ini = primer_lunes(s->anio, s->mes);
    int dm = dias_mes(s->anio, s->mes);
    int pm = (s->mes == 1) ? 12 : s->mes - 1;
    int pa = (s->mes == 1) ? s->anio - 1 : s->anio;
    int dpm = dias_mes(pa, pm);

    for (int i = 0; i < 42; i++) {
        int d = i - ini + 1;
        int actual = 1;
        if (d < 1)          { d = dpm + d; actual = 0; }
        else if (d > dm)    { d = d - dm; actual = 0; }
        char num[4];
        snprintf(num, sizeof num, "%d", d);
        lv_label_set_text(s->num[i], num);

        int hoy = (actual && s->anio == 2026 && s->mes == 11 && d == 19);
        int sel = (actual && d == s->sel);
        uint32_t bg = actual ? (sel ? C_ACC : (hoy ? C_HOY : C_TARJ)) : C_TARJ;
        lv_obj_set_style_bg_color(s->cas[i], lv_color_hex(bg), 0);
        if (hoy && !sel) {
            lv_obj_set_style_border_width(s->cas[i], 1, 0);
            lv_obj_set_style_border_color(s->cas[i], lv_color_hex(C_HOY_BD), 0);
        } else {
            lv_obj_set_style_border_width(s->cas[i], 0, 0);
        }
        lv_obj_set_style_text_color(s->num[i],
            lv_color_hex(actual ? ((sel || hoy) ? 0xFFFFFFUL : C_TEXTO) : C_DIM), 0);
        int ev = actual && (con_evento(d) || (s->anadido && d == s->sel));
        if (ev) lv_obj_clear_flag(s->punto[i], LV_OBJ_FLAG_HIDDEN);
        else    lv_obj_add_flag(s->punto[i], LV_OBJ_FLAG_HIDDEN);
    }
    agenda(s);
}

static void mes_event(lv_event_t *e)
{
    calend *s = g_cal;
    if (!s) return;
    int delta = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    s->mes += delta;
    if (s->mes > 12) { s->mes = 1; s->anio++; }
    if (s->mes < 1)  { s->mes = 12; s->anio--; }
    if (s->sel > dias_mes(s->anio, s->mes)) s->sel = dias_mes(s->anio, s->mes);
    s->anadido = 0;
    pintar(s);
}

static void dia_event(lv_event_t *e)
{
    calend *s = g_cal;
    if (!s) return;
    int i = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    int ini = primer_lunes(s->anio, s->mes);
    int dm = dias_mes(s->anio, s->mes);
    int d = i - ini + 1;
    if (d < 1 || d > dm) return;
    s->sel = d;
    s->anadido = 0;
    pintar(s);
}

static void anadir_event(lv_event_t *e)
{
    calend *s = g_cal;
    (void)e;
    if (!s) return;
    s->anadido = 1;
    pintar(s);
}

lv_obj_t *app_calendario(lv_obj_t *parent)
{
    calend *s = (calend *)malloc(sizeof(calend));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_cal = s;
    s->anio = 2026;
    s->mes = 11;
    s->sel = 19;

    lv_obj_t *v = lv_obj_create(parent);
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
    lbl(bar, 10, 10, "Calendario", C_TEXTO, NULL);
    lbl(bar, 240, 10, "Sincronizado", C_MUTED, &lv_font_unscii_8);

    /* cabecera con flechas */
    lv_obj_t *prev = lv_btn_create(v);
    lv_obj_set_pos(prev, 10, 42);
    lv_obj_set_size(prev, 30, 24);
    limpio(prev);
    lv_obj_set_style_bg_opa(prev, LV_OPA_TRANSP, 0);
    lv_obj_t *lp = lv_label_create(prev);
    lv_label_set_text(lp, "<");
    lv_obj_set_style_text_font(lp, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lp, lv_color_hex(C_MUTED), 0);
    lv_obj_center(lp);
    lv_obj_clear_flag(lp, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(prev, mes_event, LV_EVENT_CLICKED, (void *)-1);

    s->titulo = lbl(v, 70, 44, "", C_TEXTO, &lv_font_montserrat_18);
    lv_obj_set_width(s->titulo, 180);
    lv_obj_set_style_text_align(s->titulo, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *next = lv_btn_create(v);
    lv_obj_set_pos(next, 280, 42);
    lv_obj_set_size(next, 30, 24);
    limpio(next);
    lv_obj_set_style_bg_opa(next, LV_OPA_TRANSP, 0);
    lv_obj_t *ln = lv_label_create(next);
    lv_label_set_text(ln, ">");
    lv_obj_set_style_text_font(ln, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(ln, lv_color_hex(C_MUTED), 0);
    lv_obj_center(ln);
    lv_obj_clear_flag(ln, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(next, mes_event, LV_EVENT_CLICKED, (void *)1);

    /* L M X J V S D */
    static const char *dow[] = {"L", "M", "X", "J", "V", "S", "D"};
    for (int i = 0; i < 7; i++)
        lbl(v, 10 + i * 43 + 16, 72, dow[i], C_MUTED, &lv_font_unscii_8);

    /* rejilla 7x6, celdas de 39px con hueco de 4 */
    for (int i = 0; i < 42; i++) {
        int r = i / 7, c = i % 7;
        lv_obj_t *d = lv_obj_create(v);
        lv_obj_set_pos(d, 10 + c * 43, 86 + r * 43);
        lv_obj_set_size(d, 39, 39);
        limpio(d);
        lv_obj_set_style_radius(d, 10, 0);
        lv_obj_set_style_bg_color(d, lv_color_hex(C_TARJ), 0);
        lv_obj_t *n = lv_label_create(d);
        lv_label_set_text(n, "");
        lv_obj_center(n);
        lv_obj_set_style_text_color(n, lv_color_hex(C_TEXTO), 0);
        lv_obj_clear_flag(n, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *p = lv_obj_create(d);
        lv_obj_set_pos(p, 17, 31);
        lv_obj_set_size(p, 4, 4);
        limpio(p);
        lv_obj_set_style_radius(p, 2, 0);
        lv_obj_set_style_bg_color(p, lv_color_hex(C_EVENTO), 0);
        lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(d, dia_event, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        s->cas[i] = d;
        s->num[i] = n;
        s->punto[i] = p;
    }

    /* agenda */
    s->ag_titulo = lbl(v, 14, 350, "", C_MUTED, &lv_font_unscii_8);
    lv_obj_t *mas = lv_btn_create(v);
    lv_obj_set_pos(mas, 246, 346);
    lv_obj_set_size(mas, 60, 20);
    limpio(mas);
    lv_obj_set_style_bg_opa(mas, LV_OPA_TRANSP, 0);
    lv_obj_t *lm = lv_label_create(mas);
    lv_label_set_text(lm, "+ Evento");
    lv_obj_set_style_text_font(lm, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(lm, lv_color_hex(C_ACC), 0);
    lv_obj_center(lm);
    lv_obj_clear_flag(lm, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(mas, anadir_event, LV_EVENT_CLICKED, NULL);

    static const uint32_t barras[3] = {C_ACC, C_EVENTO, C_NARAN};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *t = lv_obj_create(v);
        lv_obj_set_pos(t, 10, 372 + i * 34);
        lv_obj_set_size(t, 300, 30);
        limpio(t);
        lv_obj_set_style_radius(t, 12, 0);
        lv_obj_set_style_bg_color(t, lv_color_hex(C_TARJ), 0);
        lv_obj_set_style_border_width(t, 1, 0);
        lv_obj_set_style_border_color(t, lv_color_hex(C_LINEA), 0);
        lv_obj_t *barra = lv_obj_create(t);
        lv_obj_set_pos(barra, 6, 6);
        lv_obj_set_size(barra, 4, 18);
        limpio(barra);
        lv_obj_set_style_radius(barra, 2, 0);
        lv_obj_set_style_bg_color(barra, lv_color_hex(barras[i]), 0);
        s->ag_txt[i] = lbl(t, 18, 3, "", C_TEXTO, &lv_font_montserrat_14);
        s->ag_sub[i] = lbl(t, 18, 19, "", C_MUTED, &lv_font_unscii_8);
        s->ag[i] = t;
    }

    pintar(s);
    return v;
}
