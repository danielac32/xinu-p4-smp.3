/* =====================================================================
 * app_reproductor-musica.c — vista fiel a reproductor-musica.html (320x480).
 *
 * Misma estructura que app_radio-internet.c / app_system-monitor.c:
 * una sola raiz, objetos LVGL, fuentes unscii/montserrat y eventos de toque.
 * No usa PSRAM propia, ni timers, ni callbacks de LV_EVENT_DELETE: el estado
 * es estatico y se reinicia en cada apertura, igual que el HTML de origen.
 * ===================================================================== */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP     0x1A1033UL
#define C_BOT     0x0B1220UL
#define C_MID     0x121B2FUL
#define C_LINE    0x2A3344UL
#define C_TEXTO   0xEAF2FFUL
#define C_MUTED   0x9FB3D1UL
#define C_VERDE   0x6EE7B7UL
#define C_VERDE_B 0x1D3B33UL
#define C_MORADO  0x8B5CF6UL
#define C_PINK    0xEC4899UL
#define C_ACT_BG  0x2C1E48UL
#define C_ACT_BD  0x59418CUL
#define C_FILA_BG 0x1A2434UL
#define C_FILA_BD 0x283347UL
#define C_LILA    0xA78BFAUL
#define C_BOTON   0x222E40UL
#define C_BOTON_ON 0x4C1D95UL

typedef struct {
    lv_obj_t *titulo;
    lv_obj_t *artista;
    lv_obj_t *tiempo;
    lv_obj_t *relleno;
    lv_obj_t *play;
    lv_obj_t *shuffle;
    lv_obj_t *repeat;
    lv_obj_t *fila[5];
    int actual;
    int pos;
    int sonando;
    int aleatorio;
    int repetir;
} music_state;

static music_state S;

static const char *CANCION[5] = {
    "Lofi Focus Mix", "Midnight Drive", "Soft Piano", "Ocean Breeze",
    "Energy Boost"
};
static const char *AUTOR[5] = {
    "Chill Beats", "Neon Waves", "Relax Studio", "Ambient Lab", "Run Track"
};
static const int DUR[5] = {182, 250, 178, 224, 201};
static const char *INICIAL[5] = { "M", "G", "P", "O", "E" };
static const uint32_t THUMB[5][2] = {
    {0x334155UL, 0x475569UL}, {0x334155UL, 0x475569UL},
    {0x475569UL, 0x64748BUL}, {0x1E3A5FUL, 0x0E7490UL},
    {0x78350FUL, 0xB45309UL}
};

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

static void mmss(char *b, int n, int s)
{
    snprintf(b, n, "%02d:%02d", s / 60, s % 60);
}

static void set_btn_text(lv_obj_t *btn, const char *txt)
{
    lv_obj_t *l = btn ? lv_obj_get_child(btn, 0) : NULL;
    if (l) lv_label_set_text(l, txt);
}

static void pintar_progreso(void)
{
    char b[16];
    mmss(b, sizeof b, S.pos);
    if (S.tiempo) lv_label_set_text(S.tiempo, b);
    if (S.relleno)
        lv_obj_set_width(S.relleno, (288 * S.pos) / DUR[S.actual]);
}

static void seleccionar(int n)
{
    int i;
    if (n < 0) n = 4;
    if (n > 4) n = 0;
    S.actual = n;
    S.pos = 83;
    S.sonando = 1;
    if (S.titulo) lv_label_set_text(S.titulo, CANCION[n]);
    if (S.artista) lv_label_set_text(S.artista, AUTOR[n]);
    set_btn_text(S.play, "||");
    for (i = 0; i < 5; i++)
    {
        if (!S.fila[i]) continue;
        if (i == n)
        {
            lv_obj_set_style_bg_color(S.fila[i], lv_color_hex(C_ACT_BG), 0);
            lv_obj_set_style_border_color(S.fila[i], lv_color_hex(C_ACT_BD), 0);
        }
        else
        {
            lv_obj_set_style_bg_color(S.fila[i], lv_color_hex(C_FILA_BG), 0);
            lv_obj_set_style_border_color(S.fila[i], lv_color_hex(C_FILA_BD), 0);
        }
    }
    pintar_progreso();
}

static void cb_play(lv_event_t *e)
{
    (void)e;
    S.sonando = !S.sonando;
    set_btn_text(S.play, S.sonando ? "||" : ">");
}

static void cb_prev(lv_event_t *e)
{
    (void)e;
    seleccionar(S.actual - 1);
}

static void cb_next(lv_event_t *e)
{
    (void)e;
    seleccionar(S.actual + 1);
}

