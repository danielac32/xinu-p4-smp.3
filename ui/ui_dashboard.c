/**
 * @file ui_dashboard.c
 *
 * Dashboard 320x480 convertido de /home/daniel/Documentos/dashboard.html
 * (HTML/CSS puro, sin JavaScript) a LVGL 8.
 *
 * Interaccion ( igual que el HTML ):
 *   - #drawer  -> tirador "WIDGETS" en el borde izquierdo abre el panel
 *   - #p1/#p2/#p3 + .dotnav -> los puntos del footer cambian de pagina
 *   - .app -> cada icono abre su vista LVGL a pantalla completa
 *   - swipe arriba sobre una app -> vuelve al dashboard y libera la vista
 *
 * Paleta, medidas y textos salen de :root y de las clases del HTML.
 * Una sola instancia LVGL: los callbacks corren dentro de lvglui, sin
 * lvgl_lock.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <device.h>
#include <power.h>
#include <clock.h>                   /* clktime: tiempo desde el arranque */
#include <date.h>                    /* get_datetime / convertDate / struct time */
#include <thread.h>                  /* create / ready / tid_typ */
#include <timer.h>                   /* millis */
#include <network.h>                 /* netLookup / netaddrsprintf */
#include <espeth.h>                  /* espethLinkIsUp */
#include <fat_filelib.h>
#include <fsutil.h>
#include <lvgl.h>                    /* LVGL_CTRL_IDLE */
#include "lvgl/lvgl.h"
#include "ui_dashboard.h"
#include "ui_apps.h"
#include "red_hora.h"

/* Misma API que usa el ELF de referencia (examples/p4-elfsdk/apps/lib/estado.c). */
extern int wifiSignalRead(int32 *rssi, uint32 *channel);
extern int wifiSignalQuality(int32 rssi);

/* ---- Paleta :root (RGB565) ---- */
#define C_BG       0x0b1220UL
#define C_BG2      0x121b2fUL
#define C_PANEL    0x162238UL
#define C_TEXT     0xeaf2ffUL
#define C_MUTED    0x9fb3d1UL
#define C_ACCENT   0x4da3ffUL
#define C_ACCENT2  0x6ee7b7UL
#define C_PANELBG  0x0f1828UL
#define C_BATTERY  0xcfe3ffUL
#define C_CARD     0x1a2740UL
#define C_CARD_BD  0x243349UL
#define C_DIM      0x44506aUL

/* Colores de iconos: (claro, oscuro) de las clases .c-* del HTML. */
static const uint32_t icon_light[] = {
    0x64748bUL, 0x3b82f6UL, 0x10b981UL, 0xf59e0bUL, 0xec4899UL,
    0x8b5cf6UL, 0x06b6d4UL, 0xef4444UL, 0x84cc16UL, 0x6366f1UL,
};
static const uint32_t icon_dark[] = {
    0x475569UL, 0x2563ebUL, 0x059669UL, 0xd97706UL, 0xdb2777UL,
    0x7c3aedUL, 0x0891b2UL, 0xdc2626UL, 0x65a30dUL, 0x4f46e5UL,
};
#define NCOLORS ((int)(sizeof(icon_dark) / sizeof(icon_dark[0])))

#define NAPPS ui_app_count()

/* Estado global del dashboard (una sola instancia). */
static lv_obj_t *scr, *pages[3], *dots[3], *dot_halo[3], *drawer, *overlay;
static lv_obj_t *app_view;          /* vista de app abierta en este momento */
static int pagina_actual = 0;
static int n_paginas = 3;

static int bateria_pct = 76;

/* Widgets de bateria que el timer refresca: pill de la barra superior, y
 * etiqueta + relleno de la barra dentro del drawer.  Antes solo se pintaban
 * una vez al crear el dashboard, asi que el nivel no cambiaba hasta
 * reiniciar; ahora se guardan las referencias. */
static lv_obj_t *bateria_pill_lbl;
static lv_obj_t *bateria_drawer_lbl;
static lv_obj_t *bateria_bar_fill;
#define BATERIA_BAR_W 102

/* Banner: hora de red, fecha y uptime. */
static lv_obj_t *banner_hora, *banner_fecha, *banner_uptime;
static char banner_hora_txt[16], banner_fecha_txt[24], banner_uptime_txt[24];

/* Estado real del Wi-Fi, compartido por la pill y el drawer. */
static lv_obj_t *wifi_pill, *wifi_state, *wifi_ip_lbl;
static lv_obj_t *wifi_bars[4];
static int wifi_enlace = 0, wifi_pct = -1;
static uint32_t wifi_rssi_tick;
static char wifi_ip_txt[24] = "sin red";

