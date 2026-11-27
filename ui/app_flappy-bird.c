/* =====================================================================
 * app_flappy-bird.c — vista fiel a flappy-bird.html:
 * cielo azul->verde al 60%, HUD con score a la izquierda y MEJOR a la
 * derecha, dos nubes con su circulo, dos pares de tuberias con cap,
 * pajaro con pico/ojo/ala, suelo marron con franja de pasto a rayas y
 * "TOCA PARA VOLAR / Evita las tuberias".
 * Reglas: gravedad, salto al tocar, colision con tubo o suelo = fin,
 * punto al pasar un par.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

/* colores del HTML */
#define SKY1      0x38BDF8UL
#define SKY2      0x7DD3FCUL
#define SKY3      0xBAE6FDUL
#define VERDE_SKY 0x86EFACUL
#define VERDE     0x4ADE80UL
#define PIPE1     0x16A34AUL
#define PIPE2     0x4ADE80UL
#define PIPE_BD   0x166534UL
#define CAP1      0x15803DUL
#define CAP2      0x4ADE80UL
#define BIRD      0xFACC15UL
#define BIRD_BD   0xA16207UL
#define BEAK      0xFB923CUL
#define EYE       0x111111UL
#define WING      0xFDE68AUL
#define GROUND1   0xD97706UL
#define GROUND2   0x92400EUL
#define GRASS1    0x65A30DUL
#define GRASS2    0x84CC16UL
#define BLANCO    0xFFFFFFUL

#define ANCHO 320
#define ALTO  480
#define SUELO_Y 410          /* ground: height 70, bottom 0 */
#define HUECO   120          /* 410-170-120 = 120 y 410-210-80 = 120 */
#define PIPE_W  52
#define CAP_W   60
#define CAP_H   22
/* pajaro 34x26 en left 90 */
#define BIRD_X  90
#define BIRD_W  34
#define BIRD_H  26

typedef struct {
    int y, y_q, vel;          /* vel en px/s, y_q en cuartos de pixel */
    uint32_t ultimo_tick;
    int tx[2], tx_q[2];      /* x de cada tubo, en px y en cuartos */
    int htop[2];             /* altura del tubo superior */
    int pasado[2];           /* el par ya fue contado */
    int pts, best, vivo;
    lv_obj_t *bird;
    lv_obj_t *up[2], *dn[2], *capu[2], *capd[2];
    lv_obj_t *score, *best_lbl, *mensaje;
    lv_timer_t *timer;
} fl_state;
static fl_state *g_fl;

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
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

/* define un tubo nuevo: superior de htop, inferior con hueco de 120 */
static void nuevo_tubo(fl_state *s, int i, int x)
{
    s->tx[i] = x;
    s->tx_q[i] = x * 4;
    s->htop[i] = 70 + rand() % 100;      /* 70..169 */
    s->pasado[i] = 0;
}

static void actualizar(fl_state *s)
{
    lv_obj_set_y(s->bird, s->y);
    for (int i = 0; i < 2; i++)
    {
        int htop = s->htop[i];
        int ydn = htop + HUECO;          /* borde superior del tubo inferior */
        int hdn = SUELO_Y - ydn;
        /* superior: de 0 a htop; cap sobresale 2px abajo */
        lv_obj_set_pos(s->up[i], s->tx[i], 0);
        lv_obj_set_size(s->up[i], PIPE_W, htop);
        lv_obj_set_pos(s->capu[i], s->tx[i] - 4, htop - CAP_H + 2);
        /* inferior: cap sobresale 2px arriba */
        lv_obj_set_pos(s->dn[i], s->tx[i], ydn);
        lv_obj_set_size(s->dn[i], PIPE_W, hdn);
        lv_obj_set_pos(s->capd[i], s->tx[i] - 4, ydn - 2);
    }
    char b[12];
    snprintf(b, sizeof b, "%d", s->pts);
    lv_label_set_text(s->score, b);
    snprintf(b, sizeof b, "%d", s->best);
    lv_label_set_text(s->best_lbl, b);
}

static void terminar(fl_state *s)
{
    s->vivo = 0;
    lv_label_set_text(s->mensaje, "FIN - TOCA PARA REINICIAR");
}

/* tiempos del ELF de referencia (examples/p4-elfsdk/apps/flappy/flappy.c):
 * V_FLAP 260 px/s, V_GRAV 1000 px/s^2, VY_MAX 420 px/s, tubos 105 px/s.
 * El salto mide V_FLAP^2/(2*V_GRAV) = ~34 px y tarda 0,26 s en llegar al
 * apice.  Se integra con dt real en ms para que el ritmo no dependa de
 * la frecuencia con que LVGL llame al timer. */
