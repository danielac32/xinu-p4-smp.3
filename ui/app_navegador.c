/* =====================================================================
 * app_navegador.c — vista fiel a navegador.html (320x480).
 * Barra "Navegador", direccion con boton Ir, pagina blanca con sitebar,
 * hero degradado, tres tarjetas y toolbar con 5 mandos.
 * Funcion real: escribir una URL y pulsar Ir carga una de las paginas
 * simuladas; < y > recorren el historial, el boton de casa vuelve a la
 * pagina inicial y los otros dos abren un panel de pestanas/informacion.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define BG_TOP   0x121B2FUL
#define BG_BOT   0x0B1220UL
#define TEXTO    0xEAF2FFUL
#define CLARO    0xD9E7FFUL
#define MUTED    0x9FB3D1UL
#define AZUL     0x4DA3FFUL
#define DOC_BG   0xF8FAFCUL
#define DOC_TXT  0x0F172AUL
#define DOC_MUT  0x475569UL
#define DOC_BD   0xE2E8F0UL
#define HERO_A   0x2563EBUL
#define HERO_B   0x7C3AEDUL
#define CHIP_BG  0xE0E7FFUL
#define CHIP_TX  0x3730A3UL
#define TOOL_TX  0xC7D7F2UL

typedef struct {
    const char *url;
    const char *site;
    const char *titulo;
    const char *bajada;
    const char *t[3];
    const char *p[3];
    const char *chips;
    uint32_t hero_a, hero_b;
} pagina;

static const pagina PAG[4] = {
    { "https://docs.example.com/esp32", "ESP32-P4 Docs",
      "Bienvenido a ESP32-P4",
      "Panel tactil 3.5\", Wi-Fi 6 y alto rendimiento para HMI embebido.",
      { "Primeros pasos", "Apps recomendadas", "Red y servicios" },
      { "Configura Wi-Fi, actualiza firmware por OTA y prueba la pantalla tactil.",
        "",
        "Servidor web local, cliente REST y sincronizacion en la nube." },
      "Dashboard  IoT MQTT  Sensores  Archivos", HERO_A, HERO_B },
    { "https://example.com", "Example Domain",
      "Example Domain",
      "Dominio reservado para ejemplos y documentacion.",
      { "Este dominio", "Usos", "Contacto" },
      { "Este sitio sirve para mostrar el navegador local del panel.",
        "No se conecta a Internet: las paginas estan simuladas.",
        "Toca la direccion para escribir otra URL." },
      "Example  Docs  Local  Test", 0x334155UL, 0x475569UL },
    { "https://esp32.local", "ESP32-P4 Local",
      "Panel del dispositivo",
      "Servidor web local escuchando en el puerto 80.",
      { "Estado", "GPIO", "Red" },
      { "SMP activo, dos nucleos y LVGL refrescando la pantalla.",
        "8 pines disponibles, tactil I2C y audio I2S.",
        "Wi-Fi 6 con DHCP y resolucion de nombres local." },
      "HTTP  REST  MQTT  OTA", 0x0F766EUL, 0x0369A1UL },
    { "https://xinu.local", "Xinu Shell",
      "Embedded Xinu",
      "Kernel baremetal para RISC-V con SMP y consola serial.",
      { "Kernel", "Apps", "Audio" },
      { "Probef, SMP, red y dispositivos montados en el p4.",
        "32 apps LVGL cargadas desde el dashboard.",
        "ES8311 a 48 kHz con entrada y salida PCM." },
      "shell  ps  smp  audio", 0x7C2D12UL, 0xB45309UL },
};

typedef struct {
    int actual, nhist, hpos, hist[8];
    lv_obj_t *url, *site, *hero_t, *hero_p, *hero;
    lv_obj_t *tit[3], *par[3], *chips;
    lv_obj_t *menu;
    char texto[64];
} nav_st;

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
                     uint32_t c, const lv_font_t *f, int w)
{
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f ? f : &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    if (w) {
        lv_obj_set_width(l, w);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(l, LV_OBJ_FLAG_EVENT_BUBBLE);
    return l;
}

static lv_obj_t *caja(lv_obj_t *p, int x, int y, int w, int h, uint32_t c)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_clean(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(c), 0);
    return o;
}

static void cargar(nav_st *s, int n, int guardar)
{
    if (n < 0 || n >= 4) return;
    s->actual = n;
    const pagina *p = &PAG[n];
    lv_textarea_set_text(s->url, p->url);
    lv_label_set_text(s->site, p->site);
    lv_label_set_text(s->hero_t, p->titulo);
    lv_label_set_text(s->hero_p, p->bajada);
    lv_obj_set_style_bg_color(s->hero, lv_color_hex(p->hero_a), 0);
    lv_obj_set_style_bg_grad_color(s->hero, lv_color_hex(p->hero_b), 0);
    for (int i = 0; i < 3; i++)
    {
        lv_label_set_text(s->tit[i], p->t[i]);
        lv_label_set_text(s->par[i], p->p[i]);
    }
    lv_label_set_text(s->chips, p->chips);
    if (guardar && s->nhist < 8 && (s->hpos == 0 ||
        s->hist[s->hpos-1] != n)) {
        s->hist[s->nhist++] = n;
        s->hpos = s->nhist;
    }
}

static void ir_event(lv_event_t *e)
{
    nav_st *s = (nav_st *)lv_event_get_user_data(e);
    if (!s) return;
    const char *u = lv_textarea_get_text(s->url);
    int n = 0;
    if (strstr(u, "example.com")) n = 1;
    else if (strstr(u, "esp32.local")) n = 2;
    else if (strstr(u, "xinu.local")) n = 3;
    else if (strstr(u, "/esp32")) n = 0;
    else {
        /* cualquier otra direccion cae en la pagina de ejemplo */
        n = 1;
    }
    cargar(s, n, 1);
    lv_obj_add_flag(s->menu, LV_OBJ_FLAG_HIDDEN);
}

