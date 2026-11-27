/* =====================================================================
 * app_radio-internet.c — vista fiel a radio-internet.html (320x480).
 * Degradado morado, caratula 110x110 con icono de radio, chip EN VIVO,
 * ecualizador de 5 barras, controles y lista de 4 estaciones.
 * Botones prev/next y toque en una estacion cambian de emisora;
 * PLAY pausa/reanuda el ecualizador.  Timer con borrado al salir.
 * ===================================================================== */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP      0x1B1430UL
#define C_MID      0x121B2FUL
#define C_BOT      0x0B1220UL
#define C_BAR_BD   0x2A3344UL
#define C_TEXTO    0xEAF2FFUL
#define C_MUTED    0x9FB3D1UL
#define C_CYAN     0x22D3EEUL
#define C_ROJO     0xFDA4AFUL
#define C_ROJO_BG  0x3A2330UL
#define C_FAV      0xFBCFE8UL
#define C_ROW      0x1C2638UL
#define C_ROW_BD   0x283347UL
#define C_ACT_BD   0x2B7180UL
#define C_ACT_BG   0x16343EUL

typedef struct {
    lv_timer_t *tm;
    lv_obj_t *art;
    lv_obj_t *name;
    lv_obj_t *desc;
    lv_obj_t *play;
    lv_obj_t *fav;
    lv_obj_t *eq[5];
    lv_obj_t *rows[4];
    lv_obj_t *tags[4];
    void *art_buf;
    int actual;
    int tick;
    int playing;
    int favorite;
} radio_state;

static radio_state *R;

static const char *NOMBRES[4] = {
    "Chillhop Radio", "Jazz Lounge", "Piano Focus", "Noticias Global"
};
static const char *GENROS[4] = {
    "Lofi / Chill", "Jazz / Smooth", "Instrumental", "Noticias en vivo"
};
static const char *OYENTES[4] = {
    "2431", "1180", "864", "5421"
};
static const char *TAGS[4] = {
    "Reproduciendo", "96 kbps", "128 kbps", "64 kbps"
};
static const uint32_t ARTE[4][2] = {
    {0x06B6D4UL, 0x8B5CF6UL},
    {0x0EA5E9UL, 0x6366F1UL},
    {0xA78BFAUL, 0x4338CAUL},
    {0xF43F5EUL, 0x7C3AEDUL}
};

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

static uint32_t mezcla(uint32_t a, uint32_t b, int t)
{
    int ar=(a>>16)&255, ag=(a>>8)&255, ab=a&255;
    int br=(b>>16)&255, bg=(b>>8)&255, bb=b&255;
    int r=ar+((br-ar)*t)/255, g=ag+((bg-ag)*t)/255, bl=ab+((bb-ab)*t)/255;
    return ((uint32_t)r<<16) | ((uint32_t)g<<8) | (uint32_t)bl;
}

/* caratula: degradado por franjas + radio dibujada en blanco */
static void pintar_arte(void)
{
    lv_draw_rect_dsc_t rd;
    lv_point_t p[3];
    int y;
    if (!R || !R->art) return;
    lv_draw_rect_dsc_init(&rd);
    rd.radius = 0;
    rd.border_width = 0;
    rd.bg_opa = LV_OPA_COVER;
    for (y = 0; y < 110; y++) {
        rd.bg_color = lv_color_hex(mezcla(ARTE[R->actual][0],
                                          ARTE[R->actual][1], (y * 255) / 109));
        lv_canvas_draw_rect(R->art, 0, y, 110, 1, &rd);
    }
    rd.bg_color = lv_color_hex(0xFFFFFF);
    lv_canvas_draw_rect(R->art, 24, 40, 62, 38, &rd);       /* cuerpo */
    p[0].x = 74; p[0].y = 40; p[1].x = 86; p[1].y = 18; p[2].x = 89; p[2].y = 22;
    lv_canvas_draw_polygon(R->art, p, 3, &rd);              /* antena */
    rd.bg_color = lv_color_hex(ARTE[R->actual][1]);
    lv_canvas_draw_rect(R->art, 31, 47, 31, 24, &rd);       /* altavoz */
    rd.bg_color = lv_color_hex(0xFFFFFF);
    lv_canvas_draw_rect(R->art, 68, 48, 12, 6, &rd);        /* dial */
    lv_canvas_draw_rect(R->art, 68, 60, 12, 3, &rd);
}

