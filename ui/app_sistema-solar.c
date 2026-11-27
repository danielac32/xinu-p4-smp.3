/* =====================================================================
 * app_sistema-solar.c — sistema solar animado y realista.
 *
 * Escena vectorial LVGL:
 *   - Sol con corona palpitante.
 *   - 8 planetas con orbitas proporcionales (escala visual comprimida),
 *     colores/bandas caracteristicas, anillo de Saturno, luna de la Tierra
 *     y cinturon de asteroides.
 *   - Velocidades orbitales con las proporciones reales (Mercurio rapido,
 *     Neptuno lento).  Controles de pausa y velocidad 1x/10x/60x.
 *   - Estrellas que titilan.
 *   - Al tocar un planeta se muestra su ficha real (distancia, diametro,
 *     periodo orbital y lunas) y se resalta su orbita.
 *
 * Todo corre en timers de LVGL: no hay tareas extra ni lvgl_lock.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include <stdlib.h>
#include <kernel.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define NPLANETAS   8
#define NESTRELLAS  40
#define NASTEROIDES 26

#define CX          160
#define CY          235
#define EARTH_STEP  450     /* miligrados por tick (40 s por orbita a 1x) */

typedef struct {
    const char *nombre;
    const char *dist;
    const char *diam;
    const char *periodo;
    const char *lunas;
} ficha_t;

static const ficha_t FICHAS[NPLANETAS] = {
    { "Mercurio", "57.9 M km",  "4,879 km",   "88 dias",    "0 lunas"   },
    { "Venus",    "108.2 M km", "12,104 km",  "225 dias",   "0 lunas"   },
    { "Tierra",   "149.6 M km", "12,742 km",  "365 dias",   "1 luna"    },
    { "Marte",    "227.9 M km", "6,779 km",   "687 dias",   "2 lunas"   },
    { "Jupiter",  "778.5 M km", "139,820 km", "11.9 anos",  "95 lunas"  },
    { "Saturno",  "1,434 M km", "116,460 km", "29.4 anos",  "146 lunas" },
    { "Urano",    "2,871 M km", "50,724 km",  "84 anos",    "28 lunas"  },
    { "Neptuno",  "4,495 M km", "49,244 km",  "164.8 anos", "16 lunas"  },
};

/* Radio de la orbita, radio del planeta y periodo orbital (dias). */
static const int ORBITA[NPLANETAS] = { 36, 52, 70, 88, 108, 127, 142, 156 };
static const int RADIO[NPLANETAS]  = {  3,  4,  5,  4,  10,   9,   7,   7 };
static const int PERIODO[NPLANETAS] = { 88, 225, 365, 687, 4333, 10759, 30687, 60190 };
static const uint32_t COLOR[NPLANETAS] = {
    0x9CA3AFUL, 0xE6C27AUL, 0x3B82F6UL, 0xC1440EUL,
    0xD8B48AUL, 0xE3C08AUL, 0x67E8F9UL, 0x2563EBUL,
};

typedef struct {
    int orbita;
    int radio;
    int periodo;
    int step;
    int angle;
    int x, y;
    int hit;
    uint32_t color;
    lv_obj_t *caja;
} planeta_t;

typedef struct {
    lv_obj_t *v;
    lv_obj_t *touchbg;
    lv_obj_t *sol[4];
    lv_obj_t *pl[NPLANETAS];
    planeta_t p[NPLANETAS];
    lv_obj_t *luna;
    int luna_angle;

    lv_obj_t *orbits[NPLANETAS];
    lv_obj_t *estrellas[NESTRELLAS];
    lv_obj_t *asteroides[NASTEROIDES];

    lv_obj_t *sel_ring;
    int sel;

    int speed;
    int paused;
    long phase;
    lv_timer_t *anim;

    lv_obj_t *info, *info_title, *info_body;
    lv_obj_t *btn_pause, *lbl_pause;
    lv_obj_t *btn_sp[3];
} solar_t;

static solar_t *S = NULL;

/* ---------- constructores ---------- */

static void limpia(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
}

