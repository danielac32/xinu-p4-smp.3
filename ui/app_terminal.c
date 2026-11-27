/* =====================================================================
 * app_terminal.c — vista fiel a terminal.html:
 * barra con tres puntos y titulo "bash - daniel@device", area de
 * terminal con el historial del HTML (prompt verde, ruta azul, salida
 * gris) y barra de herramientas de 12 teclas.
 * Funcional: tocar el area abre un teclado LVGL; los comandos simples
 * (help, uname, df, ip, ls, pwd, whoami, clear, date, uptime, echo)
 * se ejecutan y se muestran en el historial.  UP/DOWN recorren el
 * historial; ESC cierra el teclado.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_SCREEN  0x0B0F14UL
#define C_BAR     0x10161DUL
#define C_BD      0x1F2933UL
#define C_TEXT    0xEAF2FFUL
#define C_MUTED   0x9FB3D1UL
#define C_OUT     0xC7D2E1UL
#define C_DIM     0x7B8798UL
#define C_OK      0x6EE7B7UL
#define C_WARN    0xFCD34DUL
#define C_KEY     0x1A2330UL
#define C_RED     0xFB7185UL
#define C_YELLOW  0xFACC15UL
#define C_GREEN   0x34D399UL

#define NL  22
#define LL  72

typedef struct {
    char lines[NL - 1][LL];
    uint32_t col[NL - 1];
    lv_obj_t *line[NL - 1];
    lv_obj_t *v, *ta, *kb;
    char hist[8][48];
    int nh, hpos;
} term_state;
static term_state *g_tm;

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
    lv_obj_set_style_text_font(l, f ? f : &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_set_style_text_letter_space(l, -1, 0);
    lv_label_set_recolor(l, true);
    return l;
}

static void render(term_state *s)
{
    int i;
    for (i = 0; i < NL - 1; i++)
    {
        lv_label_set_text(s->line[i], s->lines[i]);
        lv_obj_set_style_text_color(s->line[i], lv_color_hex(s->col[i]), 0);
    }
}

static void add_line(term_state *s, const char *txt, uint32_t c)
{
    int i;
    for (i = 0; i < NL - 2; i++)
    {
        snprintf(s->lines[i], LL, "%s", s->lines[i + 1]);
        s->col[i] = s->col[i + 1];
    }
    snprintf(s->lines[NL - 2], LL, "%s", txt ? txt : "");
    s->col[NL - 2] = c;
    render(s);
}

static void ejecutar(term_state *s, const char *cmd)
{
    char b[LL], b2[LL];
    int i;

    snprintf(b, sizeof b, "#34d399 daniel@device#:#60a5fa ~#$ #eaf2ff %s#", cmd);
    add_line(s, b, C_TEXT);
    if (s->nh < 8)
    {
        snprintf(s->hist[s->nh], sizeof s->hist[0], "%s", cmd);
        s->nh++;
    }
    else
    {
        for (i = 0; i < 7; i++)
            snprintf(s->hist[i], sizeof s->hist[0], "%s", s->hist[i + 1]);
        snprintf(s->hist[7], sizeof s->hist[0], "%s", cmd);
    }
    s->hpos = s->nh;

    if (cmd[0] == '\0')
    {
        /* nada que hacer */
    }
    else if (strcmp(cmd, "help") == 0)
        add_line(s, "help uname df ip ls pwd whoami clear date uptime echo", C_OUT);
    else if (strcmp(cmd, "uname -a") == 0)
        add_line(s, "Linux device 6.8.0 armv7l GNU/Linux", C_OUT);
    else if (strcmp(cmd, "df -h /") == 0)
    {
        add_line(s, "Filesystem      Size  Used Avail Use% Mounted on", C_OUT);
        add_line(s, "/dev/mmcblk0p2   32G   23G  9.3G  71% /", C_OUT);
    }
    else if (strcmp(cmd, "ip -br addr") == 0)
    {
        add_line(s, "wlan0  UP  192.168.1.42/24", C_OK);
        add_line(s, "lo     UP  127.0.0.1/8", C_OK);
    }
    else if (strcmp(cmd, "ls") == 0)
        add_line(s, "vistas-apps/  dashboard.html", C_OUT);
    else if (strcmp(cmd, "pwd") == 0)
        add_line(s, "/home/daniel/Documentos", C_OUT);
    else if (strcmp(cmd, "whoami") == 0)
        add_line(s, "daniel", C_OUT);
    else if (strcmp(cmd, "date") == 0)
        add_line(s, "Thu Nov 19 09:40 2026 tty1", C_OUT);
    else if (strcmp(cmd, "uptime") == 0)
        add_line(s, "up 3 days,  4:12,  2 users", C_OUT);
    else if (strncmp(cmd, "echo ", 5) == 0)
        add_line(s, cmd + 5, C_OUT);
    else if (strcmp(cmd, "clear") == 0)
    {
        memset(s->lines, 0, sizeof s->lines);
        for (i = 0; i < NL - 1; i++) s->col[i] = C_TEXT;
        render(s);
        return;
    }
    else
    {
        snprintf(b2, sizeof b2, "bash: %s: no encontrado", cmd);
        add_line(s, b2, C_WARN);
    }
    add_line(s, "", C_TEXT);
}

