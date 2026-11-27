/* =====================================================================
 * app_settings.c — Ajustes del sistema (vista integrada en el dashboard).
 *
 * Pantalla: brillo (on/off real por LCD_CTRL_BACKLIGHT) y tiempo de espera
 *           (persiste en /screen.txt y aplica LVGL_CTRL_IDLE).
 * Conexiones: Wi-Fi (desconectar/reconectar con la primera red de /wifi.txt),
 *             Bluetooth y modo avion (conservados; BT no integrado).
 * Sonido: volumen decorativo.
 * Sistema: bateria con valor real del PMIC (/dev/power0).
 *
 * Las operaciones de Wi-Fi pueden tardar y se ejecutan en una tarea aparte
 * para no congelar la UI de LVGL.
 * ===================================================================== */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <kernel.h>
#include <conf.h>
#include <device.h>
#include <fat_filelib.h>
#include <fsutil.h>
#include <lcd.h>
#include <lvgl.h>
#include <power.h>
#include <thread.h>
#include <wifinet.h>
#include <esp_hosted_sdio.h>
#include <esp_hosted_ctrl.h>

#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP      0x121B2FUL
#define C_BOT      0x0B1220UL
#define C_BAR_BD   0x2A3344UL
#define C_TEXTO    0xEAF2FFUL
#define C_MUTED    0x9FB3D1UL
#define C_GRUPO    0x1B2638UL
#define C_GRUPO_BD 0x2A3344UL
#define C_SEP      0x263145UL
#define C_VERDE    0x34D399UL
#define C_GRIS     0x3A4557UL
#define C_AZUL     0x4DA3FFUL
#define C_AMAR     0xFACC15UL
#define C_SLIDER_W 70
#define C_SLIDER_X 230           /* 8 (grupo) + 222 (fila) */

#define SCREEN_FILE "/screen.txt"
#define WIFI_FILE   "/wifi.txt"

enum {
    ID_BRI = 0,
    ID_TIMEOUT,
    ID_WIFI,
    ID_BT,
    ID_AIR,
    ID_VOL,
    ID_BAT,
    ID_N
};

typedef struct {
    lv_obj_t *sub[ID_N];
    lv_obj_t *val_timeout;
    lv_obj_t *tog_wifi;
    lv_obj_t *tog_bt;
    lv_obj_t *tog_air;
    lv_obj_t *fill_bri;
    lv_obj_t *fill_vol;

    int bri;          /* 0..100 */
    int vol;          /* 0..100, decorativo */
    int timeout_i;    /* indice en tabla de espera */
    int bt;
    int air;
    int wifi_busy;
} settings_state;

static settings_state S;
static tid_typ wifi_tid = BADTID;

/* Tiempo de espera: minutos; 0 = nunca. */
static const int timeout_min[] = {1, 2, 5, 10, 0};
static const char *timeout_txt[] = {"1 min", "2 min", "5 min", "10 min", "Nunca"};

