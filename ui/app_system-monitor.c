/* =====================================================================
 * app_system-monitor.c — vista fiel a system-monitor.html.
 * La interfaz es la misma; TODOS los numeros salen del propio ESP32:
 *
 *   CPU      -> cpu_cycles[] / mtime64_public() con ventana de 1 s (xsh_ps).
 *   CPU 0/1  -> cpu_cycles[] / mtime64_public() por nucleo (xsh_ps).
 *   SRAM     -> memlist.length sobre [memheap, platform.maxaddr) (xsh_mem).
 *   PSRAM    -> psramlist.length sobre [psminheap, psmaxheap) (xsh_mem).
 *   BATERIA  -> /dev/power0 POWER_CTRL_PERCENT + POWER_CTRL_INFO (AXP2101).
 *   WI-FI    -> espethLinkIsUp(), netLookup("ETH0") y cada 15 s
 *               wifiSignalRead()/wifiSignalQuality() (RPC al C6).
 *   PROCESOS -> TODAS las tareas activas de thrtab[], ordenadas por CPU%
 *               real, dentro de una lista con scroll vertical.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <kernel.h>
#include <memory.h>
#include <platform.h>
#include <thread.h>
#include <power.h>
#include <device.h>
#include <timer.h>
#include <network.h>
#include <espeth.h>
#include <wifinet.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

/* Simbolos del kernel que no tienen cabecera publica (system/exports.c). */
extern int wifiSignalRead(int32 *rssi, uint32 *channel);
extern int wifiSignalQuality(int32 rssi);
extern volatile unsigned long long cpu_cycles[];
extern unsigned long long mtime64_public(void);

#define C_TOP    0x121B2FUL
#define C_BOT    0x0B1220UL
#define C_CARD   0x192335UL
#define C_CARD_BD 0x202B3AUL
#define C_TEXT   0xEAF2FFUL
#define C_MUTED  0x9FB3D1UL
#define C_BLUE   0x4DA3FFUL
#define C_PURPLE 0xA78BFAUL
#define C_ORANGE 0xFB923CUL
#define C_GREEN  0x34D399UL
#define C_INNER  0x131F34UL
#define C_TRACK  0x2B3546UL
#define C_LINE   0x202B3AUL
#define C_OK     0x6EE7B7UL
#define C_WARN   0xFCD34DUL

#define RS 64                       /* tamanio del canvas de cada anillo */
#define RSSI_CADA_MS 15000UL
#define PROC_POR_PAG 4              /* filas visibles; swipe horizontal pasa pagina */

typedef struct {
    int cpu, cpu0, cpu1;
    int sram, psram, bat, net;
    int rssi, enlace, tick, pausa;
    int power;                      /* descriptor de /dev/power0 */

    unsigned long long mt0;
    unsigned long long cyc0[NTHREAD];
    unsigned char st[NTHREAD];
    unsigned char home[NTHREAD];
    int pct[NTHREAD];

    ulong sram_total, sram_free, ps_total, ps_free;
    uint32_t rssi_tick;
    char ip[24];
    char ssid[WIFI_RED_SSID];
    int8_t carga;

    lv_obj_t *v;
    lv_obj_t *ring[4], *ringv[4], *sub[4];
    lv_obj_t *fill[4], *mval[4];
    lv_obj_t *proc_box, *proc_pag_lbl;
    lv_obj_t *proc_nombre[PROC_POR_PAG], *proc_cpu[PROC_POR_PAG];
    lv_obj_t *proc_ram[PROC_POR_PAG];
    int proc_ids[NTHREAD], proc_pc[NTHREAD], proc_n;
    int proc_pagina, proc_pags;
    void *ringbuf[4];
    lv_timer_t *tm;
} mon_state;
static mon_state *g_mon;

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
                     uint32_t c, const lv_font_t *f)
{
    lv_obj_t *l = lv_label_create(p);
    lv_clean(l);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    return l;
}

static lv_obj_t *card(lv_obj_t *p, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_clean(o);
    lv_obj_set_style_radius(o, 12, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(C_CARD), 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(C_CARD_BD), 0);
    return o;
}

