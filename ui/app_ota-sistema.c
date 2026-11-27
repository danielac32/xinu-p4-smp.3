/* =====================================================================
 * app_ota-sistema.c — vista fiel a ota-sistema.html (320x480).
 * Barra "Sistema / ESP32-P4", hero con icono de subida degradado,
 * dos tarjetas de informacion/particiones y cuatro botones.
 * "Buscar OTA" simula busqueda, descarga e instalacion con lv_timer.
 * El timer se borra al eliminar la pantalla.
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
#define C_CARD     0x1B2638UL
#define C_CARD_BD  0x2A3344UL
#define C_TEXTO    0xEAF2FFUL
#define C_MUTED    0x9FB3D1UL
#define C_AZUL     0x4DA3FFUL
#define C_VIOLETA  0x6366F1UL
#define C_VERDE    0x6EE7B7UL
#define C_VERDE_BG 0x1D3B33UL
#define C_ROJO     0xFDA4AFUL
#define C_ROJO_BG  0x33222BUL

typedef struct {
    lv_timer_t *tm;
    lv_obj_t *badge;
    lv_obj_t *arrow;
    lv_obj_t *fill;
    lv_obj_t *status;
    lv_obj_t *btn_buscar;
    int fase;                  /* 0 reposo, 1 buscando, 2 bajando, */
    int pct;                   /* 3 instalando, 4 respaldo, 5 reinicio */
    int tick;
    void *arrow_buf;
} ota_state;

static ota_state *S;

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

static lv_obj_t *caja(lv_obj_t *p, int x, int y, int w, int h, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    clean(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, 14, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(C_CARD_BD), 0);
    return o;
}

static void fila(lv_obj_t *card, int y, const char *k, const char *val)
{
    lbl(card, 10, y, k, C_MUTED, &lv_font_unscii_8);
    lv_obj_t *v = lbl(card, 118, y, val, C_TEXTO, &lv_font_unscii_8);
    lv_obj_set_width(v, 172);
    lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_t *sep = lv_obj_create(card);
    lv_obj_set_pos(sep, 10, y + 14);
    lv_obj_set_size(sep, 280, 1);
    clean(sep);
    lv_obj_set_style_bg_color(sep, lv_color_hex(C_CARD_BD), 0);
    lv_obj_set_style_bg_opa(sep, LV_OPA_60, 0);
}

/* flecha hacia arriba sobre un canvas transparente dentro del icono */
static void dibujar_flecha(void)
{
    lv_draw_rect_dsc_t rd;
    lv_point_t p[3];
    /* Sin el canvas, lv_canvas_get_img(NULL) devuelve
       &((lv_canvas_t *)0)->dsc, que en esta LVGL cae en 0x3c: leer
       dsc->header.cf desde ahí da el load access fault mcause=5 mtval=0x3c. */
    if (!S || !S->arrow || !S->arrow_buf) return;
    lv_canvas_fill_bg(S->arrow, lv_color_hex(0x00FF00), LV_OPA_COVER);
    lv_draw_rect_dsc_init(&rd);
    rd.bg_color = lv_color_hex(0xFFFFFF);
    rd.bg_opa = LV_OPA_COVER;
    rd.border_width = 0;
    rd.radius = 2;
    lv_canvas_draw_rect(S->arrow, 25, 14, 4, 18, &rd);
    p[0].x = 27; p[0].y = 8;
    p[1].x = 18; p[1].y = 24;
    p[2].x = 36; p[2].y = 24;
    lv_canvas_draw_polygon(S->arrow, p, 3, &rd);
}

/* El buffer del canvas lo reservamos nosotros y LVGL no lo libera al borrar
   el objeto. Se suelta en el DELETE del propio canvas, una vez que LVGL ya
   no va a leerlo: el DELETE de la pantalla llega ANTES de borrar los hijos.
   El user_data es el buffer, no `s`, porque `s` puede estar ya liberado. */
static void borrar_arrow(lv_event_t *e)
{
    void *buf = lv_event_get_user_data(e);
    if (buf) psram_free(buf);
}

/* barrita de progreso: ancho total 280 px */
static void poner_progreso(int pct)
{
    char b[24];
    if (!S || !S->fill || !S->status) return;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    lv_obj_set_width(S->fill, (280 * pct) / 100);
    snprintf(b, sizeof b, "Descarga: %d%%", pct);
    lv_label_set_text(S->status, b);
}

static void estado(const char *txt, uint32_t col)
{
    if (!S || !S->badge) return;
    lv_label_set_text(S->badge, txt);
    lv_obj_set_style_bg_color(S->badge, lv_color_hex(C_VERDE_BG), 0);
    lv_obj_set_style_text_color(S->badge, lv_color_hex(col), 0);
}