static void nav_event(lv_event_t *e)
{
    nav_st *s = (nav_st *)lv_event_get_user_data(e);
    if (!s) return;
    int i = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    if (i == 0 && s->hpos > 1) cargar(s, s->hist[--s->hpos - 1], 0);
    else if (i == 1 && s->hpos < s->nhist - 1) cargar(s, s->hist[++s->hpos], 0);
    else if (i == 2) { s->nhist = 0; s->hpos = 0; cargar(s, 0, 1); }
    else if (i == 3) {
        if (lv_obj_has_flag(s->menu, LV_OBJ_FLAG_HIDDEN))
            lv_obj_clear_flag(s->menu, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s->menu, LV_OBJ_FLAG_HIDDEN);
    } else {
        /* el ultimo mando muestra el mismo panel de opciones */
        lv_obj_clear_flag(s->menu, LV_OBJ_FLAG_HIDDEN);
    }
}

static void menu_event(lv_event_t *e)
{
    nav_st *s = (nav_st *)lv_event_get_user_data(e);
    if (!s) return;
    int n = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));
    cargar(s, n, 1);
    lv_obj_add_flag(s->menu, LV_OBJ_FLAG_HIDDEN);
}

static void borrar(lv_event_t *e)
{
    nav_st *s = (nav_st *)lv_event_get_user_data(e);
    if (s) psram_free(s);
}

