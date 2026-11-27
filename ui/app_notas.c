/* =====================================================================
 * app_notas.c — notas funcionales con persistencia en SD.
 * Lista con scroll de todas las notas, crear, editar y borrar.
 * Las notas se guardan en /notas/notas.txt.
 * Formato por linea: titulo|cuerpo|fecha|pin  (un registro por linea)
 * Teclado estilo wifi-redes (lv_obj_align al fondo).
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include <fat_filelib.h>
#include <fsutil.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define BG_TOP   0x121B2FUL
#define BG_BOT   0x0B1220UL
#define TEXTO    0xEAF2FFUL
#define MUTED    0x9FB3D1UL
#define OCULT    0x6B7F99UL
#define CARD     0x141F30UL
#define CARD_BD  0x202C3EUL
#define AMAR_BG  0x2A2A18UL
#define AMAR_BD  0x4A4520UL
#define AZUL_BG  0x14243AUL
#define AZUL_BD  0x24466BUL
#define VERDE    0x34D399UL
#define ROJO     0xFB7185UL

#define MAXN 24
#define NOTAS_DIR  "/notas"
#define NOTAS_FILE "/notas/notas.txt"

typedef struct {
    char tit[40];
    char cuerpo[128];
    char fecha[24];
    int pin, usado;
} nota;

typedef struct {
    nota notas[MAXN];
    int n, total, edit_idx;
    lv_obj_t *count, *list, *kb;
    lv_obj_t *editor, *ed_tit, *ed_body, *ed_estado;
} notas_st;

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
                     uint32_t c, const lv_font_t *f, int w)
{
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    if (w) {
        lv_obj_set_width(l, w);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(l, LV_OBJ_FLAG_EVENT_BUBBLE);
    return l;
}

static lv_obj_t *caja(lv_obj_t *p, int x, int y, int w, int h, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_clean(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    return o;
}

static void copiar(char *dst, size_t n, const char *src)
{
    snprintf(dst, n, "%s", src ? src : "");
}

/* ---- persistencia en SD ---- */

static void guardar_notas(notas_st *s)
{
    char buf[256];
    void *f;
    if (!fs_mounted()) return;
    fl_createdirectory(NOTAS_DIR);
    fl_remove(NOTAS_FILE);
    f = fl_fopen(NOTAS_FILE, "w");
    if (!f) return;
    for (int i = 0; i < s->n; i++)
    {
        if (!s->notas[i].usado) continue;
        snprintf(buf, sizeof(buf), "%s|%s|%s|%d\n",
                 s->notas[i].tit, s->notas[i].cuerpo,
                 s->notas[i].fecha, s->notas[i].pin);
        fl_fputs(buf, f);
    }
    fl_fclose(f);
}

static void cargar_notas(notas_st *s)
{
    char buf[512];
    void *f;
    int n = 0;
    if (!fs_mounted()) return;
    fl_createdirectory(NOTAS_DIR);
    f = fl_fopen(NOTAS_FILE, "r");
    if (!f) return;
    n = fl_fread(buf, 1, (int)sizeof(buf) - 1, f);
    fl_fclose(f);
    if (n < 0) n = 0;
    buf[n] = '\0';

    s->n = 0;
    s->total = 0;
    char *p = buf;
    while (*p != '\0' && s->n < MAXN)
    {
        char *fin = strchr(p, '\n');
        int l = fin ? (int)(fin - p) : (int)strlen(p);
        if (l >= (int)sizeof(buf)) l = (int)sizeof(buf) - 1;
        char linea[512];
        memcpy(linea, p, l);
        linea[l] = '\0';
        if (l > 0 && linea[l - 1] == '\r') linea[l - 1] = '\0';

        if (linea[0] != '\0')
        {
            char *t = linea;
            char *c = strchr(t, '|');
            if (c) { *c = '\0'; c++; }
            char *fe = c ? strchr(c, '|') : NULL;
            if (fe) { *fe = '\0'; fe++; }
            char *pi = fe ? strchr(fe, '|') : NULL;
            int pin = 0;
            if (pi) { *pi = '\0'; pi++; pin = atoi(pi); }

            copiar(s->notas[s->n].tit, sizeof(s->notas[s->n].tit), t);
            copiar(s->notas[s->n].cuerpo, sizeof(s->notas[s->n].cuerpo), c ? c : "");
            copiar(s->notas[s->n].fecha, sizeof(s->notas[s->n].fecha), fe ? fe : "Hoy");
            s->notas[s->n].pin = pin;
            s->notas[s->n].usado = 1;
            s->total++;
            s->n++;
        }
        if (!fin) break;
        p = fin + 1;
    }
}