static void teclado_event(lv_event_t *e)
{
    term_state *s = g_tm;
    const char *txt;
    if (!s) return;
    if (lv_event_get_code(e) == LV_EVENT_READY)
    {
        txt = lv_textarea_get_text(s->ta);
        ejecutar(s, txt);
        lv_textarea_set_text(s->ta, "");
    }
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
}

static void abrir_teclado(lv_event_t *e)
{
    term_state *s = g_tm;
    lv_point_t p;
    lv_indev_t *in = lv_event_get_indev(e);
    if (!s || !in || lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    lv_indev_get_point(in, &p);
    if (p.y < 36 || p.y >= 416) return;
    lv_obj_clear_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s->kb);
    lv_keyboard_set_textarea(s->kb, s->ta);
}

static void tecla_event(lv_event_t *e)
{
    term_state *s = g_tm;
    int k;
    int pos;
    if (!s) return;
    k = (int)(intptr_t)lv_event_get_user_data(e);
    switch (k)
    {
    case 0:  /* ESC */
        lv_textarea_set_text(s->ta, "");
        lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
        break;
    case 1: lv_textarea_add_char(s->ta, '/'); break;
    case 2: lv_textarea_add_char(s->ta, '-'); break;
    case 3: lv_textarea_set_cursor_pos(s->ta, 0); break;
    case 4: /* UP: historial atras */
        if (s->hpos > 0) s->hpos--;
        lv_textarea_set_text(s->ta, s->hist[s->hpos]);
        break;
    case 5: lv_textarea_set_cursor_pos(s->ta, LV_TEXTAREA_CURSOR_LAST); break;
    case 6: /* TAB */
        if (lv_textarea_get_text(s->ta)[0] == '\0')
            lv_textarea_set_text(s->ta, "uname -a");
        else if (strcmp(lv_textarea_get_text(s->ta), "uname") == 0)
            lv_textarea_set_text(s->ta, "uname -a");
        break;
    case 7: lv_textarea_set_text(s->ta, "uname -a"); break; /* CTRL */
    case 8: lv_textarea_set_text(s->ta, "df -h /"); break;  /* ALT */
    case 9:  /* LEFT */
        pos = lv_textarea_get_cursor_pos(s->ta);
        if (pos > 0) lv_textarea_set_cursor_pos(s->ta, pos - 1);
        break;
    case 10: /* DOWN: historial adelante */
        if (s->hpos < s->nh) s->hpos++;
        lv_textarea_set_text(s->ta, s->hpos == s->nh ? "" : s->hist[s->hpos]);
        break;
    case 11: /* RIGHT */
        pos = lv_textarea_get_cursor_pos(s->ta);
        lv_textarea_set_cursor_pos(s->ta, pos + 1);
        break;
    default: break;
    }
}

static void borrar_estado(lv_event_t *e)
{
    term_state *s = (term_state *)lv_event_get_user_data(e);
    if (g_tm == s) g_tm = NULL;
    psram_free(s);
}