static int clamp100(long v)
{
    if (v < 0) return 0;
    if (v > 100) return 100;
    return (int)v;
}

/* ---- CPU: ventana de 1 s, dos nucleos ---- */
static void medir_cpu(mon_state *m)
{
    unsigned long long mt1, delta, used, suma, c0, c1;
    unsigned long long cyc1[NTHREAD];
    irqmask im;
    int i;

    im = disable();
    mt1 = mtime64_public();
    for (i = 0; i < NTHREAD; i++)
    {
        cyc1[i] = cpu_cycles[i];
        m->st[i]   = (unsigned char)thrtab[i].state;
        m->home[i] = thrtab[i].cpu_home;
    }
    restore(im);

    if (m->mt0 && mt1 > m->mt0)
    {
        delta = mt1 - m->mt0;
        suma = c0 = c1 = 0;
        for (i = 0; i < NTHREAD; i++)
        {
            used = 0;
            if (m->st[i] != THRFREE && cyc1[i] >= m->cyc0[i])
                used = cyc1[i] - m->cyc0[i];
            if (used > delta) used = delta;
            m->pct[i] = (int)((used * 100ULL + delta / 2ULL) / delta);
            if (m->pct[i] > 100) m->pct[i] = 100;
            suma += used;
            if (m->home[i] == 0) c0 += used; else c1 += used;
        }
        m->cpu  = clamp100((long)((suma * 50ULL + delta / 2ULL) / delta));
        m->cpu0 = clamp100((long)((c0 * 100ULL + delta / 2ULL) / delta));
        m->cpu1 = clamp100((long)((c1 * 100ULL + delta / 2ULL) / delta));
    }
    m->mt0 = mt1;
    for (i = 0; i < NTHREAD; i++) m->cyc0[i] = cyc1[i];
}

/* ---- SRAM (heap L2MEM) y PSRAM ---- */
static void medir_mem(mon_state *m)
{
    m->sram_total = (ulong)platform.maxaddr - (ulong)memheap;
    m->sram_free  = (ulong)memlist.length;
    m->ps_total   = (ulong)psmaxheap - (ulong)psminheap;
    m->ps_free    = (ulong)psramlist.length;

    if (m->sram_free > m->sram_total) m->sram_free = m->sram_total;
    if (m->ps_free  > m->ps_total)  m->ps_free  = m->ps_total;
    m->sram = (m->sram_total) ? (int)(((m->sram_total - m->sram_free) * 100UL)
                                     / m->sram_total) : 0;
    m->psram = (m->ps_total) ? (int)(((m->ps_total - m->ps_free) * 100UL)
                                    / m->ps_total) : 0;
}

/* ---- Bateria ---- */
static void medir_bat(mon_state *m)
{
    power_info_t info;
    int v;

    if (m->power < 0) { m->bat = -1; return; }
    v = control(m->power, POWER_CTRL_PERCENT, 0, 0);
    m->bat = (v >= 0 && v <= 100) ? v : -1;
    m->carga = -1;
    if (OK == control(m->power, POWER_CTRL_INFO, (long)&info, 0))
        m->carga = (int8_t)info.charge;
}

/* ---- Red ---- */
static void medir_red(mon_state *m)
{
    struct netif *nif;
    int32_t rssi = 0;
    uint32_t canal = 0;

    m->enlace = espethLinkIsUp() ? 1 : 0;
    wifi_ssid_conectado(m->ssid, (int)sizeof(m->ssid));
    {
        static uint32_t dbg_mon;
        if ((uint32_t)(millis() - dbg_mon) >= 5000UL)
        {
            dbg_mon = millis();
            printf("[mon] SSID=%s IP=%s\r\n", m->ssid[0] ? m->ssid : "?", m->ip);
        }
    }
    nif = netLookup(getdev("ETH0"));
    if (NULL == nif) strcpy(m->ip, "sin red");
    else
    {
        netaddrsprintf(m->ip, &nif->ip);
        if (0 == strcmp(m->ip, "0.0.0.0") || 0 == strcmp(m->ip, "NULL") ||
            0 == strcmp(m->ip, "ERROR"))
            strcpy(m->ip, m->enlace ? "dhcp..." : "sin red");
    }
    if ((uint32_t)(millis() - m->rssi_tick) >= RSSI_CADA_MS)
    {
        m->rssi_tick = millis();
        if (m->enlace && OK == wifiSignalRead(&rssi, &canal))
            m->rssi = wifiSignalQuality(rssi);
        else
            m->rssi = m->enlace ? -1 : 0;
    }
    m->net = (m->rssi < 0) ? 0 : m->rssi;
}