/* forward */
static void row_click(lv_event_t *e);

static void actualizar(notas_st *s)
{
    char b[32];
    snprintf(b, sizeof b, "%d notas", s->total);
    lv_label_set_text(s->count, b);

    lv_obj_clean(s->list);
    for (int i = 0; i < s->n; i++)
    {
        if (!s->notas[i].usado) continue;
        lv_obj_t *row = lv_obj_create(s->list);
        lv_obj_set_size(row, 296, 52);
        lv_clean(row);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x141F30UL), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x202B3AUL), 0);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(row, (void *)(intptr_t)i);
        lv_obj_add_event_cb(row, row_click, LV_EVENT_CLICKED, s);

        lbl(row, 8, 4, s->notas[i].tit, TEXTO, &lv_font_montserrat_14, 0);
        lv_obj_t *p2 = lbl(row, 8, 22, s->notas[i].cuerpo, MUTED, &lv_font_unscii_8, 270);
        lv_label_set_long_mode(p2, LV_LABEL_LONG_DOT);
        lbl(row, 8, 38, s->notas[i].fecha, OCULT, &lv_font_unscii_8, 0);
    }
}

static void row_click(lv_event_t *e)
{
    notas_st *s = (notas_st *)lv_event_get_user_data(e);
    if (!s) return;
    int i = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    if (i < 0 || i >= s->n || !s->notas[i].usado) return;
    s->edit_idx = i;
    lv_obj_clear_flag(s->editor, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(s->ed_estado, "Editar nota");
    lv_textarea_set_text(s->ed_tit, s->notas[i].tit);
    lv_textarea_set_text(s->ed_body, s->notas[i].cuerpo);
    lv_keyboard_set_textarea(s->kb, s->ed_tit);
    lv_obj_clear_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
}

static void nueva_event(lv_event_t *e)
{
    notas_st *s = (notas_st *)lv_event_get_user_data(e);
    if (!s) return;
    for (int i = 0; i < MAXN; i++) {
        if (!s->notas[i].usado) {
            s->edit_idx = i;
            break;
        }
    }
    if (s->edit_idx < 0) return;
    lv_obj_clear_flag(s->editor, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(s->ed_estado, "Nueva nota");
    lv_textarea_set_text(s->ed_tit, "");
    lv_textarea_set_text(s->ed_body, "");
    lv_keyboard_set_textarea(s->kb, s->ed_tit);
    lv_obj_clear_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
}

static void guardar_event(lv_event_t *e)
{
    notas_st *s = (notas_st *)lv_event_get_user_data(e);
    if (!s) return;
    int i = s->edit_idx;
    if (i < 0 || i >= MAXN) return;
    const char *t = lv_textarea_get_text(s->ed_tit);
    const char *c = lv_textarea_get_text(s->ed_body);
    copiar(s->notas[i].tit, sizeof(s->notas[i].tit), t);
    copiar(s->notas[i].cuerpo, sizeof(s->notas[i].cuerpo), c);
    if (!s->notas[i].usado) {
        copiar(s->notas[i].fecha, sizeof(s->notas[i].fecha), "Hoy");
        s->notas[i].pin = 0;
        s->notas[i].usado = 1;
        s->total++;
        if (i >= s->n) s->n = i + 1;
    }
    lv_obj_add_flag(s->editor, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
    guardar_notas(s);
    actualizar(s);
}

static void borrar_event(lv_event_t *e)
{
    notas_st *s = (notas_st *)lv_event_get_user_data(e);
    if (!s) return;
    int i = s->edit_idx;
    if (i >= 0 && i < s->n && s->notas[i].usado) {
        s->notas[i].usado = 0;
        s->total--;
    }
    lv_obj_add_flag(s->editor, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
    guardar_notas(s);
    actualizar(s);
}

static void cerrar_event(lv_event_t *e)
{
    notas_st *s = (notas_st *)lv_event_get_user_data(e);
    if (!s) return;
    lv_obj_add_flag(s->editor, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
}

static void ta_event(lv_event_t *e)
{
    notas_st *s = (notas_st *)lv_event_get_user_data(e);
    if (!s) return;
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *ta = (lv_obj_t *)lv_event_get_target(e);
    if (code == LV_EVENT_FOCUSED) {
        lv_keyboard_set_textarea(s->kb, ta);
        lv_obj_clear_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
    }
}

static void kb_ready(lv_event_t *e)
{
    notas_st *s = (notas_st *)lv_event_get_user_data(e);
    if (s) lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
}

static void borrar(lv_event_t *e)
{
    notas_st *s = (notas_st *)lv_event_get_user_data(e);
    if (s) psram_free(s);
}

lv_obj_t *app_notas(lv_obj_t *parent)
{
    notas_st *s = (notas_st *)psram_malloc(sizeof(*s));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    s->total = 0;
    s->edit_idx = -1;

    cargar_notas(s);

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(BG_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(BG_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);

    /* barra */
    lv_obj_t *bar = caja(v, 0, 0, 320, 34, BG_TOP);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x202B3AUL), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 9, "Notas", TEXTO, &lv_font_montserrat_14, 0);
    s->count = lbl(bar, 226, 12, "0 notas", MUTED, &lv_font_unscii_8, 84);

    /* lista scrollable */
    s->list = lv_obj_create(v);
    lv_obj_set_pos(s->list, 10, 44);
    lv_obj_set_size(s->list, 300, 380);
    lv_clean(s->list);
    lv_obj_set_style_bg_opa(s->list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s->list, 0, 0);
    lv_obj_set_flex_flow(s->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s->list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scroll_dir(s->list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s->list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_row(s->list, 6, 0);

    /* footer con boton nueva */
    caja(v, 0, 438, 320, 1, 0x202B3AUL);
    lbl(v, 14, 450, "Notas", MUTED, &lv_font_unscii_8, 0);
    lv_obj_t *nueva = caja(v, 252, 442, 42, 42, 0xF59E0BUL);
    lv_obj_set_style_radius(nueva, 999, 0);
    lv_obj_set_style_bg_grad_color(nueva, lv_color_hex(0xFACC15UL), 0);
    lv_obj_set_style_bg_grad_dir(nueva, LV_GRAD_DIR_VER, 0);
    lv_obj_add_flag(nueva, LV_OBJ_FLAG_CLICKABLE);
    lbl(nueva, 0, 8, "+", 0x1F2937UL, &lv_font_montserrat_26, 42);
    lv_obj_add_event_cb(nueva, nueva_event, LV_EVENT_CLICKED, s);

    /* editor (oculto) */
    s->editor = caja(v, 0, 34, 320, 446, 0x0B1220UL);
    lv_obj_set_style_border_width(s->editor, 2, 0);
    lv_obj_set_style_border_color(s->editor, lv_color_hex(0x2A3B55UL), 0);
    s->ed_estado = lbl(s->editor, 12, 10, "Nueva nota", TEXTO, &lv_font_montserrat_14, 0);
    s->ed_tit = lv_textarea_create(s->editor);
    lv_obj_set_pos(s->ed_tit, 10, 36);
    lv_obj_set_size(s->ed_tit, 300, 34);
    lv_clean(s->ed_tit);
    lv_obj_set_style_bg_color(s->ed_tit, lv_color_hex(0x162136UL), 0);
    lv_obj_set_style_border_width(s->ed_tit, 1, 0);
    lv_obj_set_style_border_color(s->ed_tit, lv_color_hex(CARD_BD), 0);
    lv_obj_set_style_radius(s->ed_tit, 10, 0);
    lv_obj_set_style_pad_left(s->ed_tit, 8, 0);
    lv_obj_set_style_pad_top(s->ed_tit, 8, 0);
    lv_obj_set_style_text_font(s->ed_tit, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s->ed_tit, lv_color_hex(TEXTO), 0);
    lv_textarea_set_one_line(s->ed_tit, true);
    lv_textarea_set_max_length(s->ed_tit, 38);
    lv_obj_add_event_cb(s->ed_tit, ta_event, LV_EVENT_FOCUSED, s);

    s->ed_body = lv_textarea_create(s->editor);
    lv_obj_set_pos(s->ed_body, 10, 78);
    lv_obj_set_size(s->ed_body, 300, 104);
    lv_clean(s->ed_body);
    lv_obj_set_style_bg_color(s->ed_body, lv_color_hex(0x162136UL), 0);
    lv_obj_set_style_border_width(s->ed_body, 1, 0);
    lv_obj_set_style_border_color(s->ed_body, lv_color_hex(CARD_BD), 0);
    lv_obj_set_style_radius(s->ed_body, 10, 0);
    lv_obj_set_style_pad_left(s->ed_body, 8, 0);
    lv_obj_set_style_pad_top(s->ed_body, 8, 0);
    lv_obj_set_style_text_font(s->ed_body, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(s->ed_body, lv_color_hex(TEXTO), 0);
    lv_textarea_set_max_length(s->ed_body, 126);
    lv_obj_add_event_cb(s->ed_body, ta_event, LV_EVENT_FOCUSED, s);

    /* botones del editor */
    lv_obj_t *bguardar = caja(s->editor, 12, 190, 92, 30, VERDE);
    lv_obj_set_style_radius(bguardar, 8, 0);
    lv_obj_add_flag(bguardar, LV_OBJ_FLAG_CLICKABLE);
    lbl(bguardar, 0, 8, "Guardar", 0x1F2937UL, &lv_font_unscii_8, 92);
    lv_obj_add_event_cb(bguardar, guardar_event, LV_EVENT_CLICKED, s);

    lv_obj_t *bborrar = caja(s->editor, 114, 190, 92, 30, ROJO);
    lv_obj_set_style_radius(bborrar, 8, 0);
    lv_obj_add_flag(bborrar, LV_OBJ_FLAG_CLICKABLE);
    lbl(bborrar, 0, 8, "Borrar", 0x1F2937UL, &lv_font_unscii_8, 92);
    lv_obj_add_event_cb(bborrar, borrar_event, LV_EVENT_CLICKED, s);

    lv_obj_t *bcerrar = caja(s->editor, 216, 190, 92, 30, 0x35404FUL);
    lv_obj_set_style_radius(bcerrar, 8, 0);
    lv_obj_add_flag(bcerrar, LV_OBJ_FLAG_CLICKABLE);
    lbl(bcerrar, 0, 8, "Cerrar", TEXTO, &lv_font_unscii_8, 92);
    lv_obj_add_event_cb(bcerrar, cerrar_event, LV_EVENT_CLICKED, s);

    /* teclado (patron wifi-redes / settings) */
    s->kb = lv_keyboard_create(v);
    lv_obj_set_size(s->kb, 320, 230);
    lv_obj_align(s->kb, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_keyboard_set_mode(s->kb, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(s->kb, s->ed_tit);
    lv_obj_add_event_cb(s->kb, kb_ready, LV_EVENT_READY, s);
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);

    lv_obj_add_flag(s->editor, LV_OBJ_FLAG_HIDDEN);
    actualizar(s);
    return v;
}
