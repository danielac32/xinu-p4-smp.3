/* app_seguridad.c — panel de 6 sensores PIR recibidos por UDP 4211.
 *
 * Muestra el mismo estado que el sketch Arduino MAESTRO_SEGURIDAD:
 * conexion, RSSI, ARM/CAL y una fila por zona con MOVIMIENTO/reposo,
 * contador y cuenta regresiva de 3 minutos.  El servidor UDP corre en su
 * propia hebra (seguridad/seguridadServer.c); aqui solo se lee un snapshot.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <timer.h>
#include "lvgl/lvgl.h"
#include "seguridad.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define COL_FONDO   0x0B1220UL
#define COL_TEXTO   0xE5E7EBUL
#define COL_MUTED   0x94A3B8UL
#define COL_OK      0x22C55EUL
#define COL_OFF     0xEF4444UL
#define COL_MOV     0xF97316UL
#define COL_REPOSO  0x3B82F6UL
#define COL_CARD    0x16213AUL

typedef struct
{
    lv_obj_t *v;
    lv_obj_t *conn;
    lv_obj_t *rssi;
    lv_obj_t *modo;
    lv_obj_t *zona[SEG_NUM_PIR];
    lv_obj_t *estado[SEG_NUM_PIR];
    lv_obj_t *cnt[SEG_NUM_PIR];
    lv_obj_t *alarma[SEG_NUM_PIR];
    lv_timer_t *tm;
} seg_ui_t;

static lv_obj_t *lbl(lv_obj_t *parent, int x, int y, const char *txt,
                     uint32_t color, const lv_font_t *font)
{
    lv_obj_t *o = lv_label_create(parent);
    lv_label_set_text(o, txt);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_text_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(o, font, 0);
    return o;
}

static void card(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(COL_CARD), 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, 8, 0);
}

static const char *nombre_pir(int i)
{
    static const char *n[] = { "PIR 1", "PIR 2", "PIR 3", "PIR 4", "PIR 5", "PIR 6" };
    return (i >= 0 && i < SEG_NUM_PIR) ? n[i] : "PIR ?";
}

static int dbg_conn = -1;
static uint32_t dbg_tick;

static void tick(lv_timer_t *tm)
{
    seg_ui_t *s = (seg_ui_t *)tm->user_data;
    struct seguridad_estado e;
    char b[48];
    int i;

    if (s == NULL)
        return;
    seguridadSnapshot(&e);

    if ((uint32_t)(millis() - dbg_tick) >= 2000UL || dbg_tick == 0)
    {
        dbg_tick = millis();
        printf("[seg app] conn=%d rx=%lums srv=%d z2=%d c2=%lu\r\n",
               (int)e.ipConocida,
               e.ultimoRxMs ? (millis() - e.ultimoRxMs) : 0UL,
               (int)seguridadActivo(), (int)e.zona[1], e.contador[1]);
    }
    lv_label_set_text(s->conn, e.ipConocida ? "CONEXION OK" : "SIN CONEXION");
    lv_obj_set_style_text_color(s->conn,
        lv_color_hex(e.ipConocida ? COL_OK : COL_OFF), 0);

    if (e.ipConocida)
        snprintf(b, sizeof(b), "%u.%u.%u.%u", e.ip[0], e.ip[1], e.ip[2], e.ip[3]);
    else
        snprintf(b, sizeof(b), "buscando pir1...");
    lv_label_set_text(s->rssi, b);

    {
        ulong age = (e.ultimoRxMs == 0) ? 0UL :
                    (millis() - e.ultimoRxMs) / 1000UL;
        snprintf(b, sizeof(b), "RSSI %ld ARM %s CAL %s RX %lus %s",
                 e.rssi, e.armado ? "SI" : "NO",
                 e.calibrando ? "SI" : "NO", age,
                 seguridadActivo() ? "SRV" : "SRV?");
    }
    lv_label_set_text(s->modo, b);

    for (i = 0; i < SEG_NUM_PIR; i++)
    {
        lv_label_set_text(s->zona[i], nombre_pir(i));
        lv_label_set_text(s->estado[i], e.zona[i] ? "MOVIMIENTO" : "reposo");
        lv_obj_set_style_text_color(s->estado[i],
            lv_color_hex(e.zona[i] ? COL_MOV : COL_REPOSO), 0);

        snprintf(b, sizeof(b), "cnt=%lu", e.contador[i]);
        lv_label_set_text(s->cnt[i], b);

        if (e.alarmCnt[i] > 0)
            snprintf(b, sizeof(b), "%lu:%02lu", e.alarmSeg[i] / 60,
                     e.alarmSeg[i] % 60);
        else
            snprintf(b, sizeof(b), "-");
        lv_label_set_text(s->alarma[i], b);
    }
}

/* Al cerrar la app LVGL borra la vista: hay que parar el timer antes de que
 * vuelva a tocar etiquetas ya destruidas y liberar el estado de PSRAM. */
static void borrar(lv_event_t *e)
{
    seg_ui_t *s = (seg_ui_t *)lv_event_get_user_data(e);

    if (s == NULL)
        return;
    if (s->tm != NULL)
        lv_timer_del(s->tm);
    psram_free(s);
}

lv_obj_t *app_seguridad(lv_obj_t *parent)
{
    seg_ui_t *s;
    int i, y;

    s = (seg_ui_t *)psram_calloc(1, sizeof(seg_ui_t));
    if (s == NULL)
        return NULL;

    s->v = lv_obj_create(parent);
    lv_obj_set_size(s->v, 320, 416);
    lv_obj_set_style_bg_color(s->v, lv_color_hex(COL_FONDO), 0);
    lv_obj_set_style_pad_all(s->v, 0, 0);
    lv_obj_clear_flag(s->v, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s->v, LV_OBJ_FLAG_EVENT_BUBBLE);

    s->conn = lbl(s->v, 12, 8, "SIN CONEXION", COL_OFF, &lv_font_montserrat_14);
    s->rssi = lbl(s->v, 12, 28, "buscando pir1...", COL_MUTED, &lv_font_unscii_8);
    s->modo = lbl(s->v, 12, 44, "RSSI 0  ARM NO  CAL SI", COL_MUTED,
                  &lv_font_unscii_8);

    lbl(s->v, 12, 66, "SENSOR", COL_MUTED, &lv_font_unscii_8);
    lbl(s->v, 100, 66, "ESTADO", COL_MUTED, &lv_font_unscii_8);
    lbl(s->v, 232, 66, "CNT", COL_MUTED, &lv_font_unscii_8);

    y = 84;
    for (i = 0; i < SEG_NUM_PIR; i++)
    {
        card(s->v, 8, y, 304, 48);
        s->zona[i]   = lbl(s->v, 16, y + 8,  nombre_pir(i), COL_TEXTO,
                           &lv_font_montserrat_14);
        s->estado[i] = lbl(s->v, 100, y + 8, "reposo", COL_REPOSO,
                           &lv_font_montserrat_14);
        s->cnt[i]    = lbl(s->v, 232, y + 6, "cnt=0", COL_TEXTO,
                           &lv_font_unscii_8);
        s->alarma[i] = lbl(s->v, 232, y + 24, "-", COL_MUTED,
                           &lv_font_unscii_8);
        y += 52;
    }

    lv_obj_add_event_cb(s->v, borrar, LV_EVENT_DELETE, s);
    s->tm = lv_timer_create(tick, 500, s);
    tick(s->tm);
    return s->v;
}