/* ---- Procesos: TODAS las tareas activas, de 4 en 4 (paginas) ---- */
static void pintar_procs(mon_state *m)
{
    char nombres[NTHREAD][TNMLEN];
    char cpus[NTHREAD][8], rams[NTHREAD][16];
    char b[16];
    unsigned long pk;
    int base, idx, i, k;
    irqmask im;

    /* Copia de TODAS las tareas activas bajo BKL; LVGL se toca fuera. */
    im = disable();
    for (i = 0; i < m->proc_n; i++)
    {
        strlcpy(nombres[i], thrtab[m->proc_ids[i]].name, TNMLEN);
        snprintf(cpus[i], sizeof cpus[i], "%d%%", m->proc_pc[i]);
        pk = (unsigned long)thrtab[m->proc_ids[i]].stk_peak;
        if (pk < 1000UL)
            snprintf(rams[i], sizeof rams[i], "%luB", pk);
        else
            snprintf(rams[i], sizeof rams[i], "%lu.%luk", pk / 1000UL,
                     (pk % 1000UL) / 100UL);
    }
    restore(im);

    base = m->proc_pagina * PROC_POR_PAG;
    for (k = 0; k < PROC_POR_PAG; k++)
    {
        idx = base + k;
        if (idx >= m->proc_n)
        {
            lv_label_set_text(m->proc_nombre[k], "-");
            lv_label_set_text(m->proc_cpu[k], "-");
            lv_label_set_text(m->proc_ram[k], "-");
        }
        else
        {
            lv_label_set_text(m->proc_nombre[k], nombres[idx]);
            lv_label_set_text(m->proc_cpu[k], cpus[idx]);
            lv_label_set_text(m->proc_ram[k], rams[idx]);
        }
    }
    snprintf(b, sizeof b, "%d/%d", m->proc_pagina + 1, m->proc_pags);
    lv_label_set_text(m->proc_pag_lbl, b);
}

static void medir_procs(mon_state *m)
{
    int ids[NTHREAD], pc[NTHREAD];
    int n = 0, i, j, t;

    for (i = 0; i < NTHREAD; i++)
    {
        if (m->st[i] == THRFREE) continue;
        ids[n] = i; pc[n] = m->pct[i]; n++;
    }
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            if (pc[j] > pc[i] || (pc[j] == pc[i] && ids[j] < ids[i]))
            {
                t = pc[i]; pc[i] = pc[j]; pc[j] = t;
                t = ids[i]; ids[i] = ids[j]; ids[j] = t;
            }
    for (i = 0; i < n; i++)
    {
        m->proc_ids[i] = ids[i];
        m->proc_pc[i] = pc[i];
    }
    m->proc_n = n;
    m->proc_pags = (n + PROC_POR_PAG - 1) / PROC_POR_PAG;
    if (m->proc_pags < 1) m->proc_pags = 1;
    if (m->proc_pagina >= m->proc_pags) m->proc_pagina = m->proc_pags - 1;
    pintar_procs(m);
}

/* Swipe horizontal sobre la tarjeta: pasa de pagina.  El vertical lo deja
 * al detector de cierre de la vista, asi no se mezclan los dos gestos. */