static lv_obj_t *caja(lv_obj_t *p, int x, int y, int w, int h, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);

    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    limpia(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

static lv_obj_t *hueco(lv_obj_t *p, int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(p);

    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    limpia(o);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    return o;
}

static lv_obj_t *redondo(lv_obj_t *p, int x, int y, int d, uint32_t c)
{
    lv_obj_t *o = caja(p, x, y, d, d, c);

    lv_obj_set_style_radius(o, 999, 0);
    return o;
}

static lv_obj_t *lbl(lv_obj_t *p, int x, int y, const char *t,
                     uint32_t c, const lv_font_t *f, int ancho, int centrado)
{
    lv_obj_t *l = lv_label_create(p);

    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    if (ancho) {
        lv_obj_set_width(l, ancho);
        if (centrado)
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(l, LV_OBJ_FLAG_EVENT_BUBBLE);
    return l;
}

/* Mezcla un color con blanco (pct>0) o con negro (pct<0). */
static uint32_t color_mezcla(uint32_t c, int pct)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;

    if (pct >= 0)
    {
        r += (255 - r) * pct / 100;
        g += (255 - g) * pct / 100;
        b += (255 - b) * pct / 100;
    }
    else
    {
        r = r * (100 + pct) / 100;
        g = g * (100 + pct) / 100;
        b = b * (100 + pct) / 100;
    }
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

/* Esfera simple: degradado claro arriba, oscuro abajo. */
static lv_obj_t *esfera(lv_obj_t *p, int x, int y, int d, uint32_t c)
{
    lv_obj_t *o = redondo(p, x, y, d, c);

    lv_obj_set_style_bg_color(o, lv_color_hex(color_mezcla(c, 22)), 0);
    lv_obj_set_style_bg_grad_color(o, lv_color_hex(color_mezcla(c, -48)), 0);
    lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_clip_corner(o, true, 0);
    return o;
}

/* ---------- trigonometria entera ---------- */

/* sin(deg) * 1000, aproximacion de Bhaskara, deg 0..359. */
static int isin(int deg)
{
    int signo = 1;
    int x, num, den;

    deg %= 360;
    if (deg < 0)
        deg += 360;
    if (deg > 180)
    {
        deg -= 180;
        signo = -1;
    }
    if (deg > 90)
        deg = 180 - deg;

    x = deg;
    num = 4 * x * (180 - x) * 1000;
    den = 40500 - x * (180 - x);
    return signo * (num / den);
}

static int icos(int deg)
{
    return isin(deg + 90);
}

/* ---------- prototipos ---------- */

static void deseleccionar(lv_event_t *e);
static void solar_borrar(lv_event_t *e);

/* ---------- creacion de la escena ---------- */

static void crear_fondo(solar_t *s, lv_obj_t *parent)
{
    static unsigned rnd = 0x12345678UL;
    lv_obj_t *o;
    int i;

    s->v = hueco(parent, 0, 0, 320, 480);
    lv_obj_set_style_bg_color(s->v, lv_color_hex(0x060A14UL), 0);
    lv_obj_set_style_bg_grad_color(s->v, lv_color_hex(0x0C1730UL), 0);
    lv_obj_set_style_bg_grad_dir(s->v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(s->v, LV_OPA_COVER, 0);

    /* Capa tactil de fondo: deselecciona al tocar el espacio. */
    o = caja(s->v, 0, 0, 320, 480, 0x000000UL);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, deseleccionar, LV_EVENT_CLICKED, NULL);
    s->touchbg = o;

    for (i = 0; i < NESTRELLAS; i++)
    {
        int x, y, d;
        uint32_t c;

        rnd = rnd * 1103515245UL + 12345UL;
        x = (int)((rnd >> 16) % 316) + 2;
        y = (int)((rnd >> 8) % 440) + 38;
        d = (i % 5 == 0) ? 2 : 1;
        c = (i % 4 == 0) ? 0xBFDBFEUL : 0xFFFFFFUL;
        s->estrellas[i] = redondo(s->v, x, y, d, c);
        lv_obj_set_style_bg_opa(s->estrellas[i],
                                (lv_opa_t)(90 + (i * 37) % 130), 0);
    }

    /* Cinturon de asteroides entre Marte y Jupiter. */
    for (i = 0; i < NASTEROIDES; i++)
    {
        int a = (i * 360) / NASTEROIDES + (i * 13) % 9;
        int r = 99 + (i * 7) % 7;
        int x = CX + (r * icos(a)) / 1000;
        int y = CY + (r * isin(a)) / 1000;
        int d = (i % 3 == 0) ? 2 : 1;

        s->asteroides[i] = redondo(s->v, x, y, d,
                                   (i & 1) ? 0x8A7A63UL : 0x6B5E4CUL);
    }
}

static void crear_orbita(solar_t *s, int i)
{
    int r = ORBITA[i];
    lv_obj_t *o = hueco(s->v, CX - r, CY - r, 2 * r, 2 * r);

    lv_obj_set_style_radius(o, 999, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(0x1E3352UL), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    s->orbits[i] = o;
}

static void decorar_planeta(solar_t *s, int i, lv_obj_t *disco)
{
    int d = s->p[i].radio;

    (void)s;
    if (i == 0)                         /* Mercurio: crateres */
    {
        lv_obj_t *a = redondo(disco, 1, 1, 2, 0x6B7280UL);
        lv_obj_set_style_bg_opa(a, LV_OPA_60, 0);
    }
    else if (i == 1)                    /* Venus: nubes */
    {
        lv_obj_t *a = redondo(disco, 0, 1, 5, 0xF5E4B8UL);
        lv_obj_set_style_bg_opa(a, LV_OPA_40, 0);
    }
    else if (i == 2)                    /* Tierra: continentes */
    {
        lv_obj_t *a = redondo(disco, 1, 1, 4, 0x22C55EUL);
        lv_obj_t *b = redondo(disco, 5, 4, 3, 0x16A34AUL);

        lv_obj_set_style_bg_opa(a, LV_OPA_80, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_80, 0);
    }
    else if (i == 3)                    /* Marte: manchas */
    {
        lv_obj_t *a = redondo(disco, 1, 4, 4, 0x7C2D12UL);
        lv_obj_set_style_bg_opa(a, LV_OPA_50, 0);
    }
    else if (i == 4)                    /* Jupiter: bandas */
    {
        static const int by[4] = { 3, 6, 10, 14 };
        static const int bh[4] = { 2, 3,  2,  2 };
        static const uint32_t bc[4] = { 0xB98C5EUL, 0xE8CBA6UL,
                                        0xA97B52UL, 0xF0DDBFUL };
        int k;

        for (k = 0; k < 4; k++)
        {
            lv_obj_t *b = caja(disco, -2, by[k], d + 4, bh[k], bc[k]);
            lv_obj_set_style_bg_opa(b, LV_OPA_60, 0);
        }
    }
    else if (i == 6)                    /* Urano: banda sutil */
    {
        lv_obj_t *a = caja(disco, -2, 2, d + 4, 2, 0xBDF3FAUL);
        lv_obj_set_style_bg_opa(a, LV_OPA_40, 0);
    }
    else if (i == 7)                    /* Neptuno: mancha oscura */
    {
        lv_obj_t *a = redondo(disco, 2, 2, 3, 0x1E3A8AUL);
        lv_obj_set_style_bg_opa(a, LV_OPA_60, 0);
    }
}

static void crear_planeta(solar_t *s, int i)
{
    int d = RADIO[i];
    int hit = (d < 24) ? 24 : (d + 6);
    int off = (hit - d) / 2;
    lv_obj_t *c, *disco;

    s->p[i].orbita = ORBITA[i];
    s->p[i].radio = d;
    s->p[i].periodo = PERIODO[i];
    s->p[i].color = COLOR[i];
    s->p[i].hit = hit;
    s->p[i].step = (EARTH_STEP * 365) / PERIODO[i];
    if (s->p[i].step < 1)
        s->p[i].step = 1;
    s->p[i].angle = (i * 45000) % 360000;

    c = hueco(s->v, 0, 0, hit, hit);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    s->p[i].caja = c;

    /* Saturno: anillos detras del disco. */
    if (i == 5)
    {
        int rw = d * 2 + 14, rh = 5;
        lv_obj_t *r1 = caja(c, (hit - rw) / 2, hit / 2 - rh / 2, rw, rh,
                            0xCBB68AUL);
        int rw2 = d * 2 + 20, rh2 = 3;
        lv_obj_t *r2 = caja(c, (hit - rw2) / 2, hit / 2 - rh2 / 2, rw2, rh2,
                            0xB8A37AUL);

        lv_obj_set_style_radius(r1, 999, 0);
        lv_obj_set_style_radius(r2, 999, 0);
        lv_obj_set_style_bg_opa(r1, LV_OPA_70, 0);
        lv_obj_set_style_bg_opa(r2, LV_OPA_50, 0);
        lv_obj_set_style_transform_pivot_x(r1, rw / 2, 0);
        lv_obj_set_style_transform_pivot_y(r1, rh / 2, 0);
        lv_obj_set_style_transform_pivot_x(r2, rw2 / 2, 0);
        lv_obj_set_style_transform_pivot_y(r2, rh2 / 2, 0);
        lv_obj_set_style_transform_angle(r1, -180, 0);
        lv_obj_set_style_transform_angle(r2, -180, 0);
    }

    disco = esfera(c, off, off, d, COLOR[i]);
    s->pl[i] = disco;
    decorar_planeta(s, i, disco);
}

static void crear_sol(solar_t *s)
{
    s->sol[0] = redondo(s->v, CX - 34, CY - 34, 68, 0xF59E0BUL);
    lv_obj_set_style_bg_opa(s->sol[0], LV_OPA_20, 0);
    s->sol[1] = redondo(s->v, CX - 26, CY - 26, 52, 0xFBBF24UL);
    lv_obj_set_style_bg_opa(s->sol[1], LV_OPA_30, 0);
    s->sol[2] = redondo(s->v, CX - 19, CY - 19, 38, 0xFDE68AUL);
    lv_obj_set_style_bg_opa(s->sol[2], LV_OPA_60, 0);
    s->sol[3] = esfera(s->v, CX - 15, CY - 15, 30, 0xFDE68AUL);
}

static void crear_controles(solar_t *s);

/* ---------- posiciones y seleccion ---------- */

static void coloca_planeta(solar_t *s, int i)
{
    int deg = (s->p[i].angle / 1000) % 360;
    int x = CX + (s->p[i].orbita * icos(deg)) / 1000;
    int y = CY + (s->p[i].orbita * isin(deg)) / 1000;
    int hit = s->p[i].hit;

    s->p[i].x = x;
    s->p[i].y = y;
    lv_obj_set_pos(s->p[i].caja, x - hit / 2, y - hit / 2);
}

static void coloca_luna(solar_t *s)
{
    int deg = (s->luna_angle / 1000) % 360;
    int ex = s->p[2].x;
    int ey = s->p[2].y;
    int x = ex + (10 * icos(deg)) / 1000;
    int y = ey + (10 * isin(deg)) / 1000;

    lv_obj_set_pos(s->luna, x - 1, y - 1);
}

static void resaltar_orbita(solar_t *s, int idx)
{
    int i;

    for (i = 0; i < NPLANETAS; i++)
    {
        int activa = (i == idx);
        lv_obj_set_style_border_color(s->orbits[i],
            lv_color_hex(activa ? 0x60A5FAUL : 0x1E3352UL), 0);
        lv_obj_set_style_border_width(s->orbits[i], activa ? 2 : 1, 0);
    }
}

static void deseleccionar(lv_event_t *e)
{
    solar_t *s = S;

    (void)e;
    if (!s)
        return;
    s->sel = -1;
    lv_obj_add_flag(s->info, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s->sel_ring, LV_OBJ_FLAG_HIDDEN);
    resaltar_orbita(s, -1);
}

static void seleccionar_planeta(lv_event_t *e)
{
    solar_t *s = S;
    int i = (int)(long)lv_event_get_user_data(e);
    char body[220];
    char titulo[48];

    if (!s || i < 0 || i >= NPLANETAS)
        return;

    s->sel = i;
    snprintf(titulo, sizeof(titulo), "%s", FICHAS[i].nombre);
    snprintf(body, sizeof(body),
             "Distancia: %s\nDiametro: %s\nPeriodo: %s\nLunas: %s",
             FICHAS[i].dist, FICHAS[i].diam, FICHAS[i].periodo,
             FICHAS[i].lunas);
    lv_label_set_text(s->info_title, titulo);
    lv_label_set_text(s->info_body, body);
    lv_obj_clear_flag(s->info, LV_OBJ_FLAG_HIDDEN);

    lv_obj_set_size(s->sel_ring, s->p[i].hit + 8, s->p[i].hit + 8);
    lv_obj_set_pos(s->sel_ring, s->p[i].x - (s->p[i].hit + 8) / 2,
                   s->p[i].y - (s->p[i].hit + 8) / 2);
    lv_obj_clear_flag(s->sel_ring, LV_OBJ_FLAG_HIDDEN);
    resaltar_orbita(s, i);
}

/* ---------- botones ---------- */

static lv_obj_t *boton(solar_t *s, int x, int y, int w, int h,
                       const char *txt, int activo)
{
    lv_obj_t *b = caja(s->v, x, y, w, h,
                       activo ? 0x1D4ED8UL : 0x122036UL);

    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(
        activo ? 0x60A5FAUL : 0x28405FUL), 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lbl(b, 0, (h - 14) / 2, txt, 0xD9E7FFUL, &lv_font_montserrat_14, w, 1);
    return b;
}

static void pausa_cb(lv_event_t *e)
{
    solar_t *s = S;

    (void)e;
    if (!s)
        return;
    s->paused = !s->paused;
    lv_label_set_text(s->lbl_pause, s->paused ? "Seguir" : "Pausa");
    lv_obj_set_style_bg_color(s->btn_pause, lv_color_hex(
        s->paused ? 0x1D4ED8UL : 0x122036UL), 0);
}

static void velocidad_cb(lv_event_t *e)
{
    solar_t *s = S;
    int idx = (int)(long)lv_event_get_user_data(e);
    static const int sp[3] = { 1, 10, 60 };
    int i;

    if (!s || idx < 0 || idx > 2)
        return;
    s->speed = sp[idx];
    for (i = 0; i < 3; i++)
    {
        lv_obj_set_style_bg_color(s->btn_sp[i], lv_color_hex(
            i == idx ? 0x1D4ED8UL : 0x122036UL), 0);
        lv_obj_set_style_border_color(s->btn_sp[i], lv_color_hex(
            i == idx ? 0x60A5FAUL : 0x28405FUL), 0);
    }
}

static void reiniciar_cb(lv_event_t *e)
{
    solar_t *s = S;
    int i;

    (void)e;
    if (!s)
        return;
    for (i = 0; i < NPLANETAS; i++)
    {
        s->p[i].angle = (i * 45000) % 360000;
        coloca_planeta(s, i);
    }
    s->luna_angle = 0;
    coloca_luna(s);
    s->paused = 0;
    lv_label_set_text(s->lbl_pause, "Pausa");
    lv_obj_set_style_bg_color(s->btn_pause, lv_color_hex(0x122036UL), 0);
}

static void crear_controles(solar_t *s)
{
    static const char *sp_txt[3] = { "1x", "10x", "60x" };
    lv_obj_t *bar;
    int i;

    bar = caja(s->v, 0, 400, 320, 80, 0x060B16UL);
    lv_obj_set_style_bg_opa(bar, LV_OPA_90, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x1B2A44UL), 0);

    s->btn_pause = boton(s, 8, 408, 64, 32, "Pausa", 0);
    s->lbl_pause = lv_obj_get_child(s->btn_pause, 0);
    lv_obj_add_event_cb(s->btn_pause, pausa_cb, LV_EVENT_CLICKED, NULL);

    for (i = 0; i < 3; i++)
    {
        s->btn_sp[i] = boton(s, 78 + i * 46, 408, 42, 32, sp_txt[i], i == 0);
        lv_obj_add_event_cb(s->btn_sp[i], velocidad_cb, LV_EVENT_CLICKED,
                            (void *)(long)i);
    }

    {
        lv_obj_t *rb = boton(s, 220, 408, 92, 32, "Reiniciar", 0);
        lv_obj_add_event_cb(rb, reiniciar_cb, LV_EVENT_CLICKED, NULL);
    }

    lbl(bar, 0, 450, "Toca un planeta para ver sus datos",
        0x66748FUL, &lv_font_unscii_8, 320, 1);
}

static void crear_info(solar_t *s)
{
    s->info = caja(s->v, 10, 312, 300, 78, 0x0B1830UL);
    lv_obj_set_style_bg_opa(s->info, LV_OPA_90, 0);
    lv_obj_set_style_radius(s->info, 10, 0);
    lv_obj_set_style_border_width(s->info, 1, 0);
    lv_obj_set_style_border_color(s->info, lv_color_hex(0x2C4A75UL), 0);
    lv_obj_add_flag(s->info, LV_OBJ_FLAG_CLICKABLE);

    s->info_title = lbl(s->info, 10, 6, "Tierra", 0xEAF2FFUL,
                        &lv_font_montserrat_14, 280, 0);
    s->info_body = lbl(s->info, 10, 24, "", 0xAEC6E8UL,
                       &lv_font_unscii_8, 280, 0);
    lv_label_set_long_mode(s->info_body, LV_LABEL_LONG_WRAP);
    lv_obj_add_flag(s->info, LV_OBJ_FLAG_HIDDEN);
}

/* ---------- animacion ---------- */

static void anim_cb(lv_timer_t *tm)
{
    solar_t *s = S;
    int i;

    (void)tm;
    if (!s)
        return;
    s->phase++;

    if (!s->paused)
    {
        for (i = 0; i < NPLANETAS; i++)
        {
            s->p[i].angle = (s->p[i].angle +
                             s->p[i].step * s->speed) % 360000;
            coloca_planeta(s, i);
        }
        s->luna_angle = (s->luna_angle + 6083 * s->speed) % 360000;
        coloca_luna(s);
    }

    if (s->sel >= 0)
    {
        int d = s->p[s->sel].hit + 8;

        lv_obj_set_pos(s->sel_ring, s->p[s->sel].x - d / 2,
                       s->p[s->sel].y - d / 2);
    }

    /* Corona del sol. */
    {
        int p = (int)((s->phase * 4) % 120);

        if (p > 60)
            p = 120 - p;
        lv_obj_set_style_bg_opa(s->sol[0], (lv_opa_t)(20 + p / 3), 0);
        lv_obj_set_style_bg_opa(s->sol[1], (lv_opa_t)(30 + p / 2), 0);
        lv_obj_set_style_bg_opa(s->sol[2], (lv_opa_t)(70 + p / 2), 0);
    }

    /* Titileo de estrellas (cada ~600 ms). */
    if ((s->phase % 12) == 0)
    {
        for (i = 0; i < 8; i++)
        {
            int idx = (int)(((s->phase / 12) * 5 + i * 7) % NESTRELLAS);
            int opa = 70 + (int)((s->phase / 12 + i * 11) % 7) * 25;

            lv_obj_set_style_bg_opa(s->estrellas[idx], (lv_opa_t)opa, 0);
        }
    }
}

/* ---------- entrada principal ---------- */

lv_obj_t *app_sistema_solar(lv_obj_t *parent)
{
    solar_t *s = (solar_t *)psram_malloc(sizeof(*s));
    lv_obj_t *bar;
    int i;

    if (!s)
        return NULL;
    memset(s, 0, sizeof(*s));
    S = s;
    s->sel = -1;
    s->speed = 1;
    s->luna_angle = 0;

    crear_fondo(s, parent);

    for (i = 0; i < NPLANETAS; i++)
        crear_orbita(s, i);

    for (i = 0; i < NPLANETAS; i++)
        crear_planeta(s, i);

    crear_sol(s);

    s->luna = redondo(s->v, 0, 0, 2, 0xD1D5DBUL);

    for (i = 0; i < NPLANETAS; i++)
    {
        coloca_planeta(s, i);
        lv_obj_add_event_cb(s->p[i].caja, seleccionar_planeta,
                            LV_EVENT_CLICKED, (void *)(long)i);
    }
    coloca_luna(s);

    s->sel_ring = hueco(s->v, 0, 0, 32, 32);
    lv_obj_set_style_radius(s->sel_ring, 999, 0);
    lv_obj_set_style_border_width(s->sel_ring, 2, 0);
    lv_obj_set_style_border_color(s->sel_ring, lv_color_hex(0x93C5FDUL), 0);
    lv_obj_add_flag(s->sel_ring, LV_OBJ_FLAG_HIDDEN);

    crear_info(s);
    crear_controles(s);

    bar = caja(s->v, 0, 0, 320, 34, 0x000000UL);
    lv_obj_set_style_bg_opa(bar, LV_OPA_20, 0);
    lbl(bar, 10, 9, "Sistema Solar", 0xEAF2FFUL, &lv_font_montserrat_14, 0, 0);
    lbl(bar, 160, 12, "8 planetas - escala visual", 0xD9E7FFUL,
        &lv_font_unscii_8, 150, 1);

    lv_obj_add_event_cb(s->v, solar_borrar, LV_EVENT_DELETE, s);
    s->anim = lv_timer_create(anim_cb, 50, s);

    return s->v;
}

/* Xinu no llama destructores: el dashboard borra el arbol y aqui se sueltan
 * el timer y el estado. */
static void solar_borrar(lv_event_t *e)
{
    solar_t *s = (solar_t *)lv_event_get_user_data(e);

    if (s && s->anim)
        lv_timer_del(s->anim);
    if (S == s)
        S = NULL;
    if (s)
        psram_free(s);
}