static void tick(lv_timer_t *t)
{
    char b[32];
    (void)t;
    if (!S || !S->status || !S->badge || !S->fill || !S->btn_buscar) return;
    S->tick++;
    switch (S->fase) {
    case 1:                     /* buscando servidor */
        if (S->tick >= 8) {
            S->fase = 2; S->tick = 0; S->pct = 0;
            estado("Descargando 0%", C_VERDE);
            poner_progreso(0);
            lv_label_set_text(S->status, "Descargando v1.2.5...");
        }
        break;
    case 2:                     /* descarga de firmware */
        S->pct += 2;
        snprintf(b, sizeof b, "Descargando %d%%", S->pct);
        estado(b, C_VERDE);
        poner_progreso(S->pct);
        if (S->pct >= 100) {
            S->fase = 3; S->tick = 0;
            estado("Listo para instalar", C_VERDE);
            lv_label_set_text(S->status, "Descarga completada");
            lv_label_set_text(S->btn_buscar, "Instalar");
        }
        break;
    case 3:                     /* instalacion */
        if (S->tick >= 15) {
            S->fase = 0;
            estado("Sistema actualizado", C_VERDE);
            lv_label_set_text(S->status, "Instalacion completada");
            lv_label_set_text(S->btn_buscar, "Buscar OTA");
        }
        break;
    case 4:                     /* respaldo */
        if (S->tick >= 20) {
            S->fase = 0;
            lv_label_set_text(S->status, "Respaldo completado");
        }
        break;
    case 5:                     /* reinicio */
        if (S->tick >= 30) {
            S->fase = 0;
            lv_label_set_text(S->status, "Sistema listo");
        }
        break;
    default:
        break;
    }
}

static void cb_buscar(lv_event_t *e)
{
    (void)e;
    if (!S || !S->status) return;
    S->tick = 0;
    if (S->fase == 3) {
        S->fase = 3;
        lv_label_set_text(S->status, "Instalando v1.2.5...");
    } else {
        S->fase = 1;
        S->pct = 0;
        poner_progreso(0);
        lv_label_set_text(S->status, "Buscando actualizacion...");
    }
}

static void cb_respaldar(lv_event_t *e)
{
    (void)e;
    if (!S || !S->status) return;
    S->fase = 4; S->tick = 0;
    lv_label_set_text(S->status, "Respaldando datos...");
}

static void cb_reiniciar(lv_event_t *e)
{
    (void)e;
    if (!S || !S->status) return;
    S->fase = 5; S->tick = 0;
    lv_label_set_text(S->status, "Reiniciando en 3 s...");
}

static void cb_restablecer(lv_event_t *e)
{
    (void)e;
    if (!S || !S->status || !S->btn_buscar) return;
    S->fase = 0; S->tick = 0;
    lv_label_set_text(S->status, "Valores restablecidos");
    poner_progreso(0);
    estado("Sistema actualizado", C_VERDE);
    lv_label_set_text(S->btn_buscar, "Buscar OTA");
}

static void borrar(lv_event_t *e)
{
    ota_state *s = (ota_state *)lv_event_get_user_data(e);
    if (!s) return;
    /* El timer se borra antes de liberar `s` y de soltar el global: tick()
       solo lee S, así que no queda ninguna referencia viva. */
    if (s->tm) {
        lv_timer_del(s->tm);
        s->tm = NULL;
    }
    /* Con canvas vivo, su propio DELETE libera arrow_buf (el DELETE de la
       pantalla se envía antes de borrar los hijos). Solo liberamos aquí
       el buffer si el canvas no llegó a crearse. */
    if (s->arrow_buf && !s->arrow) {
        psram_free(s->arrow_buf);
        s->arrow_buf = NULL;
    }
    if (S == s) S = NULL;
    psram_free(s);
}

static lv_obj_t *boton(lv_obj_t *p, int x, int y, int w,
                       const char *txt, uint32_t bg, uint32_t bd,
                       uint32_t fg, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, 34);
    clean(b);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(bd), 0);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(fg), 0);
    lv_obj_center(l);
    clean(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    return b;
}