/* ---- helpers ---- */
static void despojar(lv_obj_t *o)
{
    /* Los eventos suben al screen, donde estan el detector de swipe y el
     * cierre de app.  Sin scroll: el dedo no debe mover los objetos. */
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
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

/* ---- Fondo: los dos radial-gradient del CSS simulados con anillos
 * concentricos semitransparentes, mas el linear-gradient de base. ---- */
static void brillo(lv_obj_t *padre, int x, int y, uint32_t color)
{
    static const int tam[]  = { 180, 132, 88, 46 };
    static const int opa[]  = {  16,  24, 34, 46 };
    for (int i = 0; i < 4; i++)
    {
        int d = (180 - tam[i]) / 2;
        lv_obj_t *g = lv_obj_create(padre);
        lv_obj_set_pos(g, x + d, y + d);
        lv_obj_set_size(g, tam[i], tam[i]);
        despojar(g);
        lv_obj_set_style_radius(g, 999, 0);
        lv_obj_set_style_bg_color(g, lv_color_hex(color), 0);
        lv_obj_set_style_bg_opa(g, opa[i], 0);
    }
}

/* ---- Bateria real del PMIC ---- */
static int leer_bateria(void)
{
    int dev = getdev("/dev/power0");
    if (dev >= 0)
    {
        int v = control(dev, POWER_CTRL_PERCENT, 0, 0);
        if (v >= 0 && v <= 100) return v;
    }
    return -1;                      /* sin lectura valida del PMIC */
}

/* ---- Wi-Fi real: enlace e IP (baratos) cada 5 s, RSSI (RPC al C6) cada 15 s ---- */
static void medir_wifi(int con_rssi)
{
    struct netif *nif;
    int32_t rssi = 0;
    uint32_t canal = 0;

    wifi_enlace = espethLinkIsUp() ? 1 : 0;
    nif = netLookup(getdev("ETH0"));
    if (NULL == nif) strcpy(wifi_ip_txt, "sin red");
    else
    {
        netaddrsprintf(wifi_ip_txt, &nif->ip);
        if (0 == strcmp(wifi_ip_txt, "0.0.0.0") ||
            0 == strcmp(wifi_ip_txt, "NULL") ||
            0 == strcmp(wifi_ip_txt, "ERROR"))
            strcpy(wifi_ip_txt, wifi_enlace ? "dhcp..." : "sin red");
    }

    if (con_rssi)
    {
        if (wifi_enlace && OK == wifiSignalRead(&rssi, &canal))
            wifi_pct = wifiSignalQuality(rssi);
        else
            wifi_pct = wifi_enlace ? -1 : 0;
    }
}

static void pintar_wifi(void)
{
    char b[40];
    int i, nivel;

    if (!wifi_enlace)     strcpy(b, LV_SYMBOL_WIFI " --");
    else if (wifi_pct < 0) strcpy(b, LV_SYMBOL_WIFI " ?");
    else snprintf(b, sizeof b, LV_SYMBOL_WIFI " %d%%", wifi_pct);
    if (wifi_pill) lv_label_set_text(wifi_pill, b);

    if (wifi_state)
        lv_label_set_text(wifi_state, wifi_enlace ? "Conectado" : "Sin enlace");
    if (wifi_ip_lbl)
    {
        snprintf(b, sizeof b, "IP: %s", wifi_ip_txt);
        lv_label_set_text(wifi_ip_lbl, b);
    }

    if (wifi_pct < 0)     nivel = wifi_enlace ? 4 : 0;
    else if (wifi_pct >= 75) nivel = 4;
    else if (wifi_pct >= 50) nivel = 3;
    else if (wifi_pct >= 25) nivel = 2;
    else                      nivel = 1;
    for (i = 0; i < 4; i++)
    {
        if (!wifi_bars[i]) continue;
        lv_obj_set_style_bg_color(wifi_bars[i],
            lv_color_hex((wifi_enlace && i < nivel) ? C_ACCENT2 : 0x384559UL), 0);
    }
}

/* Nivel de bateria -> simbolo del icono (LVGL 8 trae los cinco). */
static const char *bateria_icono(int pct)
{
    if (pct >= 95) return LV_SYMBOL_BATTERY_FULL;
    if (pct >= 70) return LV_SYMBOL_BATTERY_3;
    if (pct >= 45) return LV_SYMBOL_BATTERY_2;
    if (pct >= 20) return LV_SYMBOL_BATTERY_1;
    return LV_SYMBOL_BATTERY_EMPTY;
}

static void bateria_timer(lv_timer_t *t)
{
    char buf[40];
    int pct;

    (void)t;

    /* Lectura real del PMIC en cada disparo (power_percent() va al bus I2C y
     * no cachea: es la prueba de que el valor sale del AXP2101).  Se
     * refrescan los widgets siempre, para que el nivel siga al PMIC aunque
     * el cambio sea de 1 %; el coste de repintar la etiqueta cada 5 s es
     * despreciable. */
    pct = leer_bateria();
    if (pct < 0) return;
    if (pct != bateria_pct)
        BOOT_INFO("ui: bateria %d%%\r\n", pct);
    bateria_pct = pct;

    if (bateria_pill_lbl)
    {
        snprintf(buf, sizeof buf, "%s %d%%", bateria_icono(pct), pct);
        lv_label_set_text(bateria_pill_lbl, buf);
    }
    if (bateria_drawer_lbl)
    {
        snprintf(buf, sizeof buf, "%d%%", pct);
        lv_label_set_text(bateria_drawer_lbl, buf);
    }
    if (bateria_bar_fill)
    {
        int w = (BATERIA_BAR_W * pct) / 100;
        if (w < 0) w = 0;
        if (w > BATERIA_BAR_W) w = BATERIA_BAR_W;
        /* Si el nivel es 0 el relleno queda invisible, no se destruye. */
        lv_obj_set_size(bateria_bar_fill, w, 10);
        if (pct > 0)
            lv_obj_clear_flag(bateria_bar_fill, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(bateria_bar_fill, LV_OBJ_FLAG_HIDDEN);
    }
}

static void wifi_timer(lv_timer_t *t)
{
    int rssi;
    (void)t;
    rssi = ((uint32_t)(millis() - wifi_rssi_tick) >= 15000UL);
    if (rssi) wifi_rssi_tick = millis();
    medir_wifi(rssi);
    pintar_wifi();
}

/* ---- Gesto de swipe horizontal para cambiar de pagina ---- */
static int sw_x0, sw_x1, sw_y0, sw_y1;
static void dot_event_user(int n);   /* forward */
static void swipe_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *in = lv_event_get_indev(e);
    if (in == NULL) return;

    lv_point_t p;
    lv_indev_get_point(in, &p);

    if (code == LV_EVENT_PRESSED)
    {
        sw_x0 = sw_x1 = p.x;
        sw_y0 = sw_y1 = p.y;
    }
    else if (code == LV_EVENT_PRESSING)
    {
        sw_x1 = p.x; sw_y1 = p.y;
    }
    else if (code == LV_EVENT_RELEASED)
    {
        sw_x1 = p.x; sw_y1 = p.y;
        int dx = sw_x1 - sw_x0, dy = sw_y1 - sw_y0;
        int adx = (dx < 0) ? -dx : dx, ady = (dy < 0) ? -dy : dy;
        if (adx >= 50 && adx > ady)
        {
            if (dx > 0) dot_event_user((pagina_actual > 0) ? pagina_actual - 1 : 0);
            else        dot_event_user((pagina_actual < n_paginas - 1) ? pagina_actual + 1 : n_paginas - 1);
        }
    }
}

/* ---- Cierre de una app: swipe de abajo hacia arriba ----
 * Al volver al dashboard se borra la vista: dejarla viva acumulaba un timer
 * y su PSRAM en cada apertura.  El borrado va por lv_async_call: hacer
 * lv_obj_del desde el callback RELEASED de la propia vista deja a LVGL
 * leyendo un objeto ya liberado (crash al salir de Tetris).  El async corre
 * en el siguiente lv_timer_handler, con el evento ya terminado. ---- */
static int app_sw_y0, app_sw_y1, app_sw_x0, app_sw_x1;
static void borrar_app_async(void *ptr)
{
    if (ptr) lv_obj_del((lv_obj_t *)ptr);
}

static void app_close_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *in = lv_event_get_indev(e);
    if (!in) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);

    if (code == LV_EVENT_PRESSED)
    {
        app_sw_x0 = app_sw_x1 = p.x;
        app_sw_y0 = app_sw_y1 = p.y;
    }
    else if (code == LV_EVENT_PRESSING)
    {
        app_sw_x1 = p.x;
        app_sw_y1 = p.y;
    }
    else if (code == LV_EVENT_RELEASED)
    {
        app_sw_x1 = p.x;
        app_sw_y1 = p.y;
        int dy = app_sw_y0 - app_sw_y1;      /* >0 = dedo subio */
        int dx = app_sw_x1 - app_sw_x0;
        int adx = (dx < 0) ? -dx : dx;
        /* Solo si el gesto empieza cerca del borde inferior: evita cerrar
         * la app al hacer scroll vertical dentro de listas/contenidos. */
        if (app_sw_y0 >= 400 && dy > 60 && dy > adx && scr)
        {
            lv_obj_t *view = (lv_obj_t *)lv_event_get_current_target(e);
            if (app_view == view)
            {
                app_view = NULL;
                lv_async_call(borrar_app_async, view);
            }
            lv_scr_load(scr);
            printf("ui: volviendo al dashboard\r\n");
        }
    }
}