#define V_FLAP    260
#define V_GRAV    1000
#define VY_MAX    420
#define VELO_PIPE 105

static void tick(lv_timer_t *t)
{
    fl_state *s = g_fl;
    uint32_t ahora;
    int dt;
    (void)t;
    if (!s) return;

    ahora = lv_tick_get();
    dt = (int)(ahora - s->ultimo_tick);
    s->ultimo_tick = ahora;
    if (dt > 40) dt = 40;        /* mismo tope que el ELF */
    if (!s->vivo || dt <= 0) return;

    s->vel += (V_GRAV * dt) / 1000;
    if (s->vel > VY_MAX) s->vel = VY_MAX;
    s->y_q += (s->vel * dt * 4) / 1000;
    s->y = s->y_q >> 2;
    if (s->y < 0) { s->y = 0; s->y_q = 0; s->vel = 0; }

    /* suelo */
    if (s->y + BIRD_H >= SUELO_Y) { terminar(s); actualizar(s); return; }

    for (int i = 0; i < 2; i++)
    {
        s->tx_q[i] -= (VELO_PIPE * dt * 4) / 1000;
        s->tx[i] = s->tx_q[i] >> 2;
        /* pasó el par: un solo punto cuando el tubo queda atras */
        if (!s->pasado[i] && s->tx[i] + PIPE_W < BIRD_X)
        {
            s->pasado[i] = 1;
            s->pts++;
            if (s->pts > s->best) s->best = s->pts;
        }
        if (s->tx[i] < -CAP_W)
        {
            nuevo_tubo(s, i, 340);
        }
        /* colision: rango horizontal del pajaro contra el tubo */
        if (s->tx[i] < BIRD_X + BIRD_W && s->tx[i] + PIPE_W > BIRD_X)
        {
            if (s->y < s->htop[i] ||
                s->y + BIRD_H > s->htop[i] + HUECO)
            {
                terminar(s);
            }
        }
    }
    actualizar(s);
}

static void tocar(lv_event_t *e)
{
    fl_state *s = g_fl;
    (void)e;
    if (!s) return;
    if (!s->vivo)
    {
        s->vivo = 1;
        s->y = 180;
        s->y_q = 180 * 4;
        s->vel = 0;
        s->ultimo_tick = lv_tick_get();
        s->pts = 0;
        nuevo_tubo(s, 0, 170);
        nuevo_tubo(s, 1, 260);
        lv_label_set_text(s->mensaje, "TOCA PARA VOLAR");
    }
    s->vel = -V_FLAP;            /* impulso del ELF: 260 px/s */
}

static void borrar_timer(lv_event_t *e)
{
    lv_timer_t *tm = (lv_timer_t *)lv_event_get_user_data(e);
    if (tm) lv_timer_del(tm);
}

