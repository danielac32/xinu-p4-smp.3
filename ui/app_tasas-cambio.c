/* app_tasas-cambio.c — tasas VE y calculadora (HTTPS real desde Xinu).
 *
 * Diseno de tasas-cambio-maqueta.html.  El campo de monto usa el patron de
 * teclado de app_notas.c / app_wifi-redes.c: lv_textarea + lv_keyboard,
 * oculto hasta que se toca el campo.  La tarea de red senala http_done y
 * un lv_timer aplica los valores y vuelve a consultar cada 60 s.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include <interrupt.h>
#include <thread.h>
#include <timer.h>
#include "lvgl/lvgl.h"
#include "tls_client.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define COL_FONDO 0x0B0E11UL
#define COL_CARD  0x1E2329UL
#define COL_INNER 0x141920UL
#define COL_TEXTO 0xEAECEFUL
#define COL_MUTED 0x848E9CUL
#define COL_YELL  0xF0B90BUL
#define COL_GREEN 0x0ECB81UL
#define COL_RED   0xF6465DUL
#define COL_LINE  0x2B3139UL

#define N_WID 4
static const char *CUR_NOM[]  = { "USD", "EUR", "USDT", "PAR" };
static const char *RATE_TAG[] = { "BCV", "BCV", "PAR", "USDT" };
static const char *RATE_SUB[] = { "Dolar Oficial", "Euro Oficial",
                                  "Paralelo", "Best Buy" };

typedef struct
{
    lv_obj_t *v;
    lv_obj_t *estado;
    lv_obj_t *precio[N_WID];
    lv_obj_t *sel[N_WID];
    lv_obj_t *dir[2];
    lv_obj_t *monto;                /* lv_textarea */
    lv_obj_t *kb;                   /* lv_keyboard */
    lv_obj_t *res;
    lv_obj_t *rate;
    lv_obj_t *in_lbl;
    lv_obj_t *input_cur;            /* divisa junto al campo (USD/VES) */
    lv_obj_t *res_lbl;
    double valores[N_WID];
    int cur;
    int dir_act;
    char monto_txt[24];
    int busy;
    volatile int http_done;
    uint32_t last_refresh;
    tid_typ worker;
    lv_timer_t *tm;
} tasas_ui;

static tasas_ui *T;

/* es-VE: 1.009,07 */
static void fmt_num(char *b, int n, double v, int dec)
{
    char ent[24];
    long ip = (long)v;
    int len, i, j = 0, mult, frac;

    snprintf(ent, sizeof(ent), "%ld", ip);
    len = (int)strlen(ent);
    for (i = 0; i < len && j < n - 1; i++)
    {
        if (i > 0 && ((len - i) % 3) == 0) b[j++] = '.';
        b[j++] = ent[i];
    }
    if (dec > 0 && j < n - 5)
    {
        mult = (dec == 4) ? 10000 : 100;
        frac = (int)((v - (double)ip) * (double)mult + 0.5);
        if (frac >= mult) { frac = 0; ip++; }
        b[j++] = ',';
        if (dec == 4)
        {
            b[j++] = (char)('0' + (frac / 1000) % 10);
            b[j++] = (char)('0' + (frac / 100) % 10);
        }
        b[j++] = (char)('0' + (frac / 10) % 10);
        b[j++] = (char)('0' + frac % 10);
    }
    b[j] = '\0';
}

static void set_dir(tasas_ui *s, int d)
{
    int i;
    if (s == NULL) return;
    s->dir_act = d;
    for (i = 0; i < 2; i++)
        if (s->dir[i] != NULL)
            lv_obj_set_style_bg_color(s->dir[i],
                lv_color_hex(i == d ? 0x1C3A31UL : COL_INNER), 0);
}

