/* =====================================================================
 * app_supernova.c — "video" de la explosion de una supernova.
 *
 * Ciclo de 14 s que se repite solo:
 *   0.0 - 2.0 s  estrella azul palpitando
 *   2.0 - 2.8 s  colapso: se encoge y se vuelve incandescente
 *   2.8 - 3.7 s  flash blanco y ondas de choque
 *   2.9 - 11.5 s lluvia de escombros (blancos -> amarillos -> rojos)
 *   3.1 - 14.0 s nebulosa de colores que crece y se desvanece
 *   4.8 - 14.0 s estrella de neutrones / pulsar con haces giratorios
 *
 * Estetica de video: REC parpadeante, barra de progreso y timecode.
 * Controles: Repetir, Pausa/Seguir y velocidad 1x/2x.
 *
 * Solo timers de LVGL, sin tareas extra ni lvgl_lock.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <memory.h>
#include <kernel.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define NPART   64
#define NNEB     6
#define NEST    44

#define CX      160
#define CY      192
#define CICLO   14000
#define T_FLASH 2800

static const int NEB_X[NNEB] = { -34,  28,  44, -52,   6, -70 };
static const int NEB_Y[NNEB] = { -18, -40,  26,  34,  62,   4 };
static const int NEB_D[NNEB] = {  90, 110, 130, 150, 170, 200 };
static const uint32_t NEB_C[NNEB] = {
    0x7C3AEDUL, 0xDB2777UL, 0x2563EBUL,
    0x9333EAUL, 0xF43F5EUL, 0x0EA5E9UL,
};

static const uint32_t PALETA[9] = {
    0xFFFFFFUL, 0xFFF7CCUL, 0xFDE68AUL, 0xFBBF24UL, 0xF97316UL,
    0xFB923CUL, 0xEF4444UL, 0xDC2626UL, 0xF43F5EUL,
};

typedef struct {
    lv_obj_t *v, *scene;

    lv_obj_t *glow[3];
    lv_obj_t *star;
    lv_obj_t *flash, *fade;
    lv_obj_t *rings[3];

    lv_obj_t *part[NPART];
    int pang[NPART], pspd[NPART], pdel[NPART], psz[NPART];

    lv_obj_t *neb[NNEB];

    lv_obj_t *core, *core_glow;
    lv_obj_t *spikes, *beam_h, *beam_v;

    lv_obj_t *estrellas[NEST];

    lv_obj_t *lbl_pause, *lbl_speed, *lbl_fase, *lbl_time;
    lv_obj_t *btn_pause, *btn_speed;
    lv_obj_t *fill, *rec;

    int paused, speed, fase, last_sec;
    long t;
    unsigned frame;
    lv_timer_t *tm;
} sn_t;

static sn_t *S = NULL;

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

/* sin(deg) * 1000 (aproximacion de Bhaskara). */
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

/* ---------- escena ---------- */

