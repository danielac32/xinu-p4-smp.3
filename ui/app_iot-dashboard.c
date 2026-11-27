/* =====================================================================
 * app_iot-dashboard.c — vista fiel a iot-dashboard.html (320x480).
 * Barra "Panel IoT", pills MQTT, dos tarjetas, tarjeta ancha de luz con
 * interruptor y barra de brillo, y lista de cuatro dispositivos.
 * Los interruptores cambian brillo/consumo/estado; un temporizador hace
 * variar la temperatura y el consumo leidos del "broker" simulado.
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
#define AZUL     0x4DA3FFUL
#define VERDE    0x34D399UL
#define VERDE_L  0x6EE7B7UL
#define CARD     0x141F30UL
#define CARD_BD  0x202C3EUL
#define ICO_BG   0x1D3A57UL
#define AMARILLO 0xFACC15UL
#define NARANJA  0xFB923CUL
#define OFF_BG   0x35404FUL

typedef struct {
    lv_timer_t *tm;
    int luz, sens, ench, led;
    int brillo, temp, watts, tick;
    lv_obj_t *temp_l, *cons_l, *sub_luz, *barra;
    lv_obj_t *bg[4], *knob[4], *sub[3];
} iot_st;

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

static void pintar_toggle(iot_st *s, int i)
{
    int on = (i == 0) ? s->luz : (i == 1) ? s->sens :
             (i == 2) ? s->ench : s->led;
    lv_obj_set_style_bg_color(s->bg[i],
        lv_color_hex(on ? VERDE : OFF_BG), 0);
    lv_obj_set_x(s->knob[i], on ? 16 : 2);
}

static void toggle_event(lv_event_t *e)
{
    iot_st *s = (iot_st *)lv_event_get_user_data(e);
    if (!s) return;
    int i = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    char b[40];
    if (i == 0) {
        s->luz = !s->luz;
        s->brillo = s->luz ? 70 : 0;
        snprintf(b, sizeof b, "Sala - Brillo %d%%", s->brillo);
        lv_label_set_text(s->sub_luz, b);
        lv_obj_set_width(s->barra, 280 * s->brillo / 100);
        s->watts += s->luz ? 45 : -45;
    } else if (i == 1) {
        s->sens = !s->sens;
        snprintf(b, sizeof b, "ESP32 - %s - hace 5s",
                 s->sens ? "Online" : "Offline");
        lv_label_set_text(s->sub[0], b);
    } else if (i == 2) {
        s->ench = !s->ench;
        snprintf(b, sizeof b, "Consumo %dW - %s", s->ench ? 45 : 0,
                 s->ench ? "Online" : "Offline");
        lv_label_set_text(s->sub[1], b);
        s->watts += s->ench ? 45 : -45;
    } else {
        s->led = !s->led;
        lv_label_set_text(s->sub[2], s->led ? "RGB - Dormitorio" :
                                             "RGB - Apagada");
        s->watts += s->led ? 12 : -12;
    }
    for (int k = 0; k < 4; k++) pintar_toggle(s, k);
    snprintf(b, sizeof b, "%dW", s->watts);
    lv_label_set_text(s->cons_l, b);
}

static void tick(lv_timer_t *t)
{
    iot_st *s = (iot_st *)t->user_data;
    if (!s) return;
    s->tick++;
    s->temp += ((s->tick % 7) < 4) ? 1 : -1;
    if (s->temp < 228) s->temp = 228;
    if (s->temp > 242) s->temp = 242;
    char b[20];
    snprintf(b, sizeof b, "%d.%d", s->temp / 10, s->temp % 10);
    lv_label_set_text(s->temp_l, b);
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

static void borrar_estado(lv_event_t *e)
{
    iot_st *s = (iot_st *)lv_event_get_user_data(e);
    if (s) psram_free(s);
}

lv_obj_t *app_iot_dashboard(lv_obj_t *parent)
{
    iot_st *s = (iot_st *)psram_malloc(sizeof(*s));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    s->luz = 1; s->sens = 1; s->ench = 1; s->led = 0;
    s->brillo = 70; s->temp = 234; s->watts = 128;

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
    lbl(bar, 10, 9, "Panel IoT", TEXTO, &lv_font_montserrat_14, 0);
    lbl(bar, 216, 12, "MQTT / Home", MUTED, &lv_font_unscii_8, 0);

    /* .status */
    lv_obj_t *pill = caja(v, 10, 42, 104, 20, 0x1B3B33UL);
    lv_obj_set_style_radius(pill, 999, 0);
    lbl(pill, 0, 5, "MQTT Conectado", VERDE_L, &lv_font_unscii_8, 104);
    pill = caja(v, 120, 42, 142, 20, 0x182234UL);
    lv_obj_set_style_radius(pill, 999, 0);
    lbl(pill, 0, 5, "Broker: 192.168.1.10", MUTED, &lv_font_unscii_8, 142);
    pill = caja(v, 268, 42, 52, 20, 0x182234UL);
    lv_obj_set_style_radius(pill, 999, 0);
    lbl(pill, 0, 5, "6 disp.", MUTED, &lv_font_unscii_8, 52);

    /* .grid: 2 columnas */
    lv_obj_t *c1 = caja(v, 10, 72, 146, 76, CARD);
    lv_obj_set_style_radius(c1, 14, 0);
    lv_obj_set_style_border_width(c1, 1, 0);
    lv_obj_set_style_border_color(c1, lv_color_hex(CARD_BD), 0);
    lbl(c1, 10, 8, "Temperatura", MUTED, &lv_font_unscii_8, 0);
    s->temp_l = lbl(c1, 10, 24, "23.4", TEXTO, &lv_font_montserrat_26, 0);
    lv_obj_t *grado = caja(c1, 76, 30, 5, 5, TEXTO);
    lv_obj_set_style_radius(grado, 999, 0);
    lv_obj_clear_flag(grado, LV_OBJ_FLAG_CLICKABLE);
    lbl(c1, 10, 58, "Sala - Humedad 48%", MUTED, &lv_font_unscii_8, 0);

    lv_obj_t *c2 = caja(v, 164, 72, 146, 76, CARD);
    lv_obj_set_style_radius(c2, 14, 0);
    lv_obj_set_style_border_width(c2, 1, 0);
    lv_obj_set_style_border_color(c2, lv_color_hex(CARD_BD), 0);
    lbl(c2, 10, 8, "Consumo", MUTED, &lv_font_unscii_8, 0);
    s->cons_l = lbl(c2, 10, 24, "128W", TEXTO, &lv_font_montserrat_26, 0);
    lbl(c2, 10, 58, "Hoy 1.8 kWh", MUTED, &lv_font_unscii_8, 0);

    /* tarjeta ancha de la luz principal */
    lv_obj_t *c3 = caja(v, 10, 156, 300, 76, CARD);
    lv_obj_set_style_radius(c3, 14, 0);
    lv_obj_set_style_border_width(c3, 1, 0);
    lv_obj_set_style_border_color(c3, lv_color_hex(CARD_BD), 0);
    lbl(c3, 10, 10, "Luz principal", MUTED, &lv_font_unscii_8, 0);
    s->sub_luz = lbl(c3, 10, 30, "Sala - Brillo 70%", MUTED,
                     &lv_font_unscii_8, 0);
    s->bg[0] = caja(c3, 256, 14, 34, 20, VERDE);
    lv_obj_set_style_radius(s->bg[0], 999, 0);
    lv_obj_add_flag(s->bg[0], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(s->bg[0], (void *)(intptr_t)0);
    lv_obj_add_event_cb(s->bg[0], toggle_event, LV_EVENT_CLICKED, s);
    s->knob[0] = caja(s->bg[0], 16, 2, 16, 16, TEXTO);
    lv_obj_set_style_radius(s->knob[0], 999, 0);
    lv_obj_clear_flag(s->knob[0], LV_OBJ_FLAG_CLICKABLE);
    caja(c3, 10, 56, 280, 6, 0x202B3AUL);
    s->barra = caja(c3, 10, 56, 196, 6, AMARILLO);
    lv_obj_clear_flag(s->barra, LV_OBJ_FLAG_CLICKABLE);

    /* .devices */
    lbl(v, 10, 242, "Dispositivos", MUTED, &lv_font_unscii_8, 0);
    static const char *nom[4] = {
        "Sensor clima", "Enchufe inteligente", "Tira LED", "Sensor puerta"
    };
    static const char *ico[4] = { "T", "P", "L", "D" };
    static const char *sub0[4] = {
        "ESP32 - Online - hace 5s", "Consumo 45W - Online",
        "RGB - Dormitorio", "Cerrada - Bateria 92%"
    };
    for (int i = 0; i < 4; i++)
    {
        int y = 260 + i * 54;
        lv_obj_t *d = caja(v, 10, y, 300, 48, 0x121C2BUL);
        lv_obj_set_style_radius(d, 12, 0);
        lv_obj_set_style_border_width(d, 1, 0);
        lv_obj_set_style_border_color(d, lv_color_hex(0x1F2B3DUL), 0);
        lv_obj_t *ic = lbl(d, 10, 11, ico[i], AZUL,
                           &lv_font_montserrat_14, 28);
        lv_obj_set_height(ic, 28);
        lv_obj_set_style_bg_opa(ic, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(ic, lv_color_hex(ICO_BG), 0);
        lv_obj_set_style_radius(ic, 8, 0);
        lv_obj_set_style_pad_top(ic, 6, 0);
        lbl(d, 48, 7, nom[i], TEXTO, &lv_font_montserrat_14, 0);
        if (i < 3) {
            s->sub[i] = lbl(d, 48, 26, sub0[i], MUTED,
                            &lv_font_unscii_8, 0);
            s->bg[i+1] = caja(d, 262, 14, 34, 20,
                              i == 2 ? OFF_BG : VERDE);
            lv_obj_set_style_radius(s->bg[i+1], 999, 0);
            lv_obj_add_flag(s->bg[i+1], LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_user_data(s->bg[i+1], (void *)(intptr_t)(i+1));
            lv_obj_add_event_cb(s->bg[i+1], toggle_event, LV_EVENT_CLICKED, s);
            s->knob[i+1] = caja(s->bg[i+1], 2, 2, 16, 16, TEXTO);
            lv_obj_set_style_radius(s->knob[i+1], 999, 0);
            lv_obj_clear_flag(s->knob[i+1], LV_OBJ_FLAG_CLICKABLE);
        } else {
            lbl(d, 48, 26, sub0[3], MUTED, &lv_font_unscii_8, 0);
            lbl(d, 272, 17, "OK", VERDE_L, &lv_font_unscii_8, 28);
        }
    }

    for (int i = 0; i < 4; i++) pintar_toggle(s, i);
    s->tm = lv_timer_create(tick, 1000, s);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s->tm);
    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, s);
    return v;
}