static void calcular(tasas_ui *s)
{
    double amount = 0.0, rate, res;
    char b[96], v[48];
    int i;

    if (s == NULL) return;
    for (i = 0; s->monto_txt[i]; i++)
    {
        if (s->monto_txt[i] >= '0' && s->monto_txt[i] <= '9')
            amount = amount * 10.0 + (double)(s->monto_txt[i] - '0');
        else if (s->monto_txt[i] == '.')
        {
            double f = 0.1;
            i++;
            for (; s->monto_txt[i] && s->monto_txt[i] >= '0' &&
                   s->monto_txt[i] <= '9'; i++)
            {
                amount += (double)(s->monto_txt[i] - '0') * f;
                f *= 0.1;
            }
            break;
        }
    }

    rate = s->valores[s->cur];
    {
        const char *sym = (s->cur == 3) ? "USD" : CUR_NOM[s->cur];
        lv_label_set_text(s->input_cur, s->dir_act == 0 ? sym : "VES");
    }
    if (s->dir_act == 0)
    {
        res = amount * rate;
        snprintf(b, sizeof b, "Monto en %s",
                 s->cur == 3 ? "USD Paralelo" : CUR_NOM[s->cur]);
        lv_label_set_text(s->in_lbl, b);
        lv_label_set_text(s->res_lbl, "Resultado en Bolivares (VES)");
        fmt_num(v, sizeof v, res, 2);
        snprintf(b, sizeof b, "Bs %s", v);
        lv_label_set_text(s->res, b);
    }
    else
    {
        res = rate ? amount / rate : 0.0;
        lv_label_set_text(s->in_lbl, "Monto en Bolivares");
        snprintf(b, sizeof b, "Resultado en %s",
                 s->cur == 3 ? "USD" : CUR_NOM[s->cur]);
        lv_label_set_text(s->res_lbl, b);
        fmt_num(v, sizeof v, res, 4);
        snprintf(b, sizeof b, "%s %s", v,
                 s->cur == 3 ? "USD" : CUR_NOM[s->cur]);
        lv_label_set_text(s->res, b);
    }

    fmt_num(v, sizeof v, rate, 2);
    snprintf(b, sizeof b, "1 %s = %s VES",
             s->cur == 3 ? "USD (Paralelo)" : CUR_NOM[s->cur], v);
    lv_label_set_text(s->rate, b);
}

/* ---- tarea HTTP: nunca toca LVGL, solo senala al terminar ---- */
static thread tasas_worker(void *arg)
{
    static const char hosts[4][32] = {
        "ve.dolarapi.com", "ve.dolarapi.com", "ve.dolarapi.com", "www.usdt.com.ve"
    };
    static const char paths[4][48] = {
        "/v1/dolares/oficial", "/v1/euros/oficial",
        "/v1/dolares/paralelo", "/api/v1/rates/current"
    };
    char resp[2048];
    double vals[4] = { 0.0, 0.0, 0.0, 0.0 };
    int ok = 1, i;
    const char *best;

    (void)arg;
    for (i = 0; i < N_WID; i++)
    {
        if (xinu_https_get(hosts[i], paths[i], resp,
                           (int)sizeof(resp)) != OK)
        {
            ok = 0;
            continue;
        }
        if (i < 3)
            vals[i] = tls_json_number(resp, "promedio");
        else
        {
            best = strstr(resp, "\"best\"");
            if (best != NULL)
                vals[3] = tls_json_number(best, "buy_rate");
            if (vals[3] <= 0.0)
                vals[3] = tls_json_number(resp, "sell_rate");
        }
    }
    printf("[tasas] ok=%d uds=%d.%02d eur=%d.%02d par=%d.%02d "
           "usdt=%d.%02d\r\n", ok,
           (int)vals[0], (int)((vals[0]-(int)vals[0])*100),
           (int)vals[1], (int)((vals[1]-(int)vals[1])*100),
           (int)vals[2], (int)((vals[2]-(int)vals[2])*100),
           (int)vals[3], (int)((vals[3]-(int)vals[3])*100));
    /* Publicar bajo BKL: el timer corre en otro core. */
    {
        extern volatile int tasas_http_ok;
        irqmask im = disable();
        tasas_http_ok = ok;
        if (T != NULL)
        {
            for (i = 0; i < N_WID; i++)
                if (vals[i] > 0.0) T->valores[i] = vals[i];
            T->busy = 0;
            T->http_done = 1;
        }
        restore(im);
    }
    return OK;
}

