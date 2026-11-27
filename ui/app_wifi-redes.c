/* =====================================================================
 * app_wifi-redes.c — redes Wi-Fi reales (scan, detalle, conectar).
 *
 * Muestra las redes que ve el C6 (wifiAsegurar/wifiScanFill) con sus
 * detalles (senal, canal, seguridad) en una lista con scroll vertical.
 * Al seleccionar una red abre un teclado a media pantalla para ingresar
 * la clave y conecta con wifiRedConectar; si la conexion funciona guarda
 * la red en /wifi.txt (primera posicion, sin duplicados) como hace settings.
 *
 * Escaneo y conexion se ejecutan en tareas aparte para no congelar LVGL.
 * El gesto de cierre global inicia en el borde inferior, asi el scroll
 * de la lista no interfiere con salir de la app.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>

#include <kernel.h>
#include <thread.h>
#include <fat_filelib.h>
#include <fsutil.h>
#include <lvgl.h>
#include <wifinet.h>

#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP   0x121B2FUL
#define C_BOT   0x0B1220UL
#define C_BAR   0x1A2433UL
#define C_CARD  0x16202FUL
#define C_ROW   0x18273BUL
#define C_TEXT  0xEAF2FFUL
#define C_MUTED 0x9FB3D1UL
#define C_ACC   0x4DA3FFUL
#define C_GREEN 0x34D399UL
#define C_RED   0xFB7185UL
#define C_AMAR  0xFBBF24UL
#define C_BD    0x263245UL
#define C_KEYBG 0x0E1726UL

#define MAX_REDES  32
#define WIFI_FILE  "/wifi.txt"

extern int wifiSignalQuality(int rssi);

typedef struct {
    struct wifi_red redes[MAX_REDES];
    int n;
    int scanning;
    int connecting;
    int sel;                 /* indice seleccionado para conectar, -1 */
    int open_sel;            /* 1 si la seleccionada es abierta */
    int dead;                /* vista destruida mientras worker corre */
    tid_typ worker;
    int cmd;                 /* 1=scan, 2=connect */

    char ssid[WIFI_RED_SSID];
    char clave[WIFI_RED_CLAVE];

    char status[80];
    int status_err;

    lv_obj_t *status_lbl;
    lv_obj_t *count_lbl;
    lv_obj_t *list;

    /* overlay de clave */
    lv_obj_t *pass_panel;
    lv_obj_t *pass_title;
    lv_obj_t *ta_pass;
    lv_obj_t *kb;
} wifi_app;

static wifi_app *W = NULL;
static volatile int g_wifi_busy = 0;  /* operacion global (scan/connect) en curso */

static void clean(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static void burbujear(lv_obj_t *o)
{
    uint32_t i, n;
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    n = lv_obj_get_child_cnt(o);
    for (i = 0; i < n; i++) burbujear(lv_obj_get_child(o, i));
}

static lv_obj_t *mk_lbl(lv_obj_t *p, int x, int y, const char *t,
                        uint32_t c, const lv_font_t *f)
{
    lv_obj_t *l = lv_label_create(p);
    if (x >= 0) lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t ? t : "");
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(l, LV_OBJ_FLAG_EVENT_BUBBLE);
    return l;
}

static void set_status(const char *t, int err)
{
    if (!W) return;
    W->status_err = err ? 1 : 0;
    snprintf(W->status, sizeof(W->status), "%s", t ? t : "");
    if (W->status_lbl)
    {
        lv_label_set_text(W->status_lbl, W->status);
        lv_obj_set_style_text_color(W->status_lbl,
            lv_color_hex(W->status_err ? C_RED : C_MUTED), 0);
    }
}

/* ---- persistencia /wifi.txt (merge, red conectada primero) ---- */