lv_obj_t *app_navegador(lv_obj_t *parent)
{
    nav_st *s = (nav_st *)psram_malloc(sizeof(*s));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));

    lv_obj_t *v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(BG_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(BG_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_add_event_cb(v, borrar, LV_EVENT_DELETE, s);

    /* .bar */
    lv_obj_t *bar = caja(v, 0, 0, 320, 34, BG_TOP);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0x202B3AUL), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lbl(bar, 10, 9, "Navegador", TEXTO, &lv_font_montserrat_14, 0);
    lbl(bar, 212, 12, "Wi-Fi 6 - HTTPS", MUTED, &lv_font_unscii_8, 0);

    /* .addr */
    s->url = lv_textarea_create(v);
    lv_obj_set_pos(s->url, 10, 40);
    lv_obj_set_size(s->url, 260, 30);
    lv_clean(s->url);
    lv_obj_set_style_bg_color(s->url, lv_color_hex(0x1A2538UL), 0);
    lv_obj_set_style_border_width(s->url, 1, 0);
    lv_obj_set_style_border_color(s->url, lv_color_hex(0x27344AUL), 0);
    lv_obj_set_style_radius(s->url, 10, 0);
    lv_obj_set_style_pad_left(s->url, 8, 0);
    lv_obj_set_style_pad_top(s->url, 8, 0);
    lv_obj_set_style_text_font(s->url, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(s->url, lv_color_hex(CLARO), 0);
    lv_textarea_set_one_line(s->url, true);
    lv_textarea_set_max_length(s->url, 60);
    lv_obj_t *go = caja(v, 276, 40, 34, 30, 0x1D3A57UL);
    lv_obj_set_style_radius(go, 10, 0);
    lv_obj_add_flag(go, LV_OBJ_FLAG_CLICKABLE);
    lbl(go, 0, 7, ">", TEXTO, &lv_font_montserrat_14, 34);
    lv_obj_add_event_cb(go, ir_event, LV_EVENT_CLICKED, s);

    /* .page */
    lv_obj_t *page = caja(v, 10, 76, 300, 366, DOC_BG);
    lv_obj_set_style_radius(page, 12, 0);
    lv_obj_t *sb = caja(page, 0, 0, 300, 34, DOC_TXT);
    s->site = lbl(sb, 10, 10, "ESP32-P4 Docs", TEXTO,
                  &lv_font_montserrat_14, 0);

    s->hero = caja(page, 0, 34, 300, 62, HERO_A);
    lv_obj_set_style_bg_grad_color(s->hero, lv_color_hex(HERO_B), 0);
    lv_obj_set_style_bg_grad_dir(s->hero, LV_GRAD_DIR_HOR, 0);
    s->hero_t = lbl(s->hero, 12, 8, "Bienvenido a ESP32-P4", TEXTO,
                    &lv_font_montserrat_14, 0);
    s->hero_p = lbl(s->hero, 12, 32,
                    "Panel tactil 3.5\", Wi-Fi 6 y alto rendimiento para HMI embebido.",
                    TEXTO, &lv_font_unscii_8, 276);

    static const int cy[3] = { 106, 190, 274 };
    for (int i = 0; i < 3; i++)
    {
        lv_obj_t *c = caja(page, 10, cy[i], 280, 76, 0xFFFFFFUL);
        lv_obj_set_style_radius(c, 10, 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(DOC_BD), 0);
        s->tit[i] = lbl(c, 8, 7, "", DOC_TXT, &lv_font_montserrat_14, 0);
        s->par[i] = lbl(c, 8, 28, "", DOC_MUT, &lv_font_unscii_8, 264);
        if (i == 1) {
            lv_obj_add_flag(s->par[i], LV_OBJ_FLAG_HIDDEN);
            s->chips = lbl(c, 8, 28, "", CHIP_TX, &lv_font_unscii_8, 264);
            lv_obj_set_style_bg_opa(s->chips, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(s->chips, lv_color_hex(CHIP_BG), 0);
            lv_obj_set_style_radius(s->chips, 8, 0);
            lv_obj_set_height(s->chips, 36);
        }
    }

    /* .toolbar */
    caja(v, 0, 442, 320, 1, 0x202B3AUL);
    static const char *mand[5] = { "<", ">", "^", "[]", "..." };
    for (int i = 0; i < 5; i++)
    {
        lv_obj_t *b = caja(v, 12 + i * 60, 448, 50, 28, BG_TOP);
        lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(b, (void *)(intptr_t)i);
        lbl(b, 0, 6, mand[i], TOOL_TX, &lv_font_montserrat_14, 50);
        lv_obj_add_event_cb(b, nav_event, LV_EVENT_CLICKED, s);
    }

    /* panel de pestanas (oculto al principio) */
    s->menu = caja(v, 16, 120, 288, 244, 0x111C2CUL);
    lv_obj_set_style_radius(s->menu, 12, 0);
    lv_obj_set_style_border_width(s->menu, 1, 0);
    lv_obj_set_style_border_color(s->menu, lv_color_hex(0x2A3B55UL), 0);
    lbl(s->menu, 12, 12, "Pestanas y paginas", TEXTO,
        &lv_font_montserrat_14, 0);
    for (int i = 0; i < 4; i++)
    {
        lv_obj_t *b = caja(s->menu, 12, 48 + i * 42, 264, 34, 0x1B2940UL);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(b, (void *)(intptr_t)i);
        lbl(b, 8, 10, PAG[i].url, TEXTO, &lv_font_unscii_8, 248);
        lv_obj_add_event_cb(b, menu_event, LV_EVENT_CLICKED, s);
    }
    lv_obj_add_flag(s->menu, LV_OBJ_FLAG_HIDDEN);

    cargar(s, 0, 1);
    return v;
}