static int pg_x0, pg_x1, pg_y0, pg_y1;
static void proc_page_event(lv_event_t *e)
{
    mon_state *m = g_mon;
    lv_indev_t *in;
    lv_point_t p;
    lv_event_code_t code = lv_event_get_code(e);
    int dx, dy, adx, ady;

    if (!m) return;
    in = lv_event_get_indev(e);
    if (!in) return;
    lv_indev_get_point(in, &p);
    if (code == LV_EVENT_PRESSED) { pg_x0 = pg_x1 = p.x; pg_y0 = pg_y1 = p.y; return; }
    if (code == LV_EVENT_PRESSING) { pg_x1 = p.x; pg_y1 = p.y; return; }
    if (code != LV_EVENT_RELEASED) return;
    pg_x1 = p.x; pg_y1 = p.y;
    dx = pg_x1 - pg_x0; dy = pg_y1 - pg_y0;
    adx = (dx < 0) ? -dx : dx; ady = (dy < 0) ? -dy : dy;
    if (adx < 45 || adx <= ady) return;
    if (dx > 0)
    {
        if (m->proc_pagina > 0) m->proc_pagina--;
    }
    else
    {
        if (m->proc_pagina < m->proc_pags - 1) m->proc_pagina++;
    }
    pintar_procs(m);
}

/* ---- anillo ---- */
static void ring_draw(mon_state *m, int i, int pct, uint32_t color)
{
    lv_draw_rect_dsc_t d;
    lv_draw_arc_dsc_t a;
    int sweep, ini;

    lv_canvas_fill_bg(m->ring[i], lv_color_hex(C_CARD), LV_OPA_COVER);
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.border_width = 0;
    d.shadow_width = 0;
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = lv_color_hex(C_TRACK);
    lv_canvas_draw_rect(m->ring[i], 4, 4, 56, 56, &d);
    d.bg_color = lv_color_hex(C_INNER);
    lv_canvas_draw_rect(m->ring[i], 10, 10, 44, 44, &d);

    if (pct < 0) pct = 0;
    sweep = (pct * 360) / 100;
    if (sweep > 359) sweep = 359;
    ini = 180 - sweep;
    while (ini < 0) ini += 360;
    lv_draw_arc_dsc_init(&a);
    a.color = lv_color_hex(color);
    a.width = 6;
    a.opa = LV_OPA_COVER;
    lv_canvas_draw_arc(m->ring[i], 32, 32, 25, ini, 180, &a);
}

static void refrescar(mon_state *m)
{
    static const uint32_t col[4] = { C_BLUE, C_PURPLE, C_ORANGE, C_GREEN };
    int ring_pct[4], res[4];
    int i;
    char b[32];

    ring_pct[0] = m->cpu;
    ring_pct[1] = m->sram;
    ring_pct[2] = m->cpu1;
    ring_pct[3] = m->bat;

    for (i = 0; i < 4; i++)
    {
        if (ring_pct[i] < 0) strcpy(b, "--");
        else snprintf(b, sizeof b, "%d%%", ring_pct[i]);
        lv_label_set_text(m->ringv[i], b);
        ring_draw(m, i, ring_pct[i], col[i]);
    }

    snprintf(b, sizeof b, "C0 %d%% C1 %d%%", m->cpu0, m->cpu1);
    lv_label_set_text(m->sub[0], b);
    snprintf(b, sizeof b, "%lu KB libres", m->sram_free / 1024UL);
    lv_label_set_text(m->sub[1], b);
    snprintf(b, sizeof b, "Nucleo 1 - %d%%", m->cpu1);
    lv_label_set_text(m->sub[2], b);
    if (m->bat < 0) strcpy(b, "PMIC sin datos");
    else if (m->carga == POWER_CHG_DONE || m->carga == POWER_CHG_FAST ||
             m->carga == POWER_CHG_ABSORB || m->carga == POWER_CHG_TRICKLE)
        snprintf(b, sizeof b, "%d%% - Cargando", m->bat);
    else snprintf(b, sizeof b, "%d%% - Bateria", m->bat);
    lv_label_set_text(m->sub[3], b);

    res[0] = m->cpu;
    res[1] = m->sram;
    res[2] = m->psram;
    res[3] = m->net;
    snprintf(b, sizeof b, "C0:%d C1:%d%%", m->cpu0, m->cpu1);
    lv_label_set_text(m->mval[0], b);
    snprintf(b, sizeof b, "%d%% usada", m->sram);
    lv_label_set_text(m->mval[1], b);
    snprintf(b, sizeof b, "%d%% usada", m->psram);
    lv_label_set_text(m->mval[2], b);
    /* SSID conectado + IP; el % de señal lo da el anillo/barra. */
    if (!m->enlace) strcpy(b, "sin enlace");
    else if (m->ssid[0])
        snprintf(b, sizeof b, "%.9s %s", m->ssid, m->ip);
    else snprintf(b, sizeof b, "%s", m->ip);
    lv_label_set_text(m->mval[3], b);

    for (i = 0; i < 4; i++)
    {
        int p = res[i];
        if (i == 3 && !m->enlace) p = 0;
        if (p < 0) p = 0;
        if (p > 100) p = 100;
        lv_obj_set_width(m->fill[i], (280 * p) / 100);
    }
    medir_procs(m);
}