static void guardar_red(const char *ssid, const char *clave)
{
    char viejo[512];
    char nuevo[512];
    char linea[WIFI_RED_SSID + WIFI_RED_CLAVE + 4];
    void *f;
    int nv, o = 0, redes = 1, n = 0;
    char *p;

    if (!fs_mounted()) return;

    f = fl_fopen(WIFI_FILE, "r");
    if (f)
    {
        n = fl_fread(viejo, 1, (int)sizeof(viejo) - 1, f);
        fl_fclose(f);
    }
    if (n < 0) n = 0;
    viejo[n] = '\0';

    nv = snprintf(nuevo, sizeof(nuevo), "%s;%s\n", ssid, clave ? clave : "");
    if (nv < 0) nv = 0;
    if (nv >= (int)sizeof(nuevo)) nv = (int)sizeof(nuevo) - 1;
    o = nv;

    p = viejo;
    while (*p != '\0' && redes < WIFI_REDES_MAX)
    {
        char *fin = strchr(p, '\n');
        char *sep, *s, *k;
        int l = fin ? (int)(fin - p) : (int)strlen(p);

        if (l >= (int)sizeof(linea)) l = (int)sizeof(linea) - 1;
        memcpy(linea, p, l);
        linea[l] = '\0';
        if (l > 0 && linea[l - 1] == '\r') linea[l - 1] = '\0';

        if (linea[0] != '\0' && linea[0] != '#')
        {
            sep = strchr(linea, ';');
            if (sep && sep != linea)
            {
                *sep = '\0';
                s = linea;
                k = sep + 1;
                if (strcmp(s, ssid) != 0)
                {
                    int m = snprintf(nuevo + o, sizeof(nuevo) - (size_t)o,
                                     "%s;%s\n", s, k);
                    if (m > 0)
                    {
                        o += m;
                        if (o >= (int)sizeof(nuevo))
                        {
                            o = (int)sizeof(nuevo) - 1;
                            break;
                        }
                        redes++;
                    }
                }
            }
        }

        if (!fin) break;
        p = fin + 1;
    }
    nuevo[o] = '\0';

    fl_remove(WIFI_FILE);
    f = fl_fopen(WIFI_FILE, "w");
    if (!f) return;
    fl_fwrite(nuevo, 1, (int)strlen(nuevo), f);
    fl_fclose(f);
}

/* ---- UI: lista ---- */

static const char *auth_txt(int auth)
{
    /* 0=OPEN segun xsh_wifi_scan.c */
    return (auth == 0) ? "Abierta" : "Segura";
}

/* forward */
static void row_click(lv_event_t *e);
static void do_scan(void);
static void close_pass(void);
static void kb_ready(lv_event_t *e);