lv_obj_t *app_terminal(lv_obj_t *parent)
{
    term_state *s;
    lv_obj_t *v, *bar, *dots, *tool, *line;
    static const char *keys[12] = { "ESC", "/", "-", "HOME", "UP", "END",
                                    "TAB", "CTRL", "ALT", "LEFT", "DOWN", "RIGHT" };
    int i;

    if (g_tm && g_tm->v) lv_obj_del(g_tm->v);
    s = (term_state *)psram_malloc(sizeof(term_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_tm = s;

    v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    s->v = v;
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_SCREEN), 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    /* barra: tres puntos, titulo y simbolo de teclado (como "⌨") */
    bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0); lv_obj_set_size(bar, 320, 34); lv_clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BAR), 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_BD), 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    dots = lv_obj_create(bar);
    lv_obj_set_pos(dots, 10, 13); lv_obj_set_size(dots, 40, 8); lv_clean(dots);
    lv_obj_set_style_bg_opa(dots, LV_OPA_TRANSP, 0);
    {
        uint32_t col[3] = { C_RED, C_YELLOW, C_GREEN };
        for (i = 0; i < 3; i++)
        {
            lv_obj_t *d = lv_obj_create(dots);
            lv_obj_set_pos(d, i * 13, 0); lv_obj_set_size(d, 8, 8); lv_clean(d);
            lv_obj_set_style_radius(d, 4, 0);
            lv_obj_set_style_bg_color(d, lv_color_hex(col[i]), 0);
        }
    }
    lbl(bar, 62, 2, "bash - daniel@device", C_MUTED, &lv_font_unscii_8);

    /* historial */
    for (i = 0; i < NL - 1; i++)
    {
        line = lbl(v, 10, 42 + i * 16, "", C_TEXT, &lv_font_unscii_8);
        s->line[i] = line;
    }
    add_line(s, "OpenCode Terminal v1.0 - ST7796 320x480", C_OUT);
    add_line(s, "Last login: Thu Nov 19 09:40 on tty1", C_DIM);
    add_line(s, "", C_TEXT);
    add_line(s, "#34d399 daniel@device#:#60a5fa ~#$ #eaf2ff uname -a#", C_TEXT);
    add_line(s, "Linux device 6.8.0 armv7l GNU/Linux", C_OUT);
    add_line(s, "", C_TEXT);
    add_line(s, "#34d399 daniel@device#:#60a5fa ~#$ #eaf2ff df -h /#", C_TEXT);
    add_line(s, "Filesystem      Size  Used Avail Use% Mounted on", C_OUT);
    add_line(s, "/dev/mmcblk0p2   32G   23G  9.3G  71% /", C_OUT);
    add_line(s, "", C_TEXT);
    add_line(s, "#34d399 daniel@device#:#60a5fa ~#$ #eaf2ff ip -br addr#", C_TEXT);
    add_line(s, "wlan0  UP  192.168.1.42/24", C_OK);
    add_line(s, "lo     UP  127.0.0.1/8", C_OK);
    add_line(s, "", C_TEXT);
    add_line(s, "#34d399 daniel@device#:#60a5fa ~/Documentos#$ #eaf2ff ls#", C_TEXT);
    add_line(s, "vistas-apps/  dashboard.html", C_OUT);
    add_line(s, "", C_TEXT);

    /* prompt activo */
    lbl(v, 10, 378, "#34d399 daniel@device#", C_TEXT, &lv_font_unscii_8);
    lbl(v, 101, 378, "#60a5fa :~$ #", C_TEXT, &lv_font_unscii_8);
    s->ta = lv_textarea_create(v);
    lv_obj_set_pos(s->ta, 132, 374); lv_obj_set_size(s->ta, 176, 20);
    lv_clean(s->ta);
    lv_obj_set_style_bg_opa(s->ta, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s->ta, 0, 0);
    lv_obj_set_style_text_font(s->ta, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(s->ta, lv_color_hex(C_TEXT), 0);
    lv_obj_set_style_text_letter_space(s->ta, -1, 0);
    lv_textarea_set_one_line(s->ta, true);
    lv_textarea_set_max_length(s->ta, 40);
    lv_textarea_set_text(s->ta, "");

    /* teclado oculto hasta tocar el area de texto */
    s->kb = lv_keyboard_create(v);
    lv_obj_set_pos(s->kb, 0, 250);
    lv_obj_set_size(s->kb, 320, 230);
    lv_clean(s->kb);
    lv_obj_add_flag(s->kb, LV_OBJ_FLAG_HIDDEN);
    lv_keyboard_set_textarea(s->kb, s->ta);
    {
        uint32_t nc = lv_obj_get_child_cnt(s->kb);
        for (i = 0; i < (int)nc; i++)
        {
            lv_obj_t *b = lv_obj_get_child(s->kb, i);
            lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_add_flag(b, LV_OBJ_FLAG_EVENT_BUBBLE);
        }
    }
    lv_obj_add_event_cb(s->kb, teclado_event, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(s->kb, teclado_event, LV_EVENT_CANCEL, NULL);
    lv_obj_add_event_cb(v, abrir_teclado, LV_EVENT_CLICKED, NULL);

    /* barra de herramientas de 12 teclas */
    tool = lv_obj_create(v);
    lv_obj_set_pos(tool, 0, 416); lv_obj_set_size(tool, 320, 64); lv_clean(tool);
    lv_obj_set_style_bg_color(tool, lv_color_hex(C_BAR), 0);
    lv_obj_set_style_border_width(tool, 1, 0);
    lv_obj_set_style_border_color(tool, lv_color_hex(C_BD), 0);
    lv_obj_set_style_border_side(tool, LV_BORDER_SIDE_TOP, 0);
    for (i = 0; i < 12; i++)
    {
        int col = i % 6, row = i / 6;
        lv_obj_t *b = lv_btn_create(tool);
        lv_obj_set_pos(b, 8 + col * 51, 6 + row * 29);
        lv_obj_set_size(b, 45, 23);
        lv_clean(b);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(C_KEY), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(C_BD), 0);
        line = lv_label_create(b);
        lv_clean(line);
        lv_obj_clear_flag(line, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(line, keys[i]);
        lv_obj_set_style_text_font(line, &lv_font_unscii_8, 0);
        lv_obj_set_style_text_color(line, lv_color_hex(C_TEXT), 0);
        lv_obj_center(line);
        lv_obj_add_event_cb(b, tecla_event, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, s);
    return v;
}