static void tocar(lv_event_t *e)
{
    mon_state *m = g_mon;
    (void)e;
    if (!m) return;
    m->pausa = !m->pausa;           /* sigue pausando, sin texto en la barra */
}

static void tick(lv_timer_t *t)
{
    mon_state *m = g_mon;
    (void)t;
    if (!m || m->pausa) return;
    m->tick++;
    medir_cpu(m);
    medir_mem(m);
    medir_bat(m);
    medir_red(m);
    refrescar(m);
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

static void borrar_estado(lv_event_t *e)
{
    mon_state *m = (mon_state *)lv_event_get_user_data(e);
    int i;
    if (!m) return;
    for (i = 0; i < 4; i++)
        if (m->ringbuf[i]) psram_free(m->ringbuf[i]);
    if (g_mon == m) g_mon = NULL;
    psram_free(m);
}

lv_obj_t *app_system_monitor(lv_obj_t *parent)
{
    mon_state *m;
    lv_obj_t *v, *bar, *c, *o;
    static const char *tit[4] = { "CPU", "SRAM", "CPU 1", "BATERIA" };
    static const char *sub[4] = { "--", "--", "--", "--" };
    static const char *rname[4] = { "CPU", "SRAM", "PSRAM", "Wi-Fi" };
    static const uint32_t rcol[4] = { C_BLUE, C_PURPLE, C_GREEN, C_ORANGE };
    int i, k;

    if (g_mon && g_mon->v) lv_obj_del(g_mon->v);
    m = (mon_state *)psram_malloc(sizeof(mon_state));
    if (!m) return NULL;
    memset(m, 0, sizeof(*m));
    g_mon = m;
    m->power = getdev("/dev/power0");
    m->rssi = -1;
    /* Primera lectura RSSI a los 15 s: la RPC al C6 bloquea ~1 s y no queremos
     * que al abrir la app se congele la interfaz. */
    m->rssi_tick = millis();

    v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    m->v = v;
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0); lv_obj_set_size(bar, 320, 34); lv_clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_50, 0);
    lbl(bar, 10, 0, "Monitor del sistema", C_TEXT, &lv_font_montserrat_14);

    /* rejilla 2x2 de anillos */
    for (i = 0; i < 4; i++)
    {
        int x = 10 + (i % 2) * 154;
        int y = 42 + (i / 2) * 102;
        c = card(v, x, y, 146, 94);
        lbl(c, 10, 6, tit[i], C_MUTED, &lv_font_unscii_8);

        m->ringbuf[i] = psram_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(RS, RS));
        if (!m->ringbuf[i])
        {
            for (k = 0; k < i; k++)
                if (m->ringbuf[k]) psram_free(m->ringbuf[k]);
            if (g_mon == m) g_mon = NULL;
            psram_free(m);
            lv_obj_del(v);
            return NULL;
        }
        m->ring[i] = lv_canvas_create(c);
        lv_obj_set_pos(m->ring[i], 45, 20);
        lv_obj_set_size(m->ring[i], RS, RS);
        lv_canvas_set_buffer(m->ring[i], m->ringbuf[i], RS, RS, LV_IMG_CF_TRUE_COLOR);
        lv_clean(m->ring[i]);
        m->ringv[i] = lbl(c, 56, 38, "--", C_TEXT, &lv_font_montserrat_14);
        m->sub[i] = lbl(c, 10, 78, sub[i], C_MUTED, &lv_font_unscii_8);
    }

    /* estado de recursos */
    c = card(v, 10, 246, 300, 118);
    lbl(c, 10, 4, "Estado de recursos", C_MUTED, &lv_font_unscii_8);
    for (i = 0; i < 4; i++)
    {
        lbl(c, 10, 22 + i * 24, rname[i], C_TEXT, &lv_font_unscii_8);
        m->mval[i] = lbl(c, (i == 3) ? 100 : 170, 22 + i * 24, "-",
                         C_MUTED, &lv_font_unscii_8);
        lv_obj_set_width(m->mval[i], (i == 3) ? 200 : 120);
        lv_label_set_long_mode(m->mval[i], LV_LABEL_LONG_DOT);
        o = lv_obj_create(c);
        lv_obj_set_pos(o, 10, 36 + i * 24); lv_obj_set_size(o, 280, 7); lv_clean(o);
        lv_obj_set_style_radius(o, 999, 0);
        lv_obj_set_style_bg_color(o, lv_color_hex(C_TRACK), 0);
        m->fill[i] = lv_obj_create(o);
        lv_obj_set_pos(m->fill[i], 0, 0); lv_obj_set_size(m->fill[i], 0, 7);
        lv_clean(m->fill[i]);
        lv_obj_set_style_radius(m->fill[i], 999, 0);
        lv_obj_set_style_bg_color(m->fill[i], lv_color_hex(rcol[i]), 0);
        lv_obj_set_style_bg_grad_color(m->fill[i], lv_color_hex(C_TEXT), 0);
        lv_obj_set_style_bg_grad_dir(m->fill[i], LV_GRAD_DIR_HOR, 0);
    }

    /* procesos activos: 4 filas fijas + indicador "pagina/total" */
    c = card(v, 10, 372, 300, 98);
    lbl(c, 10, 4, "Procesos activos", C_MUTED, &lv_font_unscii_8);
    m->proc_pag_lbl = lbl(c, 250, 4, "1/1", C_MUTED, &lv_font_unscii_8);
    lbl(c, 10, 20, "Proceso", C_MUTED, &lv_font_unscii_8);
    lbl(c, 170, 20, "CPU", C_MUTED, &lv_font_unscii_8);
    lbl(c, 224, 20, "RAM", C_MUTED, &lv_font_unscii_8);
    m->proc_box = lv_obj_create(c);
    lv_obj_set_pos(m->proc_box, 0, 32);
    lv_obj_set_size(m->proc_box, 280, 60);
    lv_clean(m->proc_box);
    lv_obj_set_style_bg_opa(m->proc_box, LV_OPA_TRANSP, 0);
    /* Burbujea a la vista: el cierre global exige gesto vertical desde el
     * borde inferior, y el cambio de pagina exige gesto horizontal. */
    lv_obj_add_flag(m->proc_box, LV_OBJ_FLAG_EVENT_BUBBLE);
    for (i = 0; i < PROC_POR_PAG; i++)
    {
        int y = i * 14;
        m->proc_nombre[i] = lbl(m->proc_box, 0, y, "-", C_TEXT,
                                &lv_font_unscii_8);
        m->proc_cpu[i] = lbl(m->proc_box, 170, y, "-", C_OK,
                             &lv_font_unscii_8);
        m->proc_ram[i] = lbl(m->proc_box, 224, y, "-", C_MUTED,
                             &lv_font_unscii_8);
        if (i < PROC_POR_PAG - 1)
        {
            o = lv_obj_create(m->proc_box);
            lv_obj_set_pos(o, 0, y + 12);
            lv_obj_set_size(o, 280, 1);
            lv_clean(o);
            lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_bg_color(o, lv_color_hex(C_LINE), 0);
        }
    }
    lv_obj_add_event_cb(m->proc_box, proc_page_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(m->proc_box, proc_page_event, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(m->proc_box, proc_page_event, LV_EVENT_RELEASED, NULL);

    /* Primera muestra sincronizada: solo datos baratos del propio soc. */
    medir_cpu(m);
    medir_mem(m);
    medir_bat(m);
    medir_red(m);
    refrescar(m);
    lv_obj_add_event_cb(v, tocar, LV_EVENT_CLICKED, NULL);
    m->tm = lv_timer_create(tick, 1000, NULL);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, m->tm);
    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, m);
    return v;
}