lv_obj_t *app_ota_sistema(lv_obj_t *parent)
{
    ota_state *s = (ota_state *)psram_malloc(sizeof(ota_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    S = s;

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
    lbl(bar, 10, 9, "Sistema", C_TEXTO, &lv_font_montserrat_14);
    lbl(bar, 250, 11, "ESP32-P4", C_MUTED, &lv_font_unscii_8);

    /* .hero */
    lv_obj_t *icono = lv_obj_create(v);
    lv_obj_set_pos(icono, 133, 42);
    lv_obj_set_size(icono, 54, 54);
    clean(icono);
    lv_obj_set_style_bg_color(icono, lv_color_hex(C_AZUL), 0);
    lv_obj_set_style_bg_grad_color(icono, lv_color_hex(C_VIOLETA), 0);
    lv_obj_set_style_bg_grad_dir(icono, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_radius(icono, 16, 0);
    s->arrow_buf = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR_CHROMA_KEYED(54, 54));
    if (s->arrow_buf) {
        s->arrow = lv_canvas_create(icono);
        if (s->arrow) {
            lv_canvas_set_buffer(s->arrow, s->arrow_buf, 54, 54,
                                 LV_IMG_CF_TRUE_COLOR_CHROMA_KEYED);
            lv_obj_set_pos(s->arrow, 0, 0);
            clean(s->arrow);
            lv_obj_add_event_cb(s->arrow, borrar_arrow, LV_EVENT_DELETE,
                                s->arrow_buf);
            dibujar_flecha();
        }
    }
    lbl_centro(v, 101, 300, "Actualizacion del sistema",
               C_TEXTO, &lv_font_montserrat_18);
    lbl_centro(v, 122, 300, "Firmware v1.2.4 - UI Dashboard v0.9",
               C_MUTED, &lv_font_unscii_8);
    s->badge = lv_obj_create(v);
    lv_obj_set_pos(s->badge, 100, 135);
    lv_obj_set_size(s->badge, 120, 16);
    clean(s->badge);
    lv_obj_set_style_bg_color(s->badge, lv_color_hex(C_VERDE_BG), 0);
    lv_obj_set_style_radius(s->badge, 999, 0);
    lv_obj_t *bt = lbl(s->badge, 0, 3, "Sistema actualizado",
                       C_VERDE, &lv_font_unscii_8);
    lv_obj_set_width(bt, 120);
    lv_obj_set_style_text_align(bt, LV_TEXT_ALIGN_CENTER, 0);

    /* .content: primera tarjeta */
    lv_obj_t *c1 = caja(v, 10, 158, 300, 138, C_CARD);
    lbl(c1, 10, 8, "Informacion del dispositivo", C_MUTED, &lv_font_unscii_8);
    fila(c1, 24, "Modelo", "ESP32-P4-WIFI6-Touch-LCD-3.5");
    fila(c1, 42, "Chip", "ESP32-P4 - RISC-V");
    fila(c1, 60, "Flash / PSRAM", "16 MB / 32 MB");
    fila(c1, 78, "Pantalla", "ST7796 320x480 IPS");
    fila(c1, 96, "Red", "Wi-Fi 6 - BT 5");
    fila(c1, 114, "Uptime", "2 h 14 min");

    /* segunda tarjeta */
    lv_obj_t *c2 = caja(v, 10, 304, 300, 128, C_CARD);
    lbl(c2, 10, 8, "Almacenamiento y particiones",
        C_MUTED, &lv_font_unscii_8);
    fila(c2, 24, "App (OTA_0)", "v1.2.4 activa");
    fila(c2, 42, "Datos", "3.2 / 8 GB");
    lv_obj_t *meter = lv_obj_create(c2);
    lv_obj_set_pos(meter, 10, 64);
    lv_obj_set_size(meter, 280, 8);
    clean(meter);
    lv_obj_set_style_bg_color(meter, lv_color_hex(0x243144), 0);
    lv_obj_set_style_radius(meter, 999, 0);
    s->fill = lv_obj_create(meter);
    lv_obj_set_pos(s->fill, 0, 0);
    lv_obj_set_size(s->fill, 280, 8);
    clean(s->fill);
    lv_obj_set_style_bg_color(s->fill, lv_color_hex(C_VERDE), 0);
    lv_obj_set_style_bg_grad_color(s->fill, lv_color_hex(0x34D399), 0);
    lv_obj_set_style_bg_grad_dir(s->fill, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_radius(s->fill, 999, 0);
    s->status = lbl(c2, 10, 76, "Descarga: 100%", C_MUTED, &lv_font_unscii_8);
    s->btn_buscar = boton(c2, 10, 88, 136, "Buscar OTA",
                          0x1D3450, 0x335E92, C_TEXTO, cb_buscar);
    boton(c2, 154, 88, 136, "Respaldar",
          0x222E40, 0x334156, C_TEXTO, cb_respaldar);

    /* botones inferiores */
    boton(v, 10, 440, 145, "Reiniciar",
          0x222E40, 0x334156, C_TEXTO, cb_reiniciar);
    boton(v, 165, 440, 145, "Restablecer",
          C_ROJO_BG, 0x5A3541, C_ROJO, cb_restablecer);

    s->tm = lv_timer_create(tick, 100, NULL);
    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);
    return v;
}