static void seleccionar(int n)
{
    char b[64];
    if (!R) return;
    if (n < 0) n = 3;
    if (n > 3) n = 0;
    R->actual = n;
    pintar_arte();
    lv_label_set_text(R->name, NOMBRES[n]);
    snprintf(b, sizeof b, "Beats relajantes - %s oyentes", OYENTES[n]);
    lv_label_set_text(R->desc, b);
    for (int i = 0; i < 4; i++) {
        if (i == n) {
            lv_obj_set_style_bg_color(R->rows[i], lv_color_hex(C_ACT_BG), 0);
            lv_obj_set_style_border_color(R->rows[i], lv_color_hex(C_ACT_BD), 0);
            lv_label_set_text(R->tags[i], "Reproduciendo");
            lv_obj_set_style_text_color(R->tags[i], lv_color_hex(C_CYAN), 0);
        } else {
            lv_obj_set_style_bg_color(R->rows[i], lv_color_hex(C_ROW), 0);
            lv_obj_set_style_border_color(R->rows[i], lv_color_hex(C_ROW_BD), 0);
            lv_label_set_text(R->tags[i], TAGS[i]);
            lv_obj_set_style_text_color(R->tags[i], lv_color_hex(C_MUTED), 0);
        }
    }
}

static void tick(lv_timer_t *t)
{
    static const int base[5] = {8, 16, 10, 18, 12};
    (void)t;
    if (!R) return;
    R->tick++;
    for (int i = 0; i < 5; i++) {
        int h = base[i];
        if (R->playing) h += ((R->tick + i * 2) % 5) - 2;
        if (h < 4) h = 4;
        if (h > 18) h = 18;
        lv_obj_set_height(R->eq[i], h);
        lv_obj_set_y(R->eq[i], 220 + (18 - h));
    }
}

static void cb_prev(lv_event_t *e)
{
    (void)e;
    if (R) seleccionar(R->actual - 1);
}
static void cb_next(lv_event_t *e)
{
    (void)e;
    if (R) seleccionar(R->actual + 1);
}
static void cb_play(lv_event_t *e)
{
    (void)e;
    if (!R) return;
    R->playing = !R->playing;
    lv_label_set_text(R->play, R->playing ? "||" : ">");
    lv_obj_set_style_text_color(R->play,
        lv_color_hex(R->playing ? 0xFFFFFF : C_CYAN), 0);
}
static void cb_fav(lv_event_t *e)
{
    (void)e;
    if (!R) return;
    R->favorite = !R->favorite;
    lv_obj_set_style_bg_color(R->fav,
        lv_color_hex(R->favorite ? C_ROJO_BG : 0x222E40), 0);
    lv_obj_set_style_text_color(R->fav,
        lv_color_hex(R->favorite ? C_ROJO : C_FAV), 0);
}
static void cb_station(lv_event_t *e)
{
    int n = (int)(intptr_t)lv_event_get_user_data(e);
    seleccionar(n);
}
static void borrar(lv_event_t *e)
{
    radio_state *s = (radio_state *)lv_event_get_user_data(e);
    if (!s) return;
    if (s->tm) lv_timer_del(s->tm);
    if (s->art_buf) psram_free(s->art_buf);
    if (R == s) R = NULL;
    psram_free(s);
}

static lv_obj_t *circulo(lv_obj_t *p, int x, int y, int size,
                         uint32_t bg, const char *t, int fs,
                         lv_event_cb_t cb)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, size, size);
    clean(b);
    lv_obj_set_style_radius(b, 999, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_t *l = lbl(b, 0, 0, t, C_TEXTO,
                      fs == 18 ? &lv_font_montserrat_18 : &lv_font_unscii_8);
    lv_obj_center(l);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    return b;
}