static void cb_shuffle(lv_event_t *e)
{
    (void)e;
    S.aleatorio = !S.aleatorio;
    if (S.shuffle)
        lv_obj_set_style_bg_color(S.shuffle,
            lv_color_hex(S.aleatorio ? C_BOTON_ON : C_BOTON), 0);
}

static void cb_repeat(lv_event_t *e)
{
    (void)e;
    S.repetir = !S.repetir;
    if (S.repeat)
        lv_obj_set_style_bg_color(S.repeat,
            lv_color_hex(S.repetir ? C_BOTON_ON : C_BOTON), 0);
}

static void cb_cancion(lv_event_t *e)
{
    int n = (int)(intptr_t)lv_event_get_user_data(e);
    seleccionar(n);
}

static lv_obj_t *circulo(lv_obj_t *p, int x, int y, int size,
                         uint32_t bg, const char *txt, int grande,
                         lv_event_cb_t cb)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_t *l;
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, size, size);
    clean(b);
    lv_obj_set_style_radius(b, 999, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    if (grande)
    {
        lv_obj_set_style_bg_grad_color(b, lv_color_hex(C_MORADO), 0);
        lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_HOR, 0);
    }
    l = lbl(b, 0, 0, txt, C_TEXTO, &lv_font_montserrat_14);
    lv_obj_center(l);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    return b;
}