static void crear_escena(sn_t *s, lv_obj_t *parent)
{
    static unsigned rnd = 0xC0FFEE11UL;
    int i;

    s->v = hueco(parent, 0, 0, 320, 480);
    lv_obj_set_style_bg_color(s->v, lv_color_hex(0x04030AUL), 0);
    lv_obj_set_style_bg_grad_color(s->v, lv_color_hex(0x0B0716UL), 0);
    lv_obj_set_style_bg_grad_dir(s->v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(s->v, LV_OPA_COVER, 0);

    /* El recorte por defecto de LVGL mantiene los efectos dentro del
     * cuadro de la "pelicula" (no invaden cabecera ni controles). */
    s->scene = hueco(s->v, 0, 30, 320, 384);

    /* Campo de estrellas. */
    for (i = 0; i < NEST; i++)
    {
        int x, y, d;

        rnd = rnd * 1103515245UL + 12345UL;
        x = (int)((rnd >> 16) % 316) + 2;
        y = (int)((rnd >> 8) % 380) + 2;
        d = (i % 5 == 0) ? 2 : 1;
        s->estrellas[i] = redondo(s->scene, x, y, d,
                                  (i % 4 == 0) ? 0xBFDBFEUL : 0xFFFFFFUL);
        lv_obj_set_style_bg_opa(s->estrellas[i],
                                (lv_opa_t)(80 + (i * 37) % 140), 0);
    }

    /* Nebulosa: capas grandes que aparecen con la explosion. */
    for (i = 0; i < NNEB; i++)
    {
        s->neb[i] = redondo(s->scene, CX, CY, 2, NEB_C[i]);
        lv_obj_set_style_bg_opa(s->neb[i], 0, 0);
        lv_obj_add_flag(s->neb[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* Ondas de choque. */
    for (i = 0; i < 3; i++)
    {
        static const uint32_t rc[3] = { 0xFFFFFFUL, 0xFDE68AUL, 0x93C5FDUL };
        lv_obj_t *r = hueco(s->scene, 0, 0, 20, 20);

        lv_obj_set_style_radius(r, 999, 0);
        lv_obj_set_style_border_width(r, 3, 0);
        lv_obj_set_style_border_color(r, lv_color_hex(rc[i]), 0);
        lv_obj_set_style_border_opa(r, 0, 0);
        lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
        s->rings[i] = r;
    }

    /* Escombros. */
    for (i = 0; i < NPART; i++)
    {
        rnd = rnd * 1103515245UL + 12345UL;
        s->pang[i] = (i * 360000 / NPART + (int)(rnd % 5000)) % 360000;
        s->pspd[i] = 150 + (int)((rnd >> 4) % 130);
        s->pdel[i] = (int)((rnd >> 8) % 8) * 35;
        s->psz[i]  = 2 + (int)((rnd >> 12) % 3);
        s->part[i] = redondo(s->scene, CX, CY, s->psz[i],
                             PALETA[(rnd >> 16) % 9]);
        lv_obj_add_flag(s->part[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* Estrella precursora. */
    s->glow[0] = redondo(s->scene, CX - 60, CY - 60, 120, 0x60A5FAUL);
    lv_obj_set_style_bg_opa(s->glow[0], 18, 0);
    s->glow[1] = redondo(s->scene, CX - 45, CY - 45, 90, 0x93C5FDUL);
    lv_obj_set_style_bg_opa(s->glow[1], 26, 0);
    s->glow[2] = redondo(s->scene, CX - 32, CY - 32, 64, 0xDBEAFEUL);
    lv_obj_set_style_bg_opa(s->glow[2], 40, 0);

    s->star = redondo(s->scene, CX - 16, CY - 16, 32, 0xFFFFFFUL);
    lv_obj_set_style_bg_grad_color(s->star, lv_color_hex(0xBFDBFEUL), 0);
    lv_obj_set_style_bg_grad_dir(s->star, LV_GRAD_DIR_VER, 0);

    /* Resto: pulsar. */
    s->core_glow = redondo(s->scene, CX - 23, CY - 23, 46, 0x67E8F9UL);
    lv_obj_set_style_bg_opa(s->core_glow, 0, 0);
    lv_obj_add_flag(s->core_glow, LV_OBJ_FLAG_HIDDEN);

    s->core = redondo(s->scene, CX - 3, CY - 3, 6, 0xFFFFFFUL);
    lv_obj_add_flag(s->core, LV_OBJ_FLAG_HIDDEN);

    s->spikes = hueco(s->scene, CX - 50, CY - 50, 100, 100);
    s->beam_h = caja(s->spikes, 5, 49, 90, 2, 0xE0F2FEUL);
    s->beam_v = caja(s->spikes, 49, 5, 2, 90, 0xE0F2FEUL);
    lv_obj_set_style_bg_opa(s->beam_h, 0, 0);
    lv_obj_set_style_bg_opa(s->beam_v, 0, 0);
    lv_obj_set_style_transform_pivot_x(s->spikes, 50, 0);
    lv_obj_set_style_transform_pivot_y(s->spikes, 50, 0);
    lv_obj_add_flag(s->spikes, LV_OBJ_FLAG_HIDDEN);

    /* Flash blanco y fundido a negro. */
    s->flash = caja(s->scene, 0, 0, 320, 384, 0xF4F8FFUL);
    lv_obj_set_style_bg_opa(s->flash, 0, 0);
    s->fade = caja(s->scene, 0, 0, 320, 384, 0x000000UL);
    lv_obj_set_style_bg_opa(s->fade, 0, 0);
}

/* ---------- interfaz ---------- */

static lv_obj_t *boton(sn_t *s, int x, int y, int w, int h,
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

static void pinta(sn_t *s);

static void pausa_cb(lv_event_t *e)
{
    sn_t *s = S;

    (void)e;
    if (!s)
        return;
    s->paused = !s->paused;
    lv_label_set_text(s->lbl_pause, s->paused ? "Seguir" : "Pausa");
    lv_obj_set_style_bg_color(s->btn_pause, lv_color_hex(
        s->paused ? 0x1D4ED8UL : 0x122036UL), 0);
}

static void repetir_cb(lv_event_t *e)
{
    sn_t *s = S;

    (void)e;
    if (!s)
        return;
    s->t = 0;
    s->paused = 0;
    lv_label_set_text(s->lbl_pause, "Pausa");
    lv_obj_set_style_bg_color(s->btn_pause, lv_color_hex(0x122036UL), 0);
    pinta(s);
}

static void velocidad_cb(lv_event_t *e)
{
    sn_t *s = S;

    (void)e;
    if (!s)
        return;
    s->speed = (s->speed == 1) ? 2 : 1;
    lv_label_set_text(s->lbl_speed, (s->speed == 2) ? "2x" : "1x");
    lv_obj_set_style_bg_color(s->btn_speed, lv_color_hex(
        (s->speed == 2) ? 0x1D4ED8UL : 0x122036UL), 0);
    lv_obj_set_style_border_color(s->btn_speed, lv_color_hex(
        (s->speed == 2) ? 0x60A5FAUL : 0x28405FUL), 0);
}

static void crear_ui(sn_t *s)
{
    lv_obj_t *bar, *pbar, *b;

    /* Cabecera de "grabacion". */
    bar = caja(s->v, 0, 0, 320, 30, 0x000000UL);
    lv_obj_set_style_bg_opa(bar, LV_OPA_50, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x1B2A44UL), 0);

    lbl(bar, 8, 7, "SUPERNOVA", 0xEAF2FFUL, &lv_font_montserrat_14, 0, 0);
    s->lbl_fase = lbl(bar, 104, 11, "Estrella", 0x7FA3D6UL,
                      &lv_font_unscii_8, 120, 1);

    s->rec = redondo(bar, 248, 12, 6, 0xEF4444UL);
    lbl(bar, 258, 11, "REC", 0xEF4444UL, &lv_font_unscii_8, 0, 0);

    /* Controles. */
    bar = caja(s->v, 0, 414, 320, 66, 0x05070DUL);
    lv_obj_set_style_bg_opa(bar, (lv_opa_t)242, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x1B2A44UL), 0);

    b = boton(s, 8, 420, 92, 30, "Repetir", 0);
    lv_obj_add_event_cb(b, repetir_cb, LV_EVENT_CLICKED, NULL);

    s->btn_pause = boton(s, 106, 420, 92, 30, "Pausa", 0);
    s->lbl_pause = lv_obj_get_child(s->btn_pause, 0);
    lv_obj_add_event_cb(s->btn_pause, pausa_cb, LV_EVENT_CLICKED, NULL);

    s->btn_speed = boton(s, 204, 420, 74, 30, "1x", 0);
    s->lbl_speed = lv_obj_get_child(s->btn_speed, 0);
    lv_obj_add_event_cb(s->btn_speed, velocidad_cb, LV_EVENT_CLICKED, NULL);

    pbar = caja(s->v, 10, 458, 250, 4, 0x1F2937UL);
    lv_obj_set_style_radius(pbar, 2, 0);
    s->fill = caja(s->v, 10, 458, 3, 4, 0xF59E0BUL);
    lv_obj_set_style_radius(s->fill, 2, 0);

    s->lbl_time = lbl(s->v, 264, 451, "0:00", 0x8FA3C8UL,
                      &lv_font_unscii_8, 46, 0);
    lv_obj_set_style_text_align(s->lbl_time, LV_TEXT_ALIGN_RIGHT, 0);
}

/* ---------- dibujo por fotograma ---------- */

static void pinta(sn_t *s)
{
    int t = s->t;
    int i;

    /* Titileo del fondo. */
    if ((s->frame % 12) == 0)
    {
        for (i = 0; i < 8; i++)
        {
            int idx = (int)(((s->frame / 12) * 5 + i * 7) % NEST);
            int opa = 60 + (int)((s->frame / 12 + i * 11) % 8) * 24;

            lv_obj_set_style_bg_opa(s->estrellas[idx], (lv_opa_t)opa, 0);
        }
    }

    /* Estrella precursora: pulso y colapso. */
    if (t < T_FLASH)
    {
        int pul = isin((t / 6) % 360);
        int d0, d1, d2, dc;

        if (t < 2000)
        {
            dc = 30 + pul * 4 / 1000;
            d0 = 120; d1 = 90; d2 = 64;
            lv_obj_set_style_bg_opa(s->glow[0], 18, 0);
            lv_obj_set_style_bg_opa(s->glow[1], 26, 0);
            lv_obj_set_style_bg_opa(s->glow[2], 40, 0);
        }
        else
        {
            int k = (t - 2000) * 100 / 800;

            dc = 34 - 29 * k / 100;
            d0 = 120 - 72 * k / 100;
            d1 = 90 - 58 * k / 100;
            d2 = 64 - 42 * k / 100;
            lv_obj_set_style_bg_opa(s->glow[0], (lv_opa_t)(18 + 47 * k / 100), 0);
            lv_obj_set_style_bg_opa(s->glow[1], (lv_opa_t)(26 + 54 * k / 100), 0);
            lv_obj_set_style_bg_opa(s->glow[2], (lv_opa_t)(40 + 50 * k / 100), 0);
        }
        lv_obj_set_size(s->glow[0], d0, d0);
        lv_obj_set_pos(s->glow[0], CX - d0 / 2, CY - d0 / 2);
        lv_obj_set_size(s->glow[1], d1, d1);
        lv_obj_set_pos(s->glow[1], CX - d1 / 2, CY - d1 / 2);
        lv_obj_set_size(s->glow[2], d2, d2);
        lv_obj_set_pos(s->glow[2], CX - d2 / 2, CY - d2 / 2);
        lv_obj_set_size(s->star, dc, dc);
        lv_obj_set_pos(s->star, CX - dc / 2, CY - dc / 2);
        lv_obj_clear_flag(s->glow[0], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s->glow[1], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s->glow[2], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s->star, LV_OBJ_FLAG_HIDDEN);
    }
    else
    {
        lv_obj_add_flag(s->glow[0], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s->glow[1], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s->glow[2], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s->star, LV_OBJ_FLAG_HIDDEN);
    }

    /* Flash. */
    {
        int opa = 0;

        if (t >= T_FLASH && t < T_FLASH + 1000)
        {
            int e = t - T_FLASH;

            if (e < 120)
                opa = e * 255 / 120;
            else
                opa = 255 - (e - 120) * 255 / 880;
        }
        lv_obj_set_style_bg_opa(s->flash, (lv_opa_t)opa, 0);
    }

    /* Ondas de choque. */
    for (i = 0; i < 3; i++)
    {
        int ini = T_FLASH + 120 + i * 230;
        int dur = 1500;

        if (t >= ini && t < ini + dur)
        {
            int e = t - ini;
            int d = 12 + e * 380 / dur;

            lv_obj_set_size(s->rings[i], d, d);
            lv_obj_set_pos(s->rings[i], CX - d / 2, CY - d / 2);
            lv_obj_set_style_border_opa(s->rings[i],
                (lv_opa_t)(220 * (dur - e) / dur), 0);
            lv_obj_clear_flag(s->rings[i], LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_add_flag(s->rings[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    /* Escombros. */
    for (i = 0; i < NPART; i++)
    {
        int ini = T_FLASH + 80 + s->pdel[i];
        int de = t - ini;

        if (de < 0 || t > 11500)
        {
            lv_obj_add_flag(s->part[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        {
            int r = (s->pspd[i] * de) / (de + 420);
            int deg = s->pang[i] / 1000;
            int x = CX + r * icos(deg) / 1000;
            int y = CY + r * isin(deg) / 1000;
            int opa = 255 - de * 255 / 8500;

            if (opa < 0)
                opa = 0;
            lv_obj_set_pos(s->part[i], x - s->psz[i] / 2,
                           y - s->psz[i] / 2);
            lv_obj_set_style_bg_opa(s->part[i], (lv_opa_t)opa, 0);
            lv_obj_clear_flag(s->part[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    /* Nebulosa (se actualiza cada 3 fotogramas para aligerar). */
    if ((s->frame % 3) == 0)
    {
        for (i = 0; i < NNEB; i++)
        {
            int ini = 3100 + i * 160;
            int e = t - ini;

            if (e < 0)
            {
                lv_obj_add_flag(s->neb[i], LV_OBJ_FLAG_HIDDEN);
                continue;
            }
            {
                int grow = 900;
                int d = NEB_D[i] * (e < grow ? e : grow) / grow;
                int drift = e / 200;
                int x = CX + NEB_X[i] + NEB_X[i] * drift / 140;
                int y = CY + NEB_Y[i] + NEB_Y[i] * drift / 140;
                int opa = 70;

                if (e < grow)
                    opa = 70 * e / grow;
                if (t > 12000)
                    opa = 70 * (CICLO - t) / 2000;
                if (opa < 0)
                    opa = 0;
                if (d < 4)
                    d = 4;
                lv_obj_set_size(s->neb[i], d, d);
                lv_obj_set_pos(s->neb[i], x - d / 2, y - d / 2);
                lv_obj_set_style_bg_opa(s->neb[i], (lv_opa_t)opa, 0);
                lv_obj_clear_flag(s->neb[i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }

    /* Pulsar. */
    if (t > 4800)
    {
        int pul = isin((t / 4) % 360);
        int gd = 46 + pul * 8 / 1000;
        int gopa = 24 + (pul + 1000) * 18 / 2000;
        int bopa = 70 + (pul + 1000) * 50 / 2000;

        if (t > 13000)
        {
            int k = (CICLO - t) * 100 / 1000;

            gopa = gopa * k / 100;
            bopa = bopa * k / 100;
        }
        lv_obj_set_size(s->core_glow, gd, gd);
        lv_obj_set_pos(s->core_glow, CX - gd / 2, CY - gd / 2);
        lv_obj_set_style_bg_opa(s->core_glow, (lv_opa_t)gopa, 0);
        lv_obj_clear_flag(s->core_glow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s->core, LV_OBJ_FLAG_HIDDEN);

        lv_obj_set_style_bg_opa(s->beam_h, (lv_opa_t)bopa, 0);
        lv_obj_set_style_bg_opa(s->beam_v, (lv_opa_t)bopa, 0);
        lv_obj_set_style_transform_angle(s->spikes, (t / 3) % 3600, 0);
        lv_obj_clear_flag(s->spikes, LV_OBJ_FLAG_HIDDEN);
    }
    else
    {
        lv_obj_add_flag(s->core_glow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s->core, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s->spikes, LV_OBJ_FLAG_HIDDEN);
    }

    /* Fundido de entrada y salida del bucle. */
    {
        int opa = 0;

        if (t < 350)
            opa = 255 - t * 255 / 350;
        else if (t > CICLO - 500)
            opa = (t - (CICLO - 500)) * 255 / 500;
        lv_obj_set_style_bg_opa(s->fade, (lv_opa_t)opa, 0);
    }

    /* Fase, progreso y timecode. */
    {
        static const char *fases[4] = { "Estrella", "Colapso",
                                        "Explosion", "Resto" };
        int f = t < 2000 ? 0 : t < T_FLASH ? 1 : t < 6500 ? 2 : 3;

        if (f != s->fase)
        {
            s->fase = f;
            lv_label_set_text(s->lbl_fase, fases[f]);
        }
    }

    {
        int w = t * 250 / CICLO;
        int sec = t / 1000;

        if (w < 3)
            w = 3;
        lv_obj_set_width(s->fill, w);
        if (sec != s->last_sec)
        {
            char tc[10];

            s->last_sec = sec;
            snprintf(tc, sizeof(tc), "0:%02d", sec);
            lv_label_set_text(s->lbl_time, tc);
        }
    }
}

/* ---------- animacion ---------- */

static void anim_cb(lv_timer_t *tm)
{
    sn_t *s = S;

    (void)tm;
    if (!s)
        return;

    s->frame++;
    if ((s->frame % 8) == 0)
    {
        int visible = ((s->frame / 8) % 2) == 0;

        lv_obj_set_style_bg_opa(s->rec,
            visible ? LV_OPA_COVER : (lv_opa_t)60, 0);
    }

    if (s->paused)
        return;

    s->t += 50 * s->speed;
    if (s->t >= CICLO)
        s->t %= CICLO;
    pinta(s);
}

/* ---------- liberacion ---------- */

static void sn_borrar(lv_event_t *e)
{
    sn_t *s = (sn_t *)lv_event_get_user_data(e);

    if (s && s->tm)
        lv_timer_del(s->tm);
    if (S == s)
        S = NULL;
    if (s)
        psram_free(s);
}

/* ---------- entrada principal ---------- */

lv_obj_t *app_supernova(lv_obj_t *parent)
{
    sn_t *s = (sn_t *)psram_malloc(sizeof(*s));

    if (!s)
        return NULL;
    memset(s, 0, sizeof(*s));
    S = s;
    s->speed = 1;
    s->fase = -1;
    s->last_sec = -1;

    crear_escena(s, parent);
    crear_ui(s);

    lv_obj_add_event_cb(s->v, sn_borrar, LV_EVENT_DELETE, s);

    pinta(s);
    s->tm = lv_timer_create(anim_cb, 50, s);

    return s->v;
}