lv_obj_t *app_radio_internet(lv_obj_t *parent)
{
    radio_state *s = (radio_state *)psram_malloc(sizeof(radio_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    s->playing = 1;
    R = s;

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
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_MID), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_70, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 9, "Radio Internet", C_TEXTO, &lv_font_montserrat_14);
    lbl(bar, 205, 11, "Streaming - 128 kbps", C_MUTED, &lv_font_unscii_8);

    /* .now: caratula */
    lv_obj_t *marco = lv_obj_create(v);
    lv_obj_set_pos(marco, 105, 44);
    lv_obj_set_size(marco, 110, 110);
    clean(marco);
    lv_obj_set_style_radius(marco, 22, 0);
    lv_obj_set_style_bg_color(marco, lv_color_hex(0x06B6D4), 0);
    lv_obj_set_style_bg_opa(marco, LV_OPA_COVER, 0);
    s->art_buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(110, 110));
    if (s->art_buf) {
        s->art = lv_canvas_create(marco);
        lv_canvas_set_buffer(s->art, s->art_buf, 110, 110, LV_IMG_CF_TRUE_COLOR);
        lv_obj_set_pos(s->art, 0, 0);
        clean(s->art);
    }

    lv_obj_t *live = lv_obj_create(v);
    lv_obj_set_pos(live, 126, 160);
    lv_obj_set_size(live, 68, 16);
    clean(live);
    lv_obj_set_style_bg_color(live, lv_color_hex(C_ROJO_BG), 0);
    lv_obj_set_style_radius(live, 999, 0);
    lv_obj_t *lt = lbl(live, 0, 3, "EN VIVO", C_ROJO, &lv_font_unscii_8);
    lv_obj_set_width(lt, 68);
    lv_obj_set_style_text_align(lt, LV_TEXT_ALIGN_CENTER, 0);

    s->name = lbl(v, 0, 179, "Chillhop Radio",
                  C_TEXTO, &lv_font_montserrat_18);
    lv_obj_set_width(s->name, 320);
    lv_obj_set_style_text_align(s->name, LV_TEXT_ALIGN_CENTER, 0);
    s->desc = lbl(v, 0, 201, "Beats relajantes - 2431 oyentes",
                  C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(s->desc, 320);
    lv_obj_set_style_text_align(s->desc, LV_TEXT_ALIGN_CENTER, 0);

    /* .eq */
    for (int i = 0; i < 5; i++) {
        static const int alt[5] = {8,16,10,18,12};
        s->eq[i] = lv_obj_create(v);
        lv_obj_set_pos(s->eq[i], 144 + i * 7, 220 + (18 - alt[i]));
        lv_obj_set_size(s->eq[i], 4, alt[i]);
        clean(s->eq[i]);
        lv_obj_set_style_bg_color(s->eq[i], lv_color_hex(C_CYAN), 0);
        lv_obj_set_style_radius(s->eq[i], 3, 0);
    }

    /* .controls */
    s->fav = circulo(v, 22, 246, 36, 0x222E40, "FAV", 8, cb_fav);
    circulo(v, 82, 246, 36, 0x222E40, "<<", 8, cb_prev);
    s->play = circulo(v, 136, 240, 48, 0x6D5AE0, "||", 18, cb_play);
    lv_obj_set_style_bg_grad_color(s->play, lv_color_hex(C_CYAN), 0);
    lv_obj_set_style_bg_grad_dir(s->play, LV_GRAD_DIR_HOR, 0);
    circulo(v, 202, 246, 36, 0x222E40, ">>", 8, cb_next);
    circulo(v, 262, 246, 36, 0x222E40, "OUT", 8, NULL);

    /* .list */
    lv_obj_t *list = lv_obj_create(v);
    lv_obj_set_pos(list, 0, 284);
    lv_obj_set_size(list, 320, 196);
    clean(list);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 1, 0);
    lv_obj_set_style_border_color(list, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(list, LV_BORDER_SIDE_TOP, 0);
    lbl(list, 12, 6, "Estaciones populares", C_MUTED, &lv_font_unscii_8);
    lv_obj_t *tf = lbl(list, 210, 6, "Favoritos", C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(tf, 98);
    lv_obj_set_style_text_align(tf, LV_TEXT_ALIGN_RIGHT, 0);

    static const uint32_t ICO[4] = {0x22D3EEUL, 0xF59E0BUL,
                                    0xA78BFAUL, 0x4ADE80UL};
    static const char *SIM[4] = {"~", "J", "P", "G"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *row = lv_btn_create(list);
        lv_obj_set_pos(row, 10, 22 + i * 46);
        lv_obj_set_size(row, 300, 42);
        clean(row);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(C_ROW), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(C_ROW_BD), 0);
        lv_obj_t *ic = lv_obj_create(row);
        lv_obj_set_pos(ic, 8, 4);
        lv_obj_set_size(ic, 34, 34);
        clean(ic);
        lv_obj_set_style_radius(ic, 10, 0);
        lv_obj_set_style_bg_color(ic, lv_color_hex(ICO[i]), 0);
        lv_obj_set_style_bg_opa(ic, LV_OPA_50, 0);
        lv_obj_t *is = lbl(ic, 0, 9, SIM[i], C_TEXTO, &lv_font_montserrat_14);
        lv_obj_set_width(is, 34);
        lv_obj_set_style_text_align(is, LV_TEXT_ALIGN_CENTER, 0);
        lbl(row, 50, 4, NOMBRES[i], C_TEXTO, &lv_font_montserrat_14);
        lbl(row, 50, 23, GENROS[i], C_MUTED, &lv_font_unscii_8);
        s->tags[i] = lbl(row, 200, 15, TAGS[i], C_MUTED, &lv_font_unscii_8);
        lv_obj_set_width(s->tags[i], 92);
        lv_obj_set_style_text_align(s->tags[i], LV_TEXT_ALIGN_RIGHT, 0);
        s->rows[i] = row;
        lv_obj_add_event_cb(row, cb_station, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    seleccionar(0);
    s->tm = lv_timer_create(tick, 200, NULL);
    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);
    return v;
}