static void clean(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static lv_obj_t *mk_lbl(lv_obj_t *p, int x, int y, const char *t,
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

static void seccion(lv_obj_t *p, int y, const char *t)
{
    lv_obj_t *s = lv_obj_create(p);
    lv_obj_set_pos(s, 12, y);
    lv_obj_set_size(s, 296, 12);
    clean(s);
    lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, 0);
    mk_lbl(s, 0, 0, t, C_MUTED, &lv_font_unscii_8);
}

static lv_obj_t *grupo(lv_obj_t *p, int y, int h)
{
    lv_obj_t *g = lv_obj_create(p);
    lv_obj_set_pos(g, 8, y);
    lv_obj_set_size(g, 304, h);
    clean(g);
    lv_obj_set_style_bg_color(g, lv_color_hex(C_GRUPO), 0);
    lv_obj_set_style_bg_opa(g, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g, 1, 0);
    lv_obj_set_style_border_color(g, lv_color_hex(C_GRUPO_BD), 0);
    lv_obj_set_style_radius(g, 14, 0);
    return g;
}

static void poner_tog(lv_obj_t *t, int on)
{
    if (!t) return;
    lv_obj_set_style_bg_color(t, lv_color_hex(on ? C_VERDE : C_GRIS), 0);
    lv_obj_set_x(lv_obj_get_child(t, 0), on ? 16 : 2);
}

static int wifi_conectado(void)
{
    return esp_hosted_sdio_is_attached() && esp_hosted_wifi_sta_is_connected();
}

static void actualizar_wifi_ui(void)
{
    char b[48];
    int on = wifi_conectado();

    poner_tog(S.tog_wifi, on);
    if (S.sub[ID_WIFI])
    {
        if (S.wifi_busy)
            snprintf(b, sizeof b, "Procesando...");
        else if (on)
            snprintf(b, sizeof b, "Conectado");
        else if (esp_hosted_sdio_is_attached())
            snprintf(b, sizeof b, "Desconectado");
        else
            snprintf(b, sizeof b, "Apagado");
        lv_label_set_text(S.sub[ID_WIFI], b);
    }
}

static void aplicar_brillo(int pct)
{
    int dev = getdev("LCD0");
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    S.bri = pct;
    if (S.fill_bri)
        lv_obj_set_width(S.fill_bri, (C_SLIDER_W * pct) / 100);
    if (S.sub[ID_BRI])
    {
        char b[24];
        snprintf(b, sizeof b, "Brillo %d%%", pct);
        lv_label_set_text(S.sub[ID_BRI], b);
    }
    if (!isbaddev(dev))
        control(dev, LCD_CTRL_BACKLIGHT, (pct > 0) ? 1 : 0, 0);
}

static void aplicar_timeout(void)
{
    if (S.val_timeout)
        lv_label_set_text(S.val_timeout, timeout_txt[S.timeout_i]);
}

static void guardar_timeout(void)
{
    void *f;
    char buf[16];
    int mins = timeout_min[S.timeout_i];

    if (!fs_mounted()) return;
    fl_remove(SCREEN_FILE);
    f = fl_fopen(SCREEN_FILE, "w");
    if (NULL == f) return;
    snprintf(buf, sizeof buf, "%d\n", mins);
    fl_fwrite(buf, 1, (int)strlen(buf), f);
    fl_fclose(f);
}

static void cargar_timeout(void)
{
    void *f;
    char buf[16];
    int n = 0, i = 0, v = 2;

    S.timeout_i = 1; /* 2 min por defecto */
    if (fs_mounted())
    {
        f = fl_fopen(SCREEN_FILE, "r");
        if (f)
        {
            n = fl_fread(buf, 1, (int)sizeof(buf) - 1, f);
            fl_fclose(f);
        }
    }
    if (n > 0)
    {
        buf[n] = '\0';
        while (buf[i] == ' ' || buf[i] == '\r' || buf[i] == '\n') i++;
        if (buf[i] >= '0' && buf[i] <= '9')
        {
            v = 0;
            while (buf[i] >= '0' && buf[i] <= '9') { v = v * 10 + (buf[i]-'0'); i++; }
        }
    }
    for (i = 0; i < (int)(sizeof(timeout_min)/sizeof(timeout_min[0])); i++)
    {
        if (timeout_min[i] == v) { S.timeout_i = i; break; }
    }
    if (v == 0) S.timeout_i = 4; /* Nunca */
}

static int leer_primera_red(char *ssid, int ss, char *pass, int ps)
{
    void *f;
    char buf[128];
    char *sep;
    int n;

    ssid[0] = '\0'; pass[0] = '\0';
    if (!fs_mounted()) return 0;
    f = fl_fopen(WIFI_FILE, "r");
    if (!f) return 0;
    n = fl_fread(buf, 1, (int)sizeof(buf) - 1, f);
    fl_fclose(f);
    if (n <= 0) return 0;
    buf[n] = '\0';
    /* primera linea valida: ssid;clave */
    for (sep = buf; *sep; sep++) if (*sep == '\n' || *sep == '\r') { *sep = '\0'; break; }
    if (buf[0] == '\0' || buf[0] == '#') return 0;
    sep = strchr(buf, ';');
    if (!sep || sep == buf) return 0;
    *sep = '\0';
    strncpy(ssid, buf, ss - 1); ssid[ss - 1] = '\0';
    strncpy(pass, sep + 1, ps - 1); pass[ps - 1] = '\0';
    return 1;
}

static void wifi_worker(void)
{
    char ssid[WIFI_RED_SSID];
    char pass[WIFI_RED_CLAVE];
    int querer_on = S.wifi_busy; /* 1 = conectar, -1 = desconectar (codificado) */

    /* wifi_busy: >0 conectar, <0 desconectar */
    if (querer_on < 0)
    {
        if (esp_hosted_sdio_is_attached() && esp_hosted_wifi_sta_is_connected())
            esp_hosted_wifi_disconnect(3000U);
    }
    else
    {
        if (esp_hosted_sdio_is_attached() && !esp_hosted_wifi_sta_is_connected())
        {
            /* Intento rapido: si la config sigue viva en el C6 */
            if (esp_hosted_wifi_connect(8000U) != ESP_HOSTED_CTRL_OK)
            {
                if (leer_primera_red(ssid, sizeof ssid, pass, sizeof pass))
                    wifiRedConectar(ssid, pass);
            }
        }
    }

    lvgl_lock();
    S.wifi_busy = 0;
    wifi_tid = BADTID;
    actualizar_wifi_ui();
    if (S.air && wifi_conectado()) /* coherencia simple */
    {
        S.air = 0;
        poner_tog(S.tog_air, 0);
        if (S.sub[ID_AIR]) lv_label_set_text(S.sub[ID_AIR], "Desactivado");
    }
    lvgl_unlock();
}

static void cb_wifi(lv_event_t *e)
{
    (void)e;
    if (S.wifi_busy) return;

    if (wifi_conectado())
    {
        S.wifi_busy = -1;
        if (S.tog_wifi) poner_tog(S.tog_wifi, 0);
        if (S.sub[ID_WIFI]) lv_label_set_text(S.sub[ID_WIFI], "Desconectando...");
    }
    else
    {
        S.wifi_busy = 1;
        if (S.sub[ID_WIFI]) lv_label_set_text(S.sub[ID_WIFI], "Conectando...");
    }
    wifi_tid = create(wifi_worker, 16 * 1024, INITPRIO, "wifi-set", 0);
    if (!isbadtid(wifi_tid)) ready(wifi_tid, RESCHED_NO);
    else
    {
        S.wifi_busy = 0;
        actualizar_wifi_ui();
    }
}

static void cb_bt(lv_event_t *e)
{
    (void)e;
    S.bt = !S.bt;
    poner_tog(S.tog_bt, S.bt);
    if (S.sub[ID_BT])
        lv_label_set_text(S.sub[ID_BT], S.bt ? "Activado" : "Desactivado");
}

static void cb_air(lv_event_t *e)
{
    (void)e;
    S.air = !S.air;
    poner_tog(S.tog_air, S.air);
    if (S.sub[ID_AIR])
        lv_label_set_text(S.sub[ID_AIR], S.air ? "Activado" : "Desactivado");
    if (S.air && wifi_conectado() && !S.wifi_busy)
    {
        /* apagar wifi al activar modo avion */
        S.wifi_busy = -1;
        if (S.sub[ID_WIFI]) lv_label_set_text(S.sub[ID_WIFI], "Desconectando...");
        wifi_tid = create(wifi_worker, 16 * 1024, INITPRIO, "wifi-set", 0);
        if (!isbadtid(wifi_tid)) ready(wifi_tid, RESCHED_NO);
        else { S.wifi_busy = 0; actualizar_wifi_ui(); }
    }
}

static void cb_timeout(lv_event_t *e)
{
    (void)e;
    S.timeout_i++;
    if (S.timeout_i >= (int)(sizeof(timeout_min)/sizeof(timeout_min[0])))
        S.timeout_i = 0;
    aplicar_timeout();
    guardar_timeout();
}

static void cb_slider(lv_event_t *e)
{
    int id = (int)(intptr_t)lv_event_get_user_data(e);
    lv_indev_t *in = lv_event_get_indev(e);
    lv_point_t p;
    int x, pct;

    if (!in) return;
    lv_indev_get_point(in, &p);
    x = p.x - C_SLIDER_X;
    if (x < 0) x = 0;
    if (x > C_SLIDER_W) x = C_SLIDER_W;
    pct = (x * 100) / C_SLIDER_W;

    if (id == ID_BRI) aplicar_brillo(pct);
    else
    {
        char b[24];
        S.vol = pct;
        if (S.fill_vol) lv_obj_set_width(S.fill_vol, (C_SLIDER_W * pct) / 100);
        if (S.sub[ID_VOL]) { snprintf(b, sizeof b, "Volumen %d%%", pct); lv_label_set_text(S.sub[ID_VOL], b); }
    }
}

static lv_obj_t *fila_base(lv_obj_t *g, int id, int y, uint32_t ic,
                           const char *letra, const char *titulo,
                           const char *sub, lv_event_cb_t cb)
{
    lv_obj_t *r = lv_obj_create(g);
    lv_obj_t *ico, *il, *sep;
    lv_obj_set_pos(r, 0, y);
    lv_obj_set_size(r, 304, 37);
    clean(r);
    lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);

    sep = lv_obj_create(r);
    lv_obj_set_pos(sep, 0, 36);
    lv_obj_set_size(sep, 304, 1);
    clean(sep);
    lv_obj_set_style_bg_color(sep, lv_color_hex(C_SEP), 0);
    lv_obj_set_style_bg_opa(sep, LV_OPA_80, 0);

    ico = lv_obj_create(r);
    lv_obj_set_pos(ico, 8, 4);
    lv_obj_set_size(ico, 28, 28);
    clean(ico);
    lv_obj_set_style_bg_color(ico, lv_color_hex(ic), 0);
    lv_obj_set_style_radius(ico, 8, 0);
    lv_obj_set_style_bg_opa(ico, LV_OPA_60, 0);
    il = mk_lbl(ico, 0, 7, letra, C_TEXTO, &lv_font_unscii_8);
    lv_obj_set_width(il, 28);
    lv_obj_set_style_text_align(il, LV_TEXT_ALIGN_CENTER, 0);

    mk_lbl(r, 44, 3, titulo, C_TEXTO, &lv_font_montserrat_14);
    S.sub[id] = mk_lbl(r, 44, 20, sub, C_MUTED, &lv_font_unscii_8);
    if (cb)
    {
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(r, cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);
    }
    return r;
}