static void render_list_full(void)
{
    int i;
    char b[48];

    if (!W || !W->list) return;
    lv_obj_clean(W->list);

    if (W->count_lbl)
    {
        if (W->scanning) snprintf(b, sizeof b, "...");
        else if (W->n < 0) snprintf(b, sizeof b, "Error");
        else snprintf(b, sizeof b, "%d redes", W->n);
        lv_label_set_text(W->count_lbl, b);
    }

    for (i = 0; i < W->n && i < MAX_REDES; i++)
    {
        struct wifi_red *r = &W->redes[i];
        lv_obj_t *row = lv_obj_create(W->list);
        lv_obj_t *ln;
        char det[64];
        int q = -1;

        lv_obj_set_size(row, 296, 44);
        clean(row);
        lv_obj_set_style_bg_color(row, lv_color_hex(C_ROW), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(C_BD), 0);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(row, (void *)(intptr_t)i);
        lv_obj_add_event_cb(row, row_click, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        if (r->hay_rssi) q = wifiSignalQuality(r->rssi);
        if (q >= 0)
            snprintf(det, sizeof det, "%s  %d%%  ch %d",
                     auth_txt(r->auth), q, r->canal);
        else
            snprintf(det, sizeof det, "%s  ch %d",
                     auth_txt(r->auth), r->canal);

        ln = mk_lbl(row, 10, 4, r->ssid[0] ? r->ssid : "(oculta)",
                    C_TEXT, &lv_font_montserrat_14);
        lv_obj_set_width(ln, 220);
        lv_label_set_long_mode(ln, LV_LABEL_LONG_DOT);

        mk_lbl(row, 10, 24, det, C_MUTED, &lv_font_unscii_8);
        mk_lbl(row, 268, 12,
               (r->auth == 0) ? LV_SYMBOL_WIFI : LV_SYMBOL_EYE_CLOSE,
               (r->auth == 0) ? C_GREEN : C_AMAR, &lv_font_montserrat_14);
    }
}

/* ---- workers ---- */

static void worker_thread(void)
{
    wifi_app *app = W;
    int cmd = app ? app->cmd : 0;
    int n = 0;
    int ok_conn = 0;
    char ssid[WIFI_RED_SSID];
    char clave[WIFI_RED_CLAVE];

    ssid[0] = '\0';
    clave[0] = '\0';

    if (cmd == 1)
    {
        struct wifi_red tmp[MAX_REDES];
        struct wifi_red *dst = (app && !app->dead) ? app->redes : tmp;
        if (OK == wifiAsegurar())
            n = wifiScanFill(dst, MAX_REDES);
        else
            n = -1;
        if (dst == tmp && n > 0) n = 0;
    }
    else if (cmd == 2 && app)
    {
        snprintf(ssid, sizeof ssid, "%s", app->ssid);
        snprintf(clave, sizeof clave, "%s", app->clave);
        ok_conn = (OK == wifiRedConectar(ssid, clave));
        if (ok_conn) guardar_red(ssid, clave);
    }

    lvgl_lock();
    if (app && W == app && !app->dead)
    {
        if (cmd == 1)
        {
            app->n = n;
            app->scanning = 0;
            app->worker = BADTID;
            app->cmd = 0;
            if (n < 0) set_status("Error al buscar redes", 1);
            else if (n == 0) set_status("No se encontraron redes", 0);
            else set_status("Selecciona una red para conectar", 0);
            render_list_full();
        }
        else if (cmd == 2)
        {
            app->connecting = 0;
            app->worker = BADTID;
            app->cmd = 0;
            if (ok_conn)
            {
                char b[80];
                char real[WIFI_RED_SSID];
                wifi_ssid_conectado(real, (int)sizeof(real));
                snprintf(b, sizeof b, "Conectado a %.40s", real[0] ? real : ssid);
                set_status(b, 0);
                close_pass();
            }
            else
            {
                set_status("No se pudo conectar (clave/red)", 1);
            }
        }
    }
    else if (app)
    {
        app->scanning = 0;
        app->connecting = 0;
        app->worker = BADTID;
        app->cmd = 0;
        if (app->dead) psram_free(app);
    }
    g_wifi_busy = 0;
    lvgl_unlock();
}

static void start_worker(int cmd)
{
    if (!W || W->scanning || W->connecting) return;
    if (g_wifi_busy)
    {
        set_status("Wi-Fi ocupado, intenta en unos segundos", 1);
        return;
    }
    g_wifi_busy = 1;
    W->cmd = cmd;
    if (cmd == 1) { W->scanning = 1; set_status("Buscando redes...", 0); }
    else if (cmd == 2) { W->connecting = 1; set_status("Conectando...", 0); }
    W->worker = create(worker_thread, 16 * 1024, INITPRIO, "wifi-app", 0);
    if (!isbadtid(W->worker)) ready(W->worker, RESCHED_NO);
    else
    {
        W->scanning = 0; W->connecting = 0; W->cmd = 0; W->worker = BADTID;
        g_wifi_busy = 0;
        set_status("No se pudo iniciar la tarea", 1);
    }
    render_list_full();
}

/* ---- clave / conexion ---- */

static void close_pass(void)
{
    if (!W) return;
    if (W->kb) lv_obj_add_flag(W->kb, LV_OBJ_FLAG_HIDDEN);
    if (W->pass_panel) lv_obj_add_flag(W->pass_panel, LV_OBJ_FLAG_HIDDEN);
    W->sel = -1;
}

static void connect_now(void);

static void kb_ready(lv_event_t *e)
{
    (void)e;
    connect_now();
}

static void ta_focus(lv_event_t *e)
{
    (void)e;
    if (!W || !W->kb || !W->ta_pass) return;
    lv_keyboard_set_textarea(W->kb, W->ta_pass);
    lv_obj_clear_flag(W->kb, LV_OBJ_FLAG_HIDDEN);
}

static void reveal_keyboard(void)
{
    if (!W) return;
    if (W->pass_panel)
    {
        lv_obj_clear_flag(W->pass_panel, LV_OBJ_FLAG_HIDDEN);
    }
    if (W->kb && W->ta_pass)
    {
        lv_keyboard_set_textarea(W->kb, W->ta_pass);
        lv_obj_clear_flag(W->kb, LV_OBJ_FLAG_HIDDEN);
    }
}

static void open_pass(int idx)
{
    char b[64];
    struct wifi_red *r;
    if (!W || idx < 0 || idx >= W->n) return;
    r = &W->redes[idx];
    W->sel = idx;
    W->open_sel = (r->auth == 0);
    snprintf(W->ssid, sizeof W->ssid, "%s", r->ssid);
    W->clave[0] = '\0';

    snprintf(b, sizeof b, "Red: %.28s", r->ssid);
    if (W->pass_title) lv_label_set_text(W->pass_title, b);
    if (W->ta_pass)
    {
        lv_textarea_set_text(W->ta_pass, "");
        if (W->open_sel)
            lv_textarea_set_placeholder_text(W->ta_pass, "Red abierta (sin clave)");
        else
            lv_textarea_set_placeholder_text(W->ta_pass, "Clave Wi-Fi");
    }
    reveal_keyboard();
    set_status(W->open_sel ? "Red abierta: pulsa Conectar" : "Ingresa la clave", 0);
}

static void connect_now(void)
{
    if (!W || W->sel < 0) return;
    if (W->scanning || W->connecting) return;
    if (W->ta_pass)
    {
        const char *t = lv_textarea_get_text(W->ta_pass);
        snprintf(W->clave, sizeof W->clave, "%s", t ? t : "");
    }
    else W->clave[0] = '\0';

    if (!W->open_sel && W->clave[0] == '\0')
    {
        set_status("Ingresa la clave", 1);
        return;
    }
    start_worker(2);
}

static void row_click(lv_event_t *e)
{
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (!W || W->scanning || W->connecting) return;
    if (idx < 0 || idx >= W->n) return;
    open_pass(idx);
}

static void scan_click(lv_event_t *e)
{
    (void)e;
    if (!W || W->scanning || W->connecting) return;
    do_scan();
}

static void connect_click(lv_event_t *e)
{
    (void)e;
    connect_now();
}

static void cancel_click(lv_event_t *e)
{
    (void)e;
    if (W && W->connecting) return;
    close_pass();
    if (W && W->n >= 0) set_status("Selecciona una red para conectar", 0);
}

static void do_scan(void)
{
    start_worker(1);
}

static void delete_event(lv_event_t *e)
{
    wifi_app *s = (wifi_app *)lv_event_get_user_data(e);
    if (!s) return;
    if (W == s) W = NULL;
    if (s->scanning || s->connecting)
    {
        s->dead = 1;
    }
    else
    {
        psram_free(s);
    }
}

/* ---- constructor ---- */

lv_obj_t *app_wifi_redes(lv_obj_t *parent)
{
    lv_obj_t *v, *bar, *top, *btn_scan, *btn_l, *foot;
    wifi_app *s = (wifi_app *)psram_malloc(sizeof(*s));

    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    s->n = 0;
    s->sel = -1;
    s->worker = BADTID;
    s->cmd = 0;
    W = s;

    v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(v, delete_event, LV_EVENT_DELETE, s);

    bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_70, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BAR), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    mk_lbl(bar, 10, 9, "Wi-Fi", C_TEXT, &lv_font_montserrat_14);
    s->status_lbl = mk_lbl(bar, 72, 11, "Buscando redes...", C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(s->status_lbl, 238);
    lv_label_set_long_mode(s->status_lbl, LV_LABEL_LONG_DOT);

    top = lv_obj_create(v);
    lv_obj_set_pos(top, 8, 42);
    lv_obj_set_size(top, 304, 28);
    clean(top);
    lv_obj_set_style_bg_opa(top, LV_OPA_TRANSP, 0);
    mk_lbl(top, 4, 6, "Redes disponibles", C_TEXT, &lv_font_montserrat_14);
    s->count_lbl = mk_lbl(top, 240, 8, "...", C_MUTED, &lv_font_unscii_8);

    /* lista con scroll */
    s->list = lv_obj_create(v);
    lv_obj_set_pos(s->list, 8, 74);
    lv_obj_set_size(s->list, 304, 330);
    lv_obj_set_style_pad_all(s->list, 4, 0);
    lv_obj_set_style_pad_row(s->list, 4, 0);
    lv_obj_set_style_border_width(s->list, 0, 0);
    lv_obj_set_style_bg_opa(s->list, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(s->list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(s->list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_scroll_dir(s->list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s->list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_add_flag(s->list, LV_OBJ_FLAG_EVENT_BUBBLE);

    /* pie con Escanear */
    foot = lv_obj_create(v);
    lv_obj_set_pos(foot, 0, 432);
    lv_obj_set_size(foot, 320, 48);
    clean(foot);
    lv_obj_set_style_bg_color(foot, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_opa(foot, LV_OPA_60, 0);
    lv_obj_set_style_border_width(foot, 1, 0);
    lv_obj_set_style_border_color(foot, lv_color_hex(C_BAR), 0);
    btn_scan = lv_btn_create(foot);
    lv_obj_set_pos(btn_scan, 10, 8);
    lv_obj_set_size(btn_scan, 300, 32);
    clean(btn_scan);
    lv_obj_set_style_bg_color(btn_scan, lv_color_hex(0x15304AUL), 0);
    lv_obj_set_style_bg_opa(btn_scan, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(btn_scan, 1, 0);
    lv_obj_set_style_border_color(btn_scan, lv_color_hex(0x2C5A82UL), 0);
    lv_obj_set_style_radius(btn_scan, 10, 0);
    lv_obj_add_flag(btn_scan, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(btn_scan, scan_click, LV_EVENT_CLICKED, NULL);
    btn_l = mk_lbl(btn_scan, 0, 8, LV_SYMBOL_REFRESH "  Escanear redes",
                   C_TEXT, &lv_font_montserrat_14);
    lv_obj_set_width(btn_l, 300);
    lv_obj_set_style_text_align(btn_l, LV_TEXT_ALIGN_CENTER, 0);

    /* panel de clave (overlay sobre la lista) */
    s->pass_panel = lv_obj_create(v);
    lv_obj_set_pos(s->pass_panel, 8, 42);
    lv_obj_set_size(s->pass_panel, 304, 206);
    clean(s->pass_panel);
    lv_obj_set_style_bg_color(s->pass_panel, lv_color_hex(C_KEYBG), 0);
    lv_obj_set_style_bg_opa(s->pass_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s->pass_panel, 1, 0);
    lv_obj_set_style_border_color(s->pass_panel, lv_color_hex(C_BD), 0);
    lv_obj_set_style_radius(s->pass_panel, 10, 0);

    s->pass_title = mk_lbl(s->pass_panel, 10, 8, "Red:", C_TEXT, &lv_font_montserrat_14);
    lv_obj_set_width(s->pass_title, 284);
    lv_label_set_long_mode(s->pass_title, LV_LABEL_LONG_DOT);

    s->ta_pass = lv_textarea_create(s->pass_panel);
    lv_obj_set_pos(s->ta_pass, 10, 36);
    lv_obj_set_size(s->ta_pass, 284, 36);
    clean(s->ta_pass);
    lv_obj_set_style_bg_color(s->ta_pass, lv_color_hex(0x162136UL), 0);
    lv_obj_set_style_bg_opa(s->ta_pass, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s->ta_pass, 1, 0);
    lv_obj_set_style_border_color(s->ta_pass, lv_color_hex(C_BD), 0);
    lv_obj_set_style_radius(s->ta_pass, 8, 0);
    lv_obj_set_style_pad_left(s->ta_pass, 8, 0);
    lv_obj_set_style_pad_top(s->ta_pass, 6, 0);
    lv_obj_set_style_text_font(s->ta_pass, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s->ta_pass, lv_color_hex(C_TEXT), 0);
    lv_textarea_set_one_line(s->ta_pass, true);
    lv_textarea_set_max_length(s->ta_pass, WIFI_RED_CLAVE - 1);
    lv_obj_add_event_cb(s->ta_pass, ta_focus, LV_EVENT_FOCUSED, s);

    {
        lv_obj_t *bc = lv_btn_create(s->pass_panel);
        lv_obj_t *bcan = lv_btn_create(s->pass_panel);
        lv_obj_t *lc, *lcan;

        lv_obj_set_pos(bc, 8, 158);
        lv_obj_set_size(bc, 138, 36);
        clean(bc);
        lv_obj_set_style_bg_color(bc, lv_color_hex(0x1B5E3AUL), 0);
        lv_obj_set_style_bg_opa(bc, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(bc, 8, 0);
        lv_obj_add_flag(bc, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(bc, connect_click, LV_EVENT_CLICKED, s);
        lc = mk_lbl(bc, 0, 9, "Conectar", C_TEXT, &lv_font_montserrat_14);
        lv_obj_set_width(lc, 138);
        lv_obj_set_style_text_align(lc, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_set_pos(bcan, 158, 158);
        lv_obj_set_size(bcan, 138, 36);
        clean(bcan);
        lv_obj_set_style_bg_color(bcan, lv_color_hex(0x3A4557UL), 0);
        lv_obj_set_style_bg_opa(bcan, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(bcan, 8, 0);
        lv_obj_add_flag(bcan, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(bcan, cancel_click, LV_EVENT_CLICKED, s);
        lcan = mk_lbl(bcan, 0, 9, "Cancelar", C_TEXT, &lv_font_montserrat_14);
        lv_obj_set_width(lcan, 138);
        lv_obj_set_style_text_align(lcan, LV_TEXT_ALIGN_CENTER, 0);
    }

    burbujear(s->pass_panel);
    lv_obj_add_flag(s->pass_panel, LV_OBJ_FLAG_HIDDEN);

    /* teclado (siguiendo patron de settings.c) */
    s->kb = lv_keyboard_create(v);
    lv_obj_set_size(s->kb, 320, 230);
    lv_obj_align(s->kb, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_keyboard_set_mode(s->kb, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_textarea(s->kb, s->ta_pass);
    lv_obj_add_event_cb(s->kb, kb_ready, LV_EVENT_READY, s);
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);

    /* no auto-escanear si hay una operacion Wi-Fi global en curso
     * (p.ej. escaneo previo aun corriendo tras salir de la app) */
    if (g_wifi_busy)
    {
        set_status("Wi-Fi ocupado, pulsa Escanear en unos segundos", 1);
        render_list_full();
    }
    else
    {
        set_status("Buscando redes...", 0);
        render_list_full();
        do_scan();
    }

    return v;
}
