/* =====================================================================
 * app_monitor-sensores.c — vista fiel a monitor-sensores.html (320x480).
 * Barra "Sensores y GPIO", pestañas Sensores/GPIO/I2C-SPI, dos tarjetas,
 * tarjeta ancha del ADC con grafica, estado GPIO y lista de perifericos.
 * Las pestañas cambian de panel y los pines se pueden conmutar con el dedo.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define BG_TOP   0x121B2FUL
#define BG_BOT   0x0B1220UL
#define TEXTO    0xEAF2FFUL
#define MUTED    0x9FB3D1UL
#define VERDE_L  0x6EE7B7UL
#define AMARILLO 0xFCD34DUL
#define CARD     0x141F30UL
#define CARD_BD  0x202C3EUL
#define ACTIVE   0x1D3D35UL
#define ACTIVE_BD 0x2D6B57UL
#define GRAFICA  0x08101DUL
#define AZUL     0x4DA3FFUL
#define PIN_HI   0x1F4A3CUL
#define PIN_LO   0x152032UL

static const int IO_NUM[8] = { 2, 4, 5, 12, 13, 14, 15, 16 };

typedef struct {
    lv_timer_t *tm;
    int tab, tick, temp, raw, mv, gpio[8];
    lv_point_t pts[10];
    lv_obj_t *linea;
    lv_obj_t *temp_l, *vol_l, *raw_l;
    lv_obj_t *panel[3], *tab_l[3];
    lv_obj_t *pin[2][8];
} sensor_st;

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

static void pintar_pin(sensor_st *s, int i)
{
    char b[12];
    snprintf(b, sizeof b, "IO%d %c", IO_NUM[i], s->gpio[i] ? 'H' : 'L');
    for (int k = 0; k < 2; k++)
    {
        if (!s->pin[k][i]) continue;
        lv_label_set_text(s->pin[k][i], b);
        lv_obj_set_style_bg_color(s->pin[k][i],
            lv_color_hex(s->gpio[i] ? PIN_HI : PIN_LO), 0);
        lv_obj_set_style_text_color(s->pin[k][i],
            lv_color_hex(s->gpio[i] ? VERDE_L : MUTED), 0);
    }
}

static void pin_event(lv_event_t *e)
{
    sensor_st *s = (sensor_st *)lv_event_get_user_data(e);
    if (!s) return;
    int i = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    if (i < 0 || i > 7) return;
    s->gpio[i] = !s->gpio[i];
    pintar_pin(s, i);
}

static void tab_event(lv_event_t *e)
{
    sensor_st *s = (sensor_st *)lv_event_get_user_data(e);
    if (!s) return;
    s->tab = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    for (int i = 0; i < 3; i++)
    {
        if (s->panel[i]) {
            if (i == s->tab) lv_obj_clear_flag(s->panel[i], LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(s->panel[i], LV_OBJ_FLAG_HIDDEN);
        }
        if (s->tab_l[i]) {
            lv_obj_set_style_bg_color(s->tab_l[i],
                lv_color_hex(i == s->tab ? ACTIVE : 0x141F30UL), 0);
            lv_obj_set_style_text_color(s->tab_l[i],
                lv_color_hex(i == s->tab ? VERDE_L : MUTED), 0);
        }
    }
}

static void tick(lv_timer_t *t)
{
    sensor_st *s = (sensor_st *)t->user_data;
    if (!s) return;
    s->tick++;
    s->temp = 410 + ((s->tick % 5) - 2);
    s->raw = 3012 + ((s->tick % 7) - 3) * 7;
    s->mv = 2430 + ((s->tick % 7) - 3) * 3;
    char b[32];
    snprintf(b, sizeof b, "%d.%d", s->temp / 10, s->temp % 10);
    lv_label_set_text(s->temp_l, b);
    snprintf(b, sizeof b, "%d.%02d V - %d raw", s->mv / 1000,
             (s->mv / 10) % 100, s->raw);
    lv_label_set_text(s->vol_l, b);

    for (int i = 0; i < 9; i++) s->pts[i].y = s->pts[i+1].y;
    s->pts[9].y = 16 + (unsigned)(s->tick * 7 + (s->tick % 4) * 11) % 26;
    lv_line_set_points(s->linea, s->pts, 10);
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

static void borrar_estado(lv_event_t *e)
{
    sensor_st *s = (sensor_st *)lv_event_get_user_data(e);
    if (s) psram_free(s);
}

lv_obj_t *app_monitor_sensores(lv_obj_t *parent)
{
    sensor_st *s = (sensor_st *)psram_malloc(sizeof(*s));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    s->mv = 2430;
    static const int BASE[10] = { 40,35,38,28,30,22,26,20,24,18 };
    for (int i = 0; i < 10; i++) {
        s->pts[i].x = (lv_coord_t)(i * 31);
        s->pts[i].y = BASE[i];
    }
    static const int INI[8] = { 1,0,1,0,1,0,1,0 };
    for (int i = 0; i < 8; i++) s->gpio[i] = INI[i];

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(BG_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(BG_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);

    /* .bar */
    lv_obj_t *bar = caja(v, 0, 0, 320, 34, BG_TOP);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x202B3AUL), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 9, "Sensores y GPIO", TEXTO, &lv_font_montserrat_14, 0);
    lbl(bar, 190, 12, "ESP32-P4 - Live", MUTED, &lv_font_unscii_8, 0);

    /* .tabs */
    static const char *tt[3] = { "Sensores", "GPIO", "I2C/SPI" };
    for (int i = 0; i < 3; i++)
    {
        lv_obj_t *b = caja(v, 10 + i * 101, 42, 98, 30,
                           i == 0 ? ACTIVE : 0x141F30UL);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b,
            lv_color_hex(i == 0 ? ACTIVE_BD : CARD_BD), 0);
        lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(b, (void *)(intptr_t)i);
        lv_obj_add_event_cb(b, tab_event, LV_EVENT_CLICKED, s);
        s->tab_l[i] = lbl(b, 0, 8, tt[i],
                          i == 0 ? VERDE_L : MUTED, &lv_font_unscii_8, 98);
    }

    /* ---------- panel Sensores ---------- */
    s->panel[0] = caja(v, 0, 78, 320, 270, 0x000000UL);
    lv_obj_set_style_bg_opa(s->panel[0], LV_OPA_TRANSP, 0);

    lv_obj_t *c1 = caja(s->panel[0], 10, 0, 146, 64, CARD);
    lv_obj_set_style_radius(c1, 12, 0);
    lbl(c1, 8, 7, "Temperatura chip", MUTED, &lv_font_unscii_8, 0);
    s->temp_l = lbl(c1, 8, 26, "41.2", TEXTO, &lv_font_montserrat_18, 0);
    lbl(c1, 76, 36, "C", MUTED, &lv_font_unscii_8, 0);

    lv_obj_t *c2 = caja(s->panel[0], 164, 0, 146, 64, CARD);
    lv_obj_set_style_radius(c2, 12, 0);
    lbl(c2, 8, 7, "Tactil", MUTED, &lv_font_unscii_8, 0);
    lbl(c2, 8, 26, "OK", VERDE_L, &lv_font_montserrat_18, 0);
    lbl(c2, 62, 39, "5 puntos", MUTED, &lv_font_unscii_8, 0);

    lv_obj_t *c3 = caja(s->panel[0], 10, 72, 300, 114, CARD);
    lv_obj_set_style_radius(c3, 12, 0);
    lbl(c3, 8, 6, "Entrada analogica (ADC1-0)", MUTED,
        &lv_font_unscii_8, 0);
    s->vol_l = lbl(c3, 8, 24, "2.43 V - 3012 raw", TEXTO,
                   &lv_font_montserrat_14, 0);
    lv_obj_t *g = caja(c3, 10, 46, 280, 60, GRAFICA);
    s->linea = lv_line_create(g);
    lv_obj_set_size(s->linea, 280, 60);
    lv_obj_set_style_line_color(s->linea, lv_color_hex(AZUL), 0);
    lv_obj_set_style_line_width(s->linea, 2, 0);
    lv_line_set_points(s->linea, s->pts, 10);
    lv_obj_clear_flag(s->linea, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s->linea, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s->linea, LV_OBJ_FLAG_EVENT_BUBBLE);

    lv_obj_t *c4 = caja(s->panel[0], 10, 194, 300, 74, CARD);
    lv_obj_set_style_radius(c4, 12, 0);
    lbl(c4, 8, 6, "Estado GPIO", MUTED, &lv_font_unscii_8, 0);
    static const int IO[8] = { 2,4,5,12,13,14,15,16 };
    for (int i = 0; i < 8; i++)
    {
        int x = 8 + (i % 4) * 73;
        int y = 26 + (i / 4) * 24;
        char b[12];
        snprintf(b, sizeof b, "IO%d %c", IO[i], s->gpio[i] ? 'H' : 'L');
        lv_obj_t *p = lbl(c4, x, y, b,
                          s->gpio[i] ? VERDE_L : MUTED,
                          &lv_font_unscii_8, 68);
        lv_obj_set_height(p, 20);
        lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_top(p, 5, 0);
        lv_obj_set_style_radius(p, 6, 0);
        lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(p, (void *)(intptr_t)i);
        lv_obj_add_event_cb(p, pin_event, LV_EVENT_CLICKED, s);
        s->pin[0][i] = p;
    }

    /* ---------- panel GPIO ---------- */
    s->panel[1] = caja(v, 0, 78, 320, 270, 0x000000UL);
    lv_obj_set_style_bg_opa(s->panel[1], LV_OPA_TRANSP, 0);
    lv_obj_t *cg = caja(s->panel[1], 10, 0, 300, 270, CARD);
    lv_obj_set_style_radius(cg, 12, 0);
    lbl(cg, 10, 10, "GPIO - toca un pin para conmutarlo", MUTED,
        &lv_font_unscii_8, 0);
    for (int i = 0; i < 8; i++)
    {
        int x = 10 + (i % 4) * 72;
        int y = 46 + (i / 4) * 90;
        char b[12];
        snprintf(b, sizeof b, "IO%d %c", IO[i], s->gpio[i] ? 'H' : 'L');
        lv_obj_t *p = lbl(cg, x, y, b,
                          s->gpio[i] ? VERDE_L : MUTED,
                          &lv_font_montserrat_14, 68);
        lv_obj_set_height(p, 66);
        lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_top(p, 26, 0);
        lv_obj_set_style_radius(p, 10, 0);
        lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(p, (void *)(intptr_t)i);
        lv_obj_add_event_cb(p, pin_event, LV_EVENT_CLICKED, s);
        s->pin[1][i] = p;
    }
    lbl(cg, 10, 232, "GPIO 2/4/5/12/13/14/15/16", MUTED,
        &lv_font_unscii_8, 280);
    lv_obj_add_flag(s->panel[1], LV_OBJ_FLAG_HIDDEN);

    /* ---------- panel I2C/SPI ---------- */
    s->panel[2] = caja(v, 0, 78, 320, 270, 0x000000UL);
    lv_obj_set_style_bg_opa(s->panel[2], LV_OPA_TRANSP, 0);
    lv_obj_t *ci = caja(s->panel[2], 10, 0, 300, 270, CARD);
    lv_obj_set_style_radius(ci, 12, 0);
    static const char *dirs[6][2] = {
        { "0x38", "FT6336U - touch" },
        { "0x34", "AXP2101 - power" },
        { "0x18", "ES8311 - audio" },
        { "SPI0", "ST7796 - LCD 320x480" },
        { "SPI1", "SD card - FAT32" },
        { "I2S0", "ES8311 - PCM 48 kHz" }
    };
    for (int i = 0; i < 6; i++)
    {
        int y = 12 + i * 42;
        lbl(ci, 12, y, dirs[i][0], VERDE_L, &lv_font_unscii_8, 54);
        lbl(ci, 76, y, dirs[i][1], TEXTO, &lv_font_unscii_8, 0);
        if (i < 5) caja(ci, 12, y + 32, 276, 1, CARD_BD);
    }
    lv_obj_add_flag(s->panel[2], LV_OBJ_FLAG_HIDDEN);

    /* .list: perifericos detectados */
    lbl(v, 10, 354, "Perifericos detectados", MUTED,
        &lv_font_unscii_8, 0);
    static const char *per[5][3] = {
        { "LCD ST7796 320x480", "OK", "SPI" },
        { "Touch Controller", "OK", "I2C" },
        { "Wi-Fi 6", "OK", "-48dBm" },
        { "Tarjeta SD", "-", "No ins." },
        { "Audio Codec", "OK", "I2S" }
    };
    for (int i = 0; i < 5; i++)
    {
        int y = 374 + i * 21;
        lbl(v, 10, y, per[i][0], TEXTO, &lv_font_unscii_8, 0);
        lbl(v, 208, y, per[i][1],
            per[i][1][0] == 'O' ? VERDE_L : AMARILLO,
            &lv_font_unscii_8, 32);
        lbl(v, 254, y, per[i][2], MUTED, &lv_font_unscii_8, 56);
        if (i < 4) caja(v, 10, y + 19, 300, 1, CARD_BD);
    }

    for (int i = 0; i < 8; i++) pintar_pin(s, i);
    s->tm = lv_timer_create(tick, 1000, s);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s->tm);
    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, s);
    return v;
}