static lv_obj_t *crear_slider(lv_obj_t *row, int id, int pct)
{
    lv_obj_t *s = lv_obj_create(row);
    lv_obj_t *f;
    lv_obj_set_pos(s, 222, 16);
    lv_obj_set_size(s, C_SLIDER_W, 5);
    clean(s);
    lv_obj_set_style_bg_color(s, lv_color_hex(0x243144), 0);
    lv_obj_set_style_radius(s, 999, 0);
    lv_obj_add_flag(s, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s, cb_slider, LV_EVENT_PRESSED, (void *)(intptr_t)id);
    lv_obj_add_event_cb(s, cb_slider, LV_EVENT_PRESSING, (void *)(intptr_t)id);

    f = lv_obj_create(s);
    lv_obj_set_pos(f, 0, 0);
    lv_obj_set_size(f, (C_SLIDER_W * pct) / 100, 5);
    clean(f);
    lv_obj_set_style_bg_color(f, lv_color_hex(C_AZUL), 0);
    lv_obj_set_style_bg_grad_color(f, lv_color_hex(0x93C5FD), 0);
    lv_obj_set_style_bg_grad_dir(f, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_radius(f, 999, 0);
    return f;
}

static lv_obj_t *crear_toggle(lv_obj_t *row, int id, int on, lv_event_cb_t cb)
{
    lv_obj_t *t = lv_obj_create(row);
    lv_obj_t *knob;
    lv_obj_set_pos(t, 250, 8);
    lv_obj_set_size(t, 34, 20);
    clean(t);
    lv_obj_set_style_radius(t, 999, 0);
    lv_obj_set_style_bg_color(t, lv_color_hex(on ? C_VERDE : C_GRIS), 0);
    knob = lv_obj_create(t);
    lv_obj_set_pos(knob, on ? 16 : 2, 2);
    lv_obj_set_size(knob, 16, 16);
    clean(knob);
    lv_obj_set_style_radius(knob, 999, 0);
    lv_obj_set_style_bg_color(knob, lv_color_hex(0xFFFFFF), 0);
    lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
    if (cb) lv_obj_add_event_cb(t, cb, LV_EVENT_CLICKED, (void *)(intptr_t)id);
    return t;
}

static void leer_bateria(char *out, int n)
{
    int dev = getdev("/dev/power0");
    int pct = -1;

    if (!isbaddev(dev))
        pct = control(dev, POWER_CTRL_PERCENT, 0, 0);
    if (pct < 0) snprintf(out, n, "No disponible");
    else snprintf(out, n, "%d%%", pct);
}

lv_obj_t *app_settings(lv_obj_t *parent)
{
    lv_obj_t *v, *bar, *g, *r;
    char bat[24];

    memset(&S, 0, sizeof(S));
    S.bri = 70;
    S.vol = 45;
    S.bt = 1;
    S.air = 0;
    wifi_tid = BADTID;

    cargar_timeout();

    v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* .bar */
    bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_70, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    mk_lbl(bar, 10, 9, "Ajustes", C_TEXTO, &lv_font_montserrat_14);
    mk_lbl(bar, 220, 11, "Configuracion", C_MUTED, &lv_font_unscii_8);
    mk_lbl(v, 14, 44, "Ajustes", C_TEXTO, &lv_font_montserrat_18);

    /* ---- PANTALLA ---- */
    seccion(v, 74, "PANTALLA");
    g = grupo(v, 86, 74);
    r = fila_base(g, ID_BRI, 0, 0x2D5A8A, "B", "Brillo",
                  "Brillo 70%", NULL);
    S.fill_bri = crear_slider(r, ID_BRI, S.bri);
    r = fila_base(g, ID_TIMEOUT, 37, 0x1D5C66, "T", "Tiempo de espera",
                  "Apagar pantalla", cb_timeout);
    S.val_timeout = mk_lbl(r, 222, 13, timeout_txt[S.timeout_i], C_MUTED,
                           &lv_font_unscii_8);
    lv_obj_set_width(S.val_timeout, 72);
    lv_obj_set_style_text_align(S.val_timeout, LV_TEXT_ALIGN_RIGHT, 0);

    /* ---- CONEXIONES ---- */
    seccion(v, 164, "CONEXIONES");
    g = grupo(v, 176, 111);
    r = fila_base(g, ID_WIFI, 0, 0x1E6048, "W", "Wi-Fi",
                  "Conectado", NULL);
    S.tog_wifi = crear_toggle(r, ID_WIFI, wifi_conectado(), cb_wifi);
    r = fila_base(g, ID_BT, 37, 0x2D5A8A, "B", "Bluetooth",
                  "Activado", NULL);
    S.tog_bt = crear_toggle(r, ID_BT, S.bt, cb_bt);
    r = fila_base(g, ID_AIR, 74, 0x7A4A20, "A", "Modo avion",
                  "Desactivado", NULL);
    S.tog_air = crear_toggle(r, ID_AIR, S.air, cb_air);

    /* ---- SONIDO ---- */
    seccion(v, 291, "SONIDO");
    g = grupo(v, 303, 37);
    r = fila_base(g, ID_VOL, 0, 0x7A4A20, "V", "Volumen",
                  "Volumen 45%", NULL);
    S.fill_vol = crear_slider(r, ID_VOL, S.vol);

    /* ---- SISTEMA ---- */
    seccion(v, 344, "SISTEMA");
    g = grupo(v, 356, 37);
    leer_bateria(bat, sizeof bat);
    fila_base(g, ID_BAT, 0, 0x1D5C66, "P", "Bateria", bat, NULL);

    aplicar_brillo(S.bri);
    aplicar_timeout();
    actualizar_wifi_ui();
    return v;
}