lv_obj_t *app_reproductor_musica(lv_obj_t *parent)
{
    lv_obj_t *v, *bar, *cover, *badge, *bl, *barra, *head, *hr;
    lv_obj_t *th, *il, *dl;
    int i;
    char dur[8];

    memset(&S, 0, sizeof(S));
    S.pos = 83;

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
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_MID), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_70, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_LINE), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 9, "Musica", C_TEXTO, &lv_font_montserrat_14);
    lbl(bar, 176, 11, "Biblioteca - 128 canciones", C_MUTED,
        &lv_font_unscii_8);

    /* .now: caratula con la nota en blanco */
    cover = lv_obj_create(v);
    lv_obj_set_pos(cover, 14, 46);
    lv_obj_set_size(cover, 84, 84);
    clean(cover);
    lv_obj_set_style_radius(cover, 16, 0);
    lv_obj_set_style_bg_color(cover, lv_color_hex(C_MORADO), 0);
    lv_obj_set_style_bg_grad_color(cover, lv_color_hex(C_PINK), 0);
    lv_obj_set_style_bg_grad_dir(cover, LV_GRAD_DIR_HOR, 0);
    {
        static const int nx[3] = {44, 30, 50};
        static const int ny[3] = {20, 50, 20};
        static const int nw[3] = {6, 20, 12};
        static const int nh[3] = {38, 14, 7};
        static const int nr[3] = {3, 8, 8};
        for (i = 0; i < 3; i++)
        {
            lv_obj_t *nota = lv_obj_create(cover);
            lv_obj_set_pos(nota, nx[i], ny[i]);
            lv_obj_set_size(nota, nw[i], nh[i]);
            clean(nota);
            lv_obj_set_style_radius(nota, nr[i], 0);
            lv_obj_set_style_bg_color(nota, lv_color_hex(0xFFFFFF), 0);
        }
    }

    S.titulo = lbl(v, 110, 50, CANCION[0], C_TEXTO,
                   &lv_font_montserrat_14);
    S.artista = lbl(v, 110, 72, "Chill Beats - Album Daily Focus",
                    C_MUTED, &lv_font_unscii_8);
    badge = lv_obj_create(v);
    lv_obj_set_pos(badge, 110, 92);
    lv_obj_set_size(badge, 88, 16);
    clean(badge);
    lv_obj_set_style_radius(badge, 999, 0);
    lv_obj_set_style_bg_color(badge, lv_color_hex(C_VERDE_B), 0);
    bl = lbl(badge, 0, 3, "ALTA CALIDAD", C_VERDE, &lv_font_unscii_8);
    lv_obj_set_width(bl, 88);
    lv_obj_set_style_text_align(bl, LV_TEXT_ALIGN_CENTER, 0);

    /* .progress-wrap */
    S.tiempo = lbl(v, 14, 138, "01:23", C_MUTED, &lv_font_unscii_8);
    lbl(v, 260, 138, "03:02", C_MUTED, &lv_font_unscii_8);
    barra = lv_obj_create(v);
    lv_obj_set_pos(barra, 14, 154);
    lv_obj_set_size(barra, 288, 5);
    clean(barra);
    lv_obj_set_style_bg_color(barra, lv_color_hex(0x243144), 0);
    lv_obj_set_style_radius(barra, 999, 0);
    lv_obj_add_flag(barra, LV_OBJ_FLAG_CLICKABLE);
    S.relleno = lv_obj_create(barra);
    lv_obj_set_pos(S.relleno, 0, 0);
    lv_obj_set_size(S.relleno, 121, 5);
    clean(S.relleno);
    lv_obj_set_style_bg_color(S.relleno, lv_color_hex(C_MORADO), 0);
    lv_obj_set_style_bg_grad_color(S.relleno, lv_color_hex(C_PINK), 0);
    lv_obj_set_style_bg_grad_dir(S.relleno, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_radius(S.relleno, 999, 0);

    /* .controls */
    S.shuffle = circulo(v, 33, 170, 34, C_BOTON, "SHF", 0, cb_shuffle);
    circulo(v, 85, 170, 34, C_BOTON, "<<", 0, cb_prev);
    S.play = circulo(v, 137, 164, 46, 0x6366F1, "||", 1, cb_play);
    circulo(v, 189, 170, 34, C_BOTON, ">>", 0, cb_next);
    S.repeat = circulo(v, 241, 170, 34, C_BOTON, "RPT", 0, cb_repeat);

    /* .list-head */
    head = lv_obj_create(v);
    lv_obj_set_pos(head, 0, 216);
    lv_obj_set_size(head, 320, 24);
    clean(head);
    lv_obj_set_style_bg_opa(head, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(head, 1, 0);
    lv_obj_set_style_border_color(head, lv_color_hex(C_LINE), 0);
    lv_obj_set_style_border_side(head, LV_BORDER_SIDE_TOP, 0);
    lbl(head, 14, 6, "Lista de canciones", C_MUTED, &lv_font_unscii_8);
    hr = lbl(head, 175, 6, "Reproduciendo ahora", C_MUTED,
             &lv_font_unscii_8);
    lv_obj_set_width(hr, 130);
    lv_obj_set_style_text_align(hr, LV_TEXT_ALIGN_RIGHT, 0);

    /* .list: cinco canciones, la primera activa */
    for (i = 0; i < 5; i++)
    {
        lv_obj_t *r = lv_btn_create(v);
        lv_obj_set_pos(r, 8, 242 + i * 45);
        lv_obj_set_size(r, 304, 42);
        clean(r);
        lv_obj_set_style_radius(r, 10, 0);
        lv_obj_set_style_bg_color(r, lv_color_hex(C_FILA_BG), 0);
        lv_obj_set_style_border_width(r, 1, 0);
        lv_obj_set_style_border_color(r, lv_color_hex(C_FILA_BD), 0);

        th = lv_obj_create(r);
        lv_obj_set_pos(th, 6, 4);
        lv_obj_set_size(th, 34, 34);
        clean(th);
        lv_obj_set_style_radius(th, 8, 0);
        lv_obj_set_style_bg_color(th, lv_color_hex(THUMB[i][0]), 0);
        lv_obj_set_style_bg_grad_color(th, lv_color_hex(THUMB[i][1]), 0);
        lv_obj_set_style_bg_grad_dir(th, LV_GRAD_DIR_HOR, 0);
        il = lbl(th, 0, 9, INICIAL[i], C_TEXTO, &lv_font_montserrat_14);
        lv_obj_set_width(il, 34);
        lv_obj_set_style_text_align(il, LV_TEXT_ALIGN_CENTER, 0);

        lbl(r, 48, 4, CANCION[i], C_TEXTO, &lv_font_montserrat_14);
        lbl(r, 48, 23, AUTOR[i], C_MUTED, &lv_font_unscii_8);
        mmss(dur, sizeof dur, DUR[i]);
        dl = lbl(r, 258, 15, dur, C_MUTED, &lv_font_unscii_8);
        lv_obj_set_width(dl, 44);
        lv_obj_set_style_text_align(dl, LV_TEXT_ALIGN_RIGHT, 0);

        S.fila[i] = r;
        lv_obj_add_event_cb(r, cb_cancion, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    /* .eq: tres barras sobre la fila activa */
    {
        lv_obj_t *caja = lv_obj_create(v);
        static const int alt[3] = {6, 12, 8};
        lv_obj_set_pos(caja, 272, 254);
        lv_obj_set_size(caja, 16, 14);
        clean(caja);
        lv_obj_set_style_bg_opa(caja, LV_OPA_TRANSP, 0);
        for (i = 0; i < 3; i++)
        {
            lv_obj_t *b = lv_obj_create(caja);
            lv_obj_set_pos(b, i * 5, 12 - alt[i]);
            lv_obj_set_size(b, 3, alt[i]);
            clean(b);
            lv_obj_set_style_radius(b, 2, 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(C_LILA), 0);
        }
    }

    /* Estado inicial del HTML: pista 1, 01:23 de 03:02, en reproduccion. */
    seleccionar(0);
    return v;
}