/* Abre la vista de la app como SCREEN RAIZ (parent NULL), no como hija del
 * dashboard: si se crea como hija hereda un area pequena y sale un cuadro. */
static void app_event(lv_event_t *e)
{
    const char *nombre = (const char *)lv_event_get_user_data(e);
    if (!nombre) nombre = "notas";

    if (app_view)
    {
        lv_obj_del(app_view);
        app_view = NULL;
    }

    lv_obj_t *view = ui_app_view(NULL, nombre);
    if (!view)
    {
        printf("ui: app '%s' no disponible\r\n", nombre ? nombre : "(null)");
        return;
    }
    {
        lv_obj_set_size(view, 320, 480);
        lv_obj_add_flag(view, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_add_flag(view, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(view, app_close_event, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(view, app_close_event, LV_EVENT_PRESSING, NULL);
        lv_obj_add_event_cb(view, app_close_event, LV_EVENT_RELEASED, NULL);
        /* Zona clickeable estandar en el fondo para TODAS las apps: captura
         * toques en areas vacias para que el gesto de salida funcione.
         * Se coloca detras del contenido para no bloquear widgets. */
        {
            lv_obj_t *sw = lv_obj_create(view);
            lv_obj_set_pos(sw, 0, 0);
            lv_obj_set_size(sw, 320, 480);
            lv_obj_set_style_bg_opa(sw, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(sw, 0, 0);
            lv_obj_clear_flag(sw, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_add_flag(sw, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_flag(sw, LV_OBJ_FLAG_EVENT_BUBBLE);
            lv_obj_move_background(sw);
        }
        app_view = view;
        lv_scr_load(view);
    }
    printf("ui: abriendo '%s'\r\n", nombre);
}

/* Cambia a la pagina n (lo llaman los dots y el gesto de swipe). */
static void dot_event_user(int n)
{
    if (n < 0) n = 0;
    if (n >= n_paginas) n = n_paginas - 1;
    for (int i = 0; i < 3; i++)
    {
        if (pages[i]) lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        if (dots[i])
        {
            lv_obj_set_width(dots[i], (i == n) ? 22 : 8);
            lv_obj_set_style_radius(dots[i], (i == n) ? 999 : 8, 0);
            lv_obj_set_style_bg_color(dots[i],
                lv_color_hex((i == n) ? C_ACCENT : 0x384559UL), 0);
        }
        if (dot_halo[i])
            lv_obj_set_style_bg_opa(dot_halo[i], (i == n) ? 70 : 0, 0);
    }
    if (pages[n]) lv_obj_clear_flag(pages[n], LV_OBJ_FLAG_HIDDEN);
    pagina_actual = n;
}

static void dot_event(lv_event_t *e)
{
    dot_event_user((int)(intptr_t)lv_event_get_user_data(e));
}

static void drawer_event(lv_event_t *e)
{
    int open = (int)(intptr_t)lv_event_get_user_data(e);
    if (drawer)  { if (open) lv_obj_clear_flag(drawer, LV_OBJ_FLAG_HIDDEN);
                    else lv_obj_add_flag(drawer, LV_OBJ_FLAG_HIDDEN); }
    if (overlay) { if (open) lv_obj_clear_flag(overlay, LV_OBJ_FLAG_HIDDEN);
                    else lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN); }
}

/* ---- Banner: hora/fecha reales + uptime ---- */
static void banner_reloj_actualizar(void)
{
    static const char *wd[] = { "Dom", "Lun", "Mar", "Mie", "Jue", "Vie", "Sab" };
    static const char *mn[] = { "Ene", "Feb", "Mar", "Abr", "May", "Jun",
                                "Jul", "Ago", "Sep", "Oct", "Nov", "Dic" };
    char hb[16], fb[28], ub[28];
    uint dt = get_datetime();
    struct time tm;

    if (dt < SECS_IN_YEAR)
    {
        strcpy(hb, "--:-- --");
        strcpy(fb, "-- ---");
    }
    else
    {
        int h12;

        convertDate(&tm, dt);
        /* Formato de 12 horas: 12:xx AM/PM en vez de 00:xx/13:xx. */
        h12 = tm.hour % 12;
        if (0 == h12) h12 = 12;
        snprintf(hb, sizeof hb, "%02d:%02d %s", h12, tm.minute,
                 (tm.hour < 12) ? "AM" : "PM");
        snprintf(fb, sizeof fb, "%s %d %s", wd[tm.weekday % 7],
                 tm.monthday, mn[tm.month % 12]);
    }

    if (strcmp(hb, banner_hora_txt) != 0)
    {
        strncpy(banner_hora_txt, hb, sizeof banner_hora_txt - 1);
        banner_hora_txt[sizeof banner_hora_txt - 1] = '\0';
        if (banner_hora) lv_label_set_text(banner_hora, hb);
    }
    if (strcmp(fb, banner_fecha_txt) != 0)
    {
        strncpy(banner_fecha_txt, fb, sizeof banner_fecha_txt - 1);
        banner_fecha_txt[sizeof banner_fecha_txt - 1] = '\0';
        if (banner_fecha) lv_label_set_text(banner_fecha, fb);
    }

    {
        ulong up = (ulong)clktime;
        if (up >= 86400UL)
            snprintf(ub, sizeof ub, "%lud %02lu:%02lu",
                     up / 86400UL, (up / 3600UL) % 24UL, (up / 60UL) % 60UL);
        else
            snprintf(ub, sizeof ub, "%lu:%02lu:%02lu",
                     up / 3600UL, (up / 60UL) % 60UL, up % 60UL);
        if (strcmp(ub, banner_uptime_txt) != 0)
        {
            strncpy(banner_uptime_txt, ub, sizeof banner_uptime_txt - 1);
            banner_uptime_txt[sizeof banner_uptime_txt - 1] = '\0';
            if (banner_uptime) lv_label_set_text(banner_uptime, ub);
        }
    }
}


 
static void banner_reloj_tick(lv_timer_t *t)
{
    (void)t;
    red_hora_poll();
    banner_reloj_actualizar();
}

/* ---- Status bar (header 34px) ---- */
static void crear_statusbar(lv_obj_t *parent)
{
    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_set_size(bar, 320, 34);
    despojar(bar);
    /* background: linear-gradient(180deg, rgba(255,255,255,.06), 0) */
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x1c2740UL), 0);
    lv_obj_set_style_bg_grad_color(bar, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_bg_grad_dir(bar, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x1f2b3fUL), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);

    /* Hora de la red + fecha en dos lineas. */
    banner_hora = lbl(bar, 10, 1, "--:-- --", C_TEXT, &lv_font_montserrat_14);
    banner_fecha = lbl(bar, 10, 18, "-- ---", C_MUTED, &lv_font_unscii_8);

    /* Tiempo desde el arranque: "UP" + contador. */
    lbl(bar, 92, 12, "UP", 0x8fa3c8UL, &lv_font_unscii_8);
    banner_uptime = lbl(bar, 112, 12, "0:00:00", 0x8fa3c8UL,
                        &lv_font_unscii_8);
    lv_obj_set_width(banner_uptime, 64);
    lv_obj_set_style_text_align(banner_uptime, LV_TEXT_ALIGN_RIGHT, 0);

    /* pill Wi-Fi */
    lv_obj_t *wifi = lv_obj_create(bar);
    despojar(wifi);
    lv_obj_set_pos(wifi, 180, 7);
    lv_obj_set_size(wifi, 64, 20);
    lv_obj_set_style_radius(wifi, 999, 0);
    lv_obj_set_style_bg_color(wifi, lv_color_hex(0x20304aUL), 0);
    /* Los LV_SYMBOL_* solo estan en montserrat; con unscii_8 no se dibujan. */
    lv_obj_t *wl = lbl(wifi, 0, 0, LV_SYMBOL_WIFI " --", C_ACCENT2,
                       &lv_font_montserrat_14);
    lv_obj_center(wl);
    wifi_pill = wl;                 /* el timer de wifi actualiza el texto */

    /* pill bateria (valor real del PMIC) */
    {
        int pct = leer_bateria();
        char buf[40];

        if (pct >= 0) bateria_pct = pct;
        lv_obj_t *bat = lv_obj_create(bar);
        despojar(bat);
        lv_obj_set_pos(bat, 248, 7);
        lv_obj_set_size(bat, 64, 20);
        lv_obj_set_style_radius(bat, 999, 0);
        lv_obj_set_style_bg_color(bat, lv_color_hex(0x20304aUL), 0);
        snprintf(buf, sizeof buf, "%s %d%%", bateria_icono(bateria_pct),
                 bateria_pct);
        bateria_pill_lbl = lbl(bat, 0, 0, buf, C_ACCENT2,
                               &lv_font_montserrat_14);
        lv_obj_center(bateria_pill_lbl);
    }
    (void)C_BATTERY;

    banner_reloj_actualizar();
}

/* ---- Una pagina de apps (4 columnas x 5 filas) ---- */
static void crear_pagina(lv_obj_t *parent, int idx,
                         const char *titulo, const char *hint)
{
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_set_pos(p, 0, 34);
    lv_obj_set_size(p, 320, 416);
    despojar(p);
    lv_obj_set_style_bg_opa(p, LV_OPA_TRANSP, 0);
    pages[idx] = p;

    /* .section-title: titulo a la izquierda, "Pagina N" a la derecha */
    lbl(p, 8, 4, titulo, C_MUTED, &lv_font_unscii_8);
    char pag[16];
    snprintf(pag, sizeof pag, "Pagina %d", idx + 1);
    lv_obj_t *np = lbl(p, 252, 4, pag, C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(np, 60);
    lv_obj_set_style_text_align(np, LV_TEXT_ALIGN_RIGHT, 0);

    int first = idx * 11;
    int count = first + 11 <= NAPPS ? 11 : NAPPS - first;

    for (int i = 0; i < count; i++)
    {
        int g = first + i;
        int col = i % 4, row = i / 4;
        int x = 7 + col * 78, y = 24 + row * 75;
        int color = g % NCOLORS;

        lv_obj_t *app = lv_btn_create(p);
        lv_obj_add_flag(app, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_set_pos(app, x, y);
        lv_obj_set_size(app, 72, 72);
        lv_obj_set_style_bg_color(app, lv_color_hex(0x09101eUL), 0);
        lv_obj_set_style_radius(app, 12, 0);
        lv_obj_set_style_border_color(app, lv_color_hex(0x1e2a40UL), 0);
        lv_obj_set_style_border_width(app, 1, 0);
        lv_obj_set_style_pad_all(app, 4, 0);
        lv_obj_add_event_cb(app, app_event, LV_EVENT_CLICKED,
                            (void *)ui_app_name(g));

        /* .icon: degradado de 135deg simulado con gradiente vertical */
        lv_obj_t *ic = lv_obj_create(app);
        lv_obj_set_size(ic, 30, 30);
        lv_obj_align(ic, LV_ALIGN_TOP_MID, 0, 0);
        despojar(ic);
        lv_obj_set_style_bg_color(ic, lv_color_hex(icon_dark[color]), 0);
        lv_obj_set_style_bg_grad_color(ic, lv_color_hex(icon_light[color]), 0);
        lv_obj_set_style_bg_grad_dir(ic, LV_GRAD_DIR_VER, 0);
        lv_obj_set_style_radius(ic, 9, 0);
        lv_obj_t *is = lbl(ic, 0, 0, ui_app_icon(g), C_TEXT,
                           &lv_font_montserrat_14);
        lv_obj_center(is);

        /* .label: ancho fijo + ellipsis, nunca se sale del cuadrito */
        lv_obj_t *lb = lv_label_create(app);
        lv_obj_set_width(lb, 64);
        lv_obj_align(lb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_label_set_text(lb, ui_app_name(g));
        lv_label_set_long_mode(lb, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_font(lb, &lv_font_unscii_8, 0);
        lv_obj_set_style_text_color(lb, lv_color_hex(0xd9e7ffUL), 0);
        lv_obj_clear_flag(lb, LV_OBJ_FLAG_CLICKABLE);
    }

    /* .hint-bar (abajo, dentro de la pagina) */
    lv_obj_t *h = lbl(p, 8, 398, hint, 0x66748fUL, &lv_font_unscii_8);
    lv_obj_set_width(h, 304);
    lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);

    if (idx != 0) lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
}

/* ---- Drawer de widgets ---- */
static lv_obj_t *widget(lv_obj_t *padre, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(padre);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    despojar(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(C_CARD), 0);
    lv_obj_set_style_radius(o, 12, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(C_CARD_BD), 0);
    lv_obj_set_style_pad_all(o, 8, 0);
    return o;
}

/* Devuelve el relleno (o NULL) para que quien lo necesite pueda actualizarlo
 * sin volver a crear la barra.  El relleno se crea siempre, aunque el
 * porcentaje sea 0, y se oculta: asi el timer de bateria no tiene que crear
 * ni destruir objetos desde la hebra de LVGL. */
static lv_obj_t *barra(lv_obj_t *padre, int x, int y, int w, int h,
                       uint32_t fondo, uint32_t relleno, int pct)
{
    lv_obj_t *b = lv_obj_create(padre);
    lv_obj_t *f;
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    despojar(b);
    lv_obj_set_style_bg_color(b, lv_color_hex(fondo), 0);
    lv_obj_set_style_radius(b, 999, 0);

    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;

    f = lv_obj_create(b);
    lv_obj_set_pos(f, 0, 0);
    lv_obj_set_size(f, (w * pct) / 100, h);
    despojar(f);
    lv_obj_set_style_bg_color(f, lv_color_hex(relleno), 0);
    lv_obj_set_style_bg_grad_color(f, lv_color_hex(0x34d399UL), 0);
    lv_obj_set_style_bg_grad_dir(f, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_radius(f, 999, 0);
    if (pct == 0) lv_obj_add_flag(f, LV_OBJ_FLAG_HIDDEN);
    return f;
}

static void quick_item(lv_obj_t *padre, int x, int y, const char *nombre,
                       const char *valor, uint32_t color)
{
    lv_obj_t *q = lv_obj_create(padre);
    lv_obj_set_pos(q, x, y);
    lv_obj_set_size(q, 118, 26);
    despojar(q);
    lv_obj_set_style_bg_color(q, lv_color_hex(0x1b2a42UL), 0);
    lv_obj_set_style_radius(q, 10, 0);
    lv_obj_set_style_pad_all(q, 5, 0);
    lbl(q, 0, 1, nombre, C_MUTED, &lv_font_unscii_8);
    lbl(q, 0, 12, valor, color, &lv_font_montserrat_14);
}

static void crear_drawer(lv_obj_t *parent)
{
    /* .overlay */
    overlay = lv_obj_create(parent);
    lv_obj_set_pos(overlay, 0, 34);
    lv_obj_set_size(overlay, 320, 446);
    despojar(overlay);
    lv_obj_set_style_bg_color(overlay, lv_color_hex(0x02060eUL), 0);
    lv_obj_set_style_bg_opa(overlay, 160, 0);
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(overlay, drawer_event, LV_EVENT_CLICKED, (void *)0);

    /* .drawer: linear-gradient(180deg,#132033,#0f1828) */
    drawer = lv_obj_create(parent);
    lv_obj_set_pos(drawer, 0, 34);
    lv_obj_set_size(drawer, 272, 446);
    despojar(drawer);
    lv_obj_set_style_bg_color(drawer, lv_color_hex(0x132033UL), 0);
    lv_obj_set_style_bg_grad_color(drawer, lv_color_hex(C_PANELBG), 0);
    lv_obj_set_style_bg_grad_dir(drawer, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_pad_all(drawer, 10, 0);
    lv_obj_add_flag(drawer, LV_OBJ_FLAG_HIDDEN);

    /* .drawer-header */
    lbl(drawer, 0, 0, "Panel de widgets", C_TEXT, &lv_font_montserrat_14);
    lv_obj_t *close = lv_btn_create(drawer);
    lv_obj_set_pos(close, 192, -4);
    lv_obj_set_size(close, 60, 22);
    lv_obj_set_style_radius(close, 999, 0);
    lv_obj_set_style_bg_color(close, lv_color_hex(0x20304aUL), 0);
    lv_obj_add_event_cb(close, drawer_event, LV_EVENT_CLICKED, (void *)0);
    lv_obj_t *cl = lbl(close, 0, 0, "Cerrar", C_MUTED, &lv_font_unscii_8);
    lv_obj_center(cl);

    /* fila Wi-Fi / Bateria */
    lv_obj_t *w = widget(drawer, 0, 30, 118, 80);
    lbl(w, 0, 0, "Wi-Fi", C_MUTED, &lv_font_unscii_8);
    wifi_state = lbl(w, 0, 14, "Sin enlace", C_TEXT, &lv_font_montserrat_14);
    wifi_ip_lbl = lbl(w, 0, 34, "IP: sin red", C_MUTED, &lv_font_unscii_8);
    static const int altos[] = { 4, 7, 10, 13 };
    for (int i = 0; i < 4; i++)
    {
        lv_obj_t *bar = lv_obj_create(w);
        lv_obj_set_pos(bar, i * 5, 62 - altos[i]);
        lv_obj_set_size(bar, 3, altos[i]);
        despojar(bar);
        lv_obj_set_style_bg_color(bar, lv_color_hex(0x384559UL), 0);
        lv_obj_set_style_radius(bar, 2, 0);
        wifi_bars[i] = bar;
    }

    lv_obj_t *b = widget(drawer, 134, 30, 118, 80);
    lbl(b, 0, 0, "Bateria", C_MUTED, &lv_font_unscii_8);
    char tmp[24];
    snprintf(tmp, sizeof tmp, "%d%%", bateria_pct);
    bateria_drawer_lbl = lbl(b, 0, 14, tmp, C_TEXT, &lv_font_montserrat_14);
    lbl(b, 0, 34, "2 h 35 min restantes", C_MUTED, &lv_font_unscii_8);
    bateria_bar_fill = barra(b, 0, 62, BATERIA_BAR_W, 10, 0x253349UL,
                             C_ACCENT2, bateria_pct);

    /* .now-playing */
    lv_obj_t *np = widget(drawer, 0, 116, 252, 60);
    lv_obj_t *cover = lv_obj_create(np);
    lv_obj_set_pos(cover, 0, 0);
    lv_obj_set_size(cover, 42, 42);
    despojar(cover);
    lv_obj_set_style_radius(cover, 10, 0);
    lv_obj_set_style_bg_color(cover, lv_color_hex(0x60a5faUL), 0);
    lv_obj_set_style_bg_grad_color(cover, lv_color_hex(0xa78bfaUL), 0);
    lv_obj_set_style_bg_grad_dir(cover, LV_GRAD_DIR_VER, 0);
    lv_obj_t *nota = lbl(cover, 0, 0, LV_SYMBOL_AUDIO, 0xFFFFFFUL,
                         &lv_font_montserrat_18);
    lv_obj_center(nota);
    lbl(np, 52, 0, "Lofi Focus Mix", C_TEXT, &lv_font_montserrat_14);
    lv_obj_t *sub = lbl(np, 52, 20, "Reproductor - 01:23 / 03:02",
                        C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(sub, 190);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
    barra(np, 52, 42, 190, 4, 0x253349UL, C_ACCENT, 45);

    /* .panel Accesos rapidos */
    lv_obj_t *q = widget(drawer, 0, 182, 252, 120);
    lbl(q, 0, 0, "Accesos rapidos", C_MUTED, &lv_font_unscii_8);
    lv_obj_t *ctrl = lbl(q, 186, 0, "Controles", C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(ctrl, 58);
    lv_obj_set_style_text_align(ctrl, LV_TEXT_ALIGN_RIGHT, 0);
    quick_item(q, 0, 16, "Brillo", "70%", C_TEXT);
    quick_item(q, 126, 16, "Volumen", "45%", C_TEXT);
    quick_item(q, 0, 46, "Bluetooth", "Activo", C_ACCENT2);
    quick_item(q, 126, 46, "Modo avion", "Apagado", C_MUTED);
    quick_item(q, 0, 76, "Linterna", "Apagada", C_MUTED);
    quick_item(q, 126, 76, "Hotspot", "Apagado", C_MUTED);

    /* .panel Dispositivo */
    lv_obj_t *d = widget(drawer, 0, 308, 252, 108);
    lbl(d, 0, 0, "Dispositivo", C_MUTED, &lv_font_unscii_8);
    lv_obj_t *chip = lbl(d, 186, 0, "ST7796", C_MUTED, &lv_font_unscii_8);
    lv_obj_set_width(chip, 58);
    lv_obj_set_style_text_align(chip, LV_TEXT_ALIGN_RIGHT, 0);
    quick_item(d, 0, 16, "Pantalla", "320x480", C_TEXT);
    quick_item(d, 126, 16, "Orientacion", "Vertical", C_TEXT);
    quick_item(d, 0, 46, "RAM", "38%", C_ACCENT2);
    quick_item(d, 126, 46, "Almacen", "12.4 GB libres", C_TEXT);

    /* tirador .drawer-handle con "WIDGETS" vertical */
    lv_obj_t *handle = lv_btn_create(parent);
    lv_obj_set_pos(handle, 0, 60);
    lv_obj_set_size(handle, 18, 90);
    lv_obj_set_style_radius(handle, 8, 0);
    lv_obj_set_style_bg_color(handle, lv_color_hex(0x20304aUL), 0);
    lv_obj_add_event_cb(handle, drawer_event, LV_EVENT_CLICKED, (void *)1);
    lv_obj_t *ht = lbl(handle, 0, 0, "W\nI\nD\nG\nE\nT\nS", C_MUTED,
                       &lv_font_unscii_8);
    lv_obj_center(ht);
    lv_obj_set_style_text_align(ht, LV_TEXT_ALIGN_CENTER, 0);
}

/* ---- footer: 3 dots con halo ---- */
static void crear_footer(lv_obj_t *parent)
{
    lv_obj_t *f = lv_obj_create(parent);
    lv_obj_set_pos(f, 0, 450);
    lv_obj_set_size(f, 320, 30);
    despojar(f);
    lv_obj_set_style_bg_color(f, lv_color_hex(0x0a101cUL), 0);
    lv_obj_set_style_flex_flow(f, LV_FLEX_FLOW_ROW, 0);
    lv_obj_set_flex_align(f, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(f, 8, 0);

    for (int i = 0; i < 3; i++)
    {
        dot_halo[i] = lv_obj_create(f);
        lv_obj_set_size(dot_halo[i], 26, 18);
        despojar(dot_halo[i]);
        lv_obj_set_style_radius(dot_halo[i], 999, 0);
        lv_obj_set_style_bg_color(dot_halo[i], lv_color_hex(C_ACCENT), 0);
        lv_obj_set_style_bg_opa(dot_halo[i], (i == 0) ? 70 : 0, 0);

        dots[i] = lv_btn_create(dot_halo[i]);
        lv_obj_set_size(dots[i], (i == 0) ? 22 : 8, 8);
        lv_obj_set_style_radius(dots[i], (i == 0) ? 999 : 8, 0);
        lv_obj_set_style_bg_color(dots[i],
            lv_color_hex((i == 0) ? C_ACCENT : 0x384559UL), 0);
        lv_obj_set_style_border_width(dots[i], 0, 0);
        lv_obj_center(dots[i]);
        lv_obj_add_event_cb(dots[i], dot_event, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }
}

static void aplicar_timeout_inicio(void)
{
    void *f;
    char buf[16];
    int n = 0, i = 0, v = 2, dev;
    uint32 ms;

    if (fs_mounted())
    {
        f = fl_fopen("/screen.txt", "r");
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
            while (buf[i] >= '0' && buf[i] <= '9') { v = v * 10 + (buf[i] - '0'); i++; }
        }
    }
    /* 0 = nunca; 1..120 = minutos */
    if (v < 0) v = 2;
    if (v > 120) v = 120;
    ms = (v == 0) ? 0U : (uint32)v * 60U * 1000U;

    dev = getdev("LVGL0");
    if (!isbaddev(dev))
        control(dev, LVGL_CTRL_IDLE, (long)ms, 0);
}

thread ui_dashboard_task(void)
{
    aplicar_timeout_inicio();

    /* Una instancia LVGL: lvglTask sostiene el lock.  Sin lvgl_lock. */
    scr = lv_obj_create(NULL);
    lv_obj_set_size(scr, 320, 480);
    despojar(scr);
    /* background: dos radial-gradient + linear-gradient(180deg,#121b2f,#0b1220) */
    lv_obj_set_style_bg_color(scr, lv_color_hex(C_BG2), 0);
    lv_obj_set_style_bg_grad_color(scr, lv_color_hex(C_BG), 0);
    lv_obj_set_style_bg_grad_dir(scr, LV_GRAD_DIR_VER, 0);
    brillo(scr, -70, -90, 0x1c3158UL);
    brillo(scr, 210, 320, 0x12324dUL);

    crear_statusbar(scr);
    crear_pagina(scr, 0, "","");
    crear_pagina(scr, 1, "","");
    crear_pagina(scr, 2, "","");
    crear_drawer(scr);
    crear_footer(scr);
    n_paginas = (NAPPS + 10) / 11;
    if (n_paginas < 1) n_paginas = 1;
    if (n_paginas > 3) n_paginas = 3;
    for (int i = n_paginas; i < 3; i++)
    {
        if (pages[i]) lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        if (dot_halo[i]) lv_obj_add_flag(dot_halo[i], LV_OBJ_FLAG_HIDDEN);
    }
    pagina_actual = 0;

    /* Swipe sobre el screen: los eventos de los botones burbujean hasta aqui. */
    lv_obj_add_event_cb(scr, swipe_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(scr, swipe_event, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(scr, swipe_event, LV_EVENT_RELEASED, NULL);

    /* Primera lectura del RSSI en el primer disparo, para no retrasar el
     * arranque con la RPC al C6 (puede tardar ~1 s). */
    wifi_rssi_tick = millis() - 15000UL;
    lv_timer_create(wifi_timer, 1000, NULL);
    lv_timer_create(bateria_timer, 5000, NULL);
    red_hora_iniciar();
    lv_timer_create(banner_reloj_tick, 1000, NULL);

    lv_scr_load(scr);
    BOOT_INFO("ui: dashboard listo (%d paginas x %d apps, drawer, dots)\r\n", n_paginas, NAPPS);

    for (;;)
    {
        sleep(1000);
    }
    return OK;
}