volatile int tasas_http_ok = 0;

static void refrescar(tasas_ui *s)
{
    if (s == NULL) return;
    {
        irqmask im = disable();
        if (s->busy) { restore(im); return; }
        s->busy = 1;
        s->http_done = 0;
        s->last_refresh = millis();
        restore(im);
    }
    lv_label_set_text(s->estado, "Actualizando...");
    s->worker = create(tasas_worker, 16384, INITPRIO, "tasas-http", 0);
    if ((int)s->worker == SYSERR)
    {
        s->busy = 0;
        lv_label_set_text(s->estado, "Sin datos");
        return;
    }
    ready(s->worker, RESCHED_YES);
}

static void tick(lv_timer_t *tm)
{
    tasas_ui *s = (tasas_ui *)tm->user_data;
    char b[48];
    int i;

    if (s == NULL) return;

    {
        double local[N_WID];
        int done = 0;
        irqmask im = disable();
        if (s->http_done)
        {
            s->http_done = 0;
            for (i = 0; i < N_WID; i++) local[i] = s->valores[i];
            done = 1;
        }
        restore(im);
        if (done)
        {
            for (i = 0; i < N_WID; i++)
            {
                fmt_num(b, sizeof b, local[i], 2);
                lv_label_set_text(s->precio[i], b);
            }
            /* Solo se muestra estado mientras actualiza. */
            lv_label_set_text(s->estado, "");
            calcular(s);
        }
    }

    /* autorefresco: el propio lv_timer, sin salir de la app */
    {
        int busy;
        uint32_t last;
        irqmask im = disable();
        busy = s->busy;
        last = s->last_refresh;
        restore(im);
        if (!busy && (uint32_t)(millis() - last) >= 15000UL)
            refrescar(s);
    }
}

/* ---- eventos ---- */
static void ev_cambiar_cur(lv_event_t *e)
{
    tasas_ui *s = (tasas_ui *)lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    int idx = (int)(intptr_t)lv_obj_get_user_data(target);
    int i;

    if (s == NULL || idx < 0 || idx >= N_WID) return;
    s->cur = idx;
    for (i = 0; i < N_WID; i++)
        lv_obj_set_style_bg_color(s->sel[i],
            lv_color_hex(i == idx ? 0x3A3320UL : COL_INNER), 0);
    calcular(s);
}

static void ev_dir(lv_event_t *e)
{
    tasas_ui *s = (tasas_ui *)lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    int idx = (int)(intptr_t)lv_obj_get_user_data(target);

    if (idx == 0 || idx == 1)
    {
        set_dir(s, idx);
        calcular(s);
    }
}

static void ev_swap(lv_event_t *e)
{
    tasas_ui *s = (tasas_ui *)lv_event_get_user_data(e);
    set_dir(s, s->dir_act ? 0 : 1);
    calcular(s);
}

/* Patron notas/wifi: el teclado escribe en el textarea y VALUE_CHANGED
 * dispara el recalculo. */
static void ev_text(lv_event_t *e)
{
    tasas_ui *s = (tasas_ui *)lv_event_get_user_data(e);
    const char *t;
    int n;

    if (s == NULL || s->monto == NULL) return;
    t = lv_textarea_get_text(s->monto);
    n = (int)strlen(t);
    if (n > (int)sizeof(s->monto_txt) - 1)
        n = (int)sizeof(s->monto_txt) - 1;
    memcpy(s->monto_txt, t, (uint)n);
    s->monto_txt[n] = '\0';
    calcular(s);
}

static void ev_teclado(lv_event_t *e)
{
    tasas_ui *s = (tasas_ui *)lv_event_get_user_data(e);
    if (s == NULL || s->kb == NULL) return;
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
}