lv_obj_t *app_flappy_bird(lv_obj_t *parent)
{
    fl_state *s = (fl_state *)malloc(sizeof(fl_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_fl = s;
    /* arranca en espera: el primer toque inicia la partida y da el primer aletazo */
    s->y = 180; s->y_q = 180 * 4; s->vivo = 0; s->best = 27;
    s->ultimo_tick = lv_tick_get();
    nuevo_tubo(s, 0, 170);
    nuevo_tubo(s, 1, 260);

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, ANCHO, ALTO);
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(SKY1), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(SKY3), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* a partir del 60% (288px) el cielo se vuelve verde */
    lv_obj_t *verde = lv_obj_create(v);
    lv_obj_set_pos(verde, 0, 288);
    lv_obj_set_size(verde, ANCHO, ALTO - 288);
    lv_clean(verde);
    lv_obj_set_style_bg_color(verde, lv_color_hex(VERDE_SKY), 0);
    lv_obj_set_style_bg_grad_color(verde, lv_color_hex(VERDE), 0);
    lv_obj_set_style_bg_grad_dir(verde, LV_GRAD_DIR_VER, 0);

    /* HUD: score a la izquierda, MEJOR / numero a la derecha */
    s->score = lbl(v, 12, 4, "0", BLANCO, &lv_font_montserrat_26);
    lbl(v, 250, 6, "MEJOR", BLANCO, &lv_font_unscii_8);
    s->best_lbl = lbl(v, 272, 20, "27", BLANCO, &lv_font_montserrat_14);

    /* nubes: cuerpo + circulo superior (c1 70x22 @20,50 / c2 60x18 @230,90) */
    lv_obj_t *n1 = lv_obj_create(v);
    lv_obj_set_pos(n1, 20, 50); lv_obj_set_size(n1, 70, 22); lv_clean(n1);
    lv_obj_set_style_radius(n1, 999, 0);
    lv_obj_set_style_bg_color(n1, lv_color_hex(BLANCO), 0);
    lv_obj_set_style_bg_opa(n1, LV_OPA_80, 0);
    lv_obj_t *n1c = lv_obj_create(v);
    lv_obj_set_pos(n1c, 30, 36); lv_obj_set_size(n1c, 34, 34); lv_clean(n1c);
    lv_obj_set_style_radius(n1c, 999, 0);
    lv_obj_set_style_bg_color(n1c, lv_color_hex(BLANCO), 0);
    lv_obj_set_style_bg_opa(n1c, LV_OPA_80, 0);

    lv_obj_t *n2 = lv_obj_create(v);
    lv_obj_set_pos(n2, 230, 90); lv_obj_set_size(n2, 60, 18); lv_clean(n2);
    lv_obj_set_style_radius(n2, 999, 0);
    lv_obj_set_style_bg_color(n2, lv_color_hex(BLANCO), 0);
    lv_obj_set_style_bg_opa(n2, LV_OPA_80, 0);
    lv_obj_t *n2c = lv_obj_create(v);
    lv_obj_set_pos(n2c, 262, 78); lv_obj_set_size(n2c, 28, 28); lv_clean(n2c);
    lv_obj_set_style_radius(n2c, 999, 0);
    lv_obj_set_style_bg_color(n2c, lv_color_hex(BLANCO), 0);
    lv_obj_set_style_bg_opa(n2c, LV_OPA_80, 0);

    /* tuberias con degradado horizontal y borde verde oscuro */
    for (int i = 0; i < 2; i++)
    {
        s->up[i] = lv_obj_create(v);
        lv_clean(s->up[i]);
        lv_obj_set_style_bg_color(s->up[i], lv_color_hex(PIPE1), 0);
        lv_obj_set_style_bg_grad_color(s->up[i], lv_color_hex(PIPE2), 0);
        lv_obj_set_style_bg_grad_dir(s->up[i], LV_GRAD_DIR_HOR, 0);
        lv_obj_set_style_border_width(s->up[i], 2, 0);
        lv_obj_set_style_border_color(s->up[i], lv_color_hex(PIPE_BD), 0);
        lv_obj_set_style_radius(s->up[i], 4, 0);

        s->dn[i] = lv_obj_create(v);
        lv_clean(s->dn[i]);
        lv_obj_set_style_bg_color(s->dn[i], lv_color_hex(PIPE1), 0);
        lv_obj_set_style_bg_grad_color(s->dn[i], lv_color_hex(PIPE2), 0);
        lv_obj_set_style_bg_grad_dir(s->dn[i], LV_GRAD_DIR_HOR, 0);
        lv_obj_set_style_border_width(s->dn[i], 2, 0);
        lv_obj_set_style_border_color(s->dn[i], lv_color_hex(PIPE_BD), 0);
        lv_obj_set_style_radius(s->dn[i], 4, 0);

        s->capu[i] = lv_obj_create(v);
        lv_clean(s->capu[i]); lv_obj_set_size(s->capu[i], CAP_W, CAP_H);
        lv_obj_set_style_radius(s->capu[i], 5, 0);
        lv_obj_set_style_bg_color(s->capu[i], lv_color_hex(CAP1), 0);
        lv_obj_set_style_bg_grad_color(s->capu[i], lv_color_hex(CAP2), 0);
        lv_obj_set_style_bg_grad_dir(s->capu[i], LV_GRAD_DIR_HOR, 0);
        lv_obj_set_style_border_width(s->capu[i], 2, 0);
        lv_obj_set_style_border_color(s->capu[i], lv_color_hex(PIPE_BD), 0);

        s->capd[i] = lv_obj_create(v);
        lv_clean(s->capd[i]); lv_obj_set_size(s->capd[i], CAP_W, CAP_H);
        lv_obj_set_style_radius(s->capd[i], 5, 0);
        lv_obj_set_style_bg_color(s->capd[i], lv_color_hex(CAP1), 0);
        lv_obj_set_style_bg_grad_color(s->capd[i], lv_color_hex(CAP2), 0);
        lv_obj_set_style_bg_grad_dir(s->capd[i], LV_GRAD_DIR_HOR, 0);
        lv_obj_set_style_border_width(s->capd[i], 2, 0);
        lv_obj_set_style_border_color(s->capd[i], lv_color_hex(PIPE_BD), 0);
    }

    /* pajaro: cuerpo amarillo, pico naranja, ojo negro, ala clara */
    s->bird = lv_obj_create(v);
    lv_obj_set_pos(s->bird, BIRD_X, s->y);
    lv_obj_set_size(s->bird, BIRD_W, BIRD_H);
    lv_clean(s->bird);
    lv_obj_set_style_radius(s->bird, 12, 0);
    lv_obj_set_style_bg_color(s->bird, lv_color_hex(BIRD), 0);
    lv_obj_set_style_border_width(s->bird, 2, 0);
    lv_obj_set_style_border_color(s->bird, lv_color_hex(BIRD_BD), 0);

    lv_obj_t *pico = lv_obj_create(s->bird);
    lv_obj_set_pos(pico, BIRD_W - 8, 10); lv_obj_set_size(pico, 10, 8); lv_clean(pico);
    lv_obj_set_style_radius(pico, 4, 0);
    lv_obj_set_style_bg_color(pico, lv_color_hex(BEAK), 0);
    lv_obj_set_style_border_width(pico, 2, 0);
    lv_obj_set_style_border_color(pico, lv_color_hex(BIRD_BD), 0);

    lv_obj_t *ojo = lv_obj_create(s->bird);
    lv_obj_set_pos(ojo, BIRD_W - 13, 5); lv_obj_set_size(ojo, 6, 6); lv_clean(ojo);
    lv_obj_set_style_radius(ojo, 3, 0);
    lv_obj_set_style_bg_color(ojo, lv_color_hex(EYE), 0);

    lv_obj_t *ala = lv_obj_create(s->bird);
    lv_obj_set_pos(ala, 6, 12); lv_obj_set_size(ala, 14, 10); lv_clean(ala);
    lv_obj_set_style_radius(ala, 5, 0);
    lv_obj_set_style_bg_color(ala, lv_color_hex(WING), 0);
    lv_obj_set_style_border_width(ala, 1, 0);
    lv_obj_set_style_border_color(ala, lv_color_hex(BIRD_BD), 0);

    /* suelo: 70px marron, borde verde de 4px y franja de pasto a rayas */
    lv_obj_t *suelo = lv_obj_create(v);
    lv_obj_set_pos(suelo, 0, SUELO_Y);
    lv_obj_set_size(suelo, ANCHO, ALTO - SUELO_Y);
    lv_clean(suelo);
    lv_obj_set_style_bg_color(suelo, lv_color_hex(GROUND1), 0);
    lv_obj_set_style_bg_grad_color(suelo, lv_color_hex(GROUND2), 0);
    lv_obj_set_style_bg_grad_dir(suelo, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(suelo, 4, 0);
    lv_obj_set_style_border_color(suelo, lv_color_hex(GRASS1), 0);
    lv_obj_set_style_border_side(suelo, LV_BORDER_SIDE_TOP, 0);
    for (int x = 0; x < ANCHO; x += 36)
    {
        lv_obj_t *g = lv_obj_create(suelo);
        lv_obj_set_pos(g, x, -14); lv_obj_set_size(g, 18, 14); lv_clean(g);
        lv_obj_set_style_bg_color(g, lv_color_hex(GRASS1), 0);
        lv_obj_t *g2 = lv_obj_create(suelo);
        lv_obj_set_pos(g2, x + 18, -14); lv_obj_set_size(g2, 18, 14); lv_clean(g2);
        lv_obj_set_style_bg_color(g2, lv_color_hex(GRASS2), 0);
    }

    /* texto centrado sobre el suelo */
    s->mensaje = lbl(v, 62, 362, "TOCA PARA VOLAR", BLANCO, &lv_font_montserrat_14);
    lbl(v, 78, 380, "Evita las tuberias", BLANCO, &lv_font_unscii_8);

    lv_obj_add_event_cb(v, tocar, LV_EVENT_CLICKED, NULL);
    actualizar(s);
    s->timer = lv_timer_create(tick, 25, NULL);
    lv_obj_add_event_cb(v, borrar_timer, LV_EVENT_DELETE, s->timer);
    return v;
}