static void ev_monto_foco(lv_event_t *e)
{
    tasas_ui *s = (tasas_ui *)lv_event_get_user_data(e);
    if (s == NULL || s->kb == NULL) return;
    lv_obj_clear_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
    lv_keyboard_set_textarea(s->kb, s->monto);
}

static void borrar(lv_event_t *e)
{
    tasas_ui *s = (tasas_ui *)lv_event_get_user_data(e);
    if (s == NULL) return;
    if (s->tm) lv_timer_del(s->tm);
    if (T == s) T = NULL;
    psram_free(s);
}

static lv_obj_t *rect(lv_obj_t *parent, int x, int y, int w, int h,
                      uint32_t color)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_border_color(o, lv_color_hex(COL_LINE), 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_radius(o, 10, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *lbl(lv_obj_t *p, int x, int y, const char *t,
                     uint32_t color, const lv_font_t *f)
{
    lv_obj_t *o = lv_label_create(p);
    lv_label_set_text(o, t);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_text_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(o, f, 0);
    return o;
}

lv_obj_t *app_tasas_cambio(lv_obj_t *parent)
{
    tasas_ui *s;
    int i;

    s = (tasas_ui *)psram_calloc(1, sizeof(tasas_ui));
    if (s == NULL) return NULL;
    T = s;
    s->cur = 0;
    s->dir_act = 0;
    strcpy(s->monto_txt, "1");
    s->valores[0] = 918.7662;
    s->valores[1] = 1009.0717;
    s->valores[2] = 1097.9469;
    s->valores[3] = 1101.258;

    s->v = lv_obj_create(parent);
    lv_obj_set_size(s->v, 320, 480);
    lv_obj_set_style_bg_color(s->v, lv_color_hex(COL_FONDO), 0);
    lv_obj_set_style_pad_all(s->v, 0, 0);
    lv_obj_clear_flag(s->v, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s->v, LV_OBJ_FLAG_EVENT_BUBBLE);

    /* barra */
    lbl(s->v, 10, 8, "Tasas VE", COL_YELL, &lv_font_montserrat_14);
    s->estado = lbl(s->v, 196, 4, "", COL_MUTED,
                    &lv_font_unscii_8);

    /* 4 tarjetas */
    for (i = 0; i < N_WID; i++)
    {
        int x = 6 + (i % 2) * 156;
        int y = 32 + (i / 2) * 54;
        uint32_t tagcol = (i == 0) ? COL_YELL :
                          (i == 2) ? COL_RED : COL_GREEN;

        rect(s->v, x, y, 152, 50, COL_CARD);
        lbl(s->v, x + 5, y + 3, i == 0 ? "USD / VES" : i == 1 ? "EUR / VES" :
                    i == 2 ? "USD / VES" : "USDT / VES",
            COL_MUTED, &lv_font_unscii_8);
        lbl(s->v, x + 100, y + 3, RATE_TAG[i], tagcol, &lv_font_unscii_8);
        s->precio[i] = lbl(s->v, x + 5, y + 16, "-", COL_TEXTO,
                           &lv_font_montserrat_14);
        lbl(s->v, x + 5, y + 35, RATE_SUB[i], COL_MUTED, &lv_font_unscii_8);
    }

    /* calculadora */
    lbl(s->v, 8, 146, "Calculadora de conversion", COL_TEXTO,
        &lv_font_montserrat_14);
    lbl(s->v, 214, 150, "VES <> Divisa", COL_MUTED, &lv_font_unscii_8);

    s->dir[0] = rect(s->v, 6, 168, 152, 26, COL_INNER);
    s->dir[1] = rect(s->v, 162, 168, 152, 26, COL_INNER);
    lv_obj_add_flag(s->dir[0], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(s->dir[1], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(s->dir[0], (void *)0);
    lv_obj_set_user_data(s->dir[1], (void *)1);
    lbl(s->v, 18, 173, "Divisa -> Bs", COL_MUTED, &lv_font_unscii_8);
    lbl(s->v, 174, 173, "Bs -> Divisa", COL_MUTED, &lv_font_unscii_8);
    lv_obj_add_event_cb(s->dir[0], ev_dir, LV_EVENT_CLICKED, s);
    lv_obj_add_event_cb(s->dir[1], ev_dir, LV_EVENT_CLICKED, s);
    set_dir(s, 0);

    for (i = 0; i < N_WID; i++)
    {
        int x = 6 + i * 78;
        s->sel[i] = rect(s->v, x, 200, 72, 24, COL_INNER);
        lv_obj_add_flag(s->sel[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(s->sel[i], (void *)(intptr_t)i);
        lbl(s->v, x + 24, 205, CUR_NOM[i], COL_MUTED, &lv_font_unscii_8);
        lv_obj_add_event_cb(s->sel[i], ev_cambiar_cur, LV_EVENT_CLICKED, s);
    }
    lv_obj_set_style_bg_color(s->sel[0], lv_color_hex(0x3A3320UL), 0);

    s->in_lbl = lbl(s->v, 8, 232, "Monto en USD", COL_MUTED,
                   &lv_font_unscii_8);
    rect(s->v, 6, 248, 250, 38, COL_INNER);
    s->monto = lv_textarea_create(s->v);
    lv_obj_set_pos(s->monto, 14, 251);        /* centrado en el recuadro 6..256 */
    lv_obj_set_size(s->monto, 172, 32);
    lv_obj_set_style_pad_all(s->monto, 2, 0);
    lv_obj_set_style_border_width(s->monto, 0, 0);
    lv_textarea_set_align(s->monto, LV_TEXT_ALIGN_CENTER);
    lv_textarea_set_one_line(s->monto, true);
    lv_textarea_set_max_length(s->monto, 16);
    lv_textarea_set_text(s->monto, s->monto_txt);
    lv_obj_add_event_cb(s->monto, ev_text, LV_EVENT_VALUE_CHANGED, s);
    lv_obj_add_event_cb(s->monto, ev_monto_foco, LV_EVENT_FOCUSED, s);
    s->input_cur = lbl(s->v, 192, 258, CUR_NOM[0], COL_YELL,
                       &lv_font_montserrat_14);

    {
        lv_obj_t *sw = rect(s->v, 260, 248, 54, 38, COL_CARD);
        lv_obj_add_flag(sw, LV_OBJ_FLAG_CLICKABLE);
        /* la etiqueta va sobre s->v: coordinates absolutas, no relativas a sw */
        lbl(s->v, 272, 258, "<->", COL_YELL, &lv_font_unscii_8);
        lv_obj_add_event_cb(sw, ev_swap, LV_EVENT_CLICKED, s);
    }

    rect(s->v, 6, 298, 308, 132, COL_INNER);
    s->res_lbl = lbl(s->v, 14, 305, "Resultado en Bolivares (VES)",
                     COL_MUTED, &lv_font_unscii_8);
    s->res = lbl(s->v, 14, 324, "Bs 918,77", COL_GREEN,
                 &lv_font_montserrat_18);
    s->rate = lbl(s->v, 14, 380, "1 USD = 918,77 VES", COL_MUTED,
                  &lv_font_unscii_8);

    //lbl(s->v, 8, 458, "Fuentes: ve.dolarapi.com - usdt.com.ve", COL_MUTED,
     //   &lv_font_unscii_8);

    /* teclado, patron notas/wifi */
    s->kb = lv_keyboard_create(s->v);
    lv_obj_set_size(s->kb, 320, 170);
    lv_obj_align(s->kb, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_obj_set_style_text_font(s->kb, &lv_font_montserrat_14, LV_PART_ITEMS);
    lv_obj_set_style_text_font(s->kb, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_keyboard_set_mode(s->kb, LV_KEYBOARD_MODE_NUMBER);
    lv_keyboard_set_textarea(s->kb, s->monto);
    lv_obj_add_event_cb(s->kb, ev_teclado, LV_EVENT_READY, s);
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);

    lv_obj_add_event_cb(s->v, borrar, LV_EVENT_DELETE, s);
    s->tm = lv_timer_create(tick, 1000, s);
    refrescar(s);
    return s->v;
}
