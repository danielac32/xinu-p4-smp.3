/* =====================================================================
 * app_tareas.c — vista fiel a tareas.html:
 * barra "Tareas / Jue 19 Nov", cabecera "Mis tareas", resumen de 3
 * tarjetas, pestaas Hoy/Proximas/Todas, grupos PENDIENTES/COMPLETADAS,
 * tareas con casilla, prioridad y pie "+ Nueva tarea".
 * Funcional: marcar/desmarcar mueve la tarea de grupo y actualiza el
 * resumen; las pestanas filtran; "+ Nueva tarea" anade una tarea.
 * ===================================================================== */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory.h>
#include "lvgl/lvgl.h"

LV_FONT_DECLARE(lv_font_unscii_8);

#define C_TOP    0x121B2FUL
#define C_BOT    0x0B1220UL
#define C_BAR    0x1A2433UL
#define C_CARD   0x1A2433UL
#define C_TEXT   0xEAF2FFUL
#define C_MUTED  0x9FB3D1UL
#define C_ACC    0x4DA3FFUL
#define C_ACC2   0x6EE7B7UL
#define C_BD     0x202B3AUL
#define C_HIGH   0xFDA4AFUL
#define C_HIGHBG 0x4A2630UL
#define C_MED    0xFCD34DUL
#define C_MEDBG  0x4A3F1FUL
#define C_LOW    0x6EE7B7UL
#define C_LOWBG  0x1E4438UL

#define MAXT 12

typedef struct {
    char tit[44], sub[44], prio[8];
    int done, prox;
} tarea;

typedef struct {
    tarea t[MAXT];
    int n, tab;
    lv_obj_t *v;
    lv_obj_t *row[MAXT], *cb[MAXT], *cbt[MAXT];
    lv_obj_t *tit[MAXT], *sub[MAXT], *tagbg[MAXT], *tagl[MAXT];
    lv_obj_t *grp[2], *sum[3], *cab, *tabo[3];
} ta_state;
static ta_state *g_ta;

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

static void poner_tarea(tarea *t, const char *n, const char *s,
                        const char *p, int done, int prox)
{
    snprintf(t->tit, sizeof t->tit, "%s", n);
    snprintf(t->sub, sizeof t->sub, "%s", s);
    snprintf(t->prio, sizeof t->prio, "%s", p);
    t->done = done;
    t->prox = prox;
}

static int visible(const ta_state *s, int i)
{
    if (s->tab == 0) return s->t[i].prox == 0;
    if (s->tab == 1) return s->t[i].prox != 0;
    return 1;
}

static void pintar_fila(ta_state *s, int i)
{
    uint32_t bg = C_LOWBG, fg = C_LOW;
    if (strcmp(s->t[i].prio, "Alta") == 0) { bg = C_HIGHBG; fg = C_HIGH; }
    else if (strcmp(s->t[i].prio, "Media") == 0) { bg = C_MEDBG; fg = C_MED; }

    lv_label_set_text(s->tit[i], s->t[i].tit);
    lv_label_set_text(s->sub[i], s->t[i].sub);
    lv_obj_set_style_text_color(s->tit[i],
        lv_color_hex(s->t[i].done ? C_MUTED : C_TEXT), 0);
    lv_obj_set_style_text_decor(s->tit[i],
        s->t[i].done ? LV_TEXT_DECOR_STRIKETHROUGH : LV_TEXT_DECOR_NONE, 0);

    lv_obj_set_style_bg_opa(s->cb[i],
        s->t[i].done ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_label_set_text(s->cbt[i], s->t[i].done ? "x" : "");

    lv_obj_set_style_bg_color(s->tagbg[i], lv_color_hex(bg), 0);
    lv_obj_set_style_text_color(s->tagl[i], lv_color_hex(fg), 0);
    lv_label_set_text(s->tagl[i], s->t[i].done ? "OK" : s->t[i].prio);
}

static void aplicar(ta_state *s)
{
    char b[16];
    int total = 0, hechas = 0, i, g, y, any;
    int shown[MAXT];

    for (i = 0; i < s->n; i++)
    {
        total++;
        if (s->t[i].done) hechas++;
    }
    snprintf(b, sizeof b, "%d", total);      lv_label_set_text(s->sum[0], b);
    snprintf(b, sizeof b, "%d", total - hechas); lv_label_set_text(s->sum[1], b);
    snprintf(b, sizeof b, "%d", hechas);     lv_label_set_text(s->sum[2], b);
    snprintf(b, sizeof b, "%d pendientes - %d completadas hoy",
             total - hechas, hechas);
    lv_label_set_text(s->cab, b);

    for (i = 0; i < 3; i++)
    {
        int act = (i == s->tab);
        lv_obj_set_style_bg_color(s->tabo[i],
            lv_color_hex(act ? 0x1D3A5C : C_CARD), 0);
        lv_obj_set_style_border_color(s->tabo[i],
            lv_color_hex(act ? 0x3D6FA3 : C_BD), 0);
        if (lv_obj_get_child_cnt(s->tabo[i]) > 0)
            lv_obj_set_style_text_color(lv_obj_get_child(s->tabo[i], 0),
                lv_color_hex(act ? C_TEXT : C_MUTED), 0);
    }

    memset(shown, 0, sizeof shown);
    y = 178;
    for (g = 0; g < 2; g++)
    {
        any = 0;
        for (i = 0; i < s->n; i++)
            if (s->t[i].done == (g == 1) && visible(s, i)) any = 1;
        if (any)
        {
            lv_obj_clear_flag(s->grp[g], LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(s->grp[g], 16, y);
            y += 14;
        }
        else lv_obj_add_flag(s->grp[g], LV_OBJ_FLAG_HIDDEN);

        for (i = 0; i < s->n; i++)
        {
            if (s->t[i].done != (g == 1) || !visible(s, i)) continue;
            if (y + 33 > 418) continue;
            lv_obj_clear_flag(s->row[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(s->row[i], 12, y);
            shown[i] = 1;
            pintar_fila(s, i);
            y += 36;
        }
    }
    for (i = 0; i < s->n; i++)
        if (!shown[i]) lv_obj_add_flag(s->row[i], LV_OBJ_FLAG_HIDDEN);
}

static void check_event(lv_event_t *e)
{
    ta_state *s = g_ta;
    int i;
    if (!s) return;
    i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || i >= s->n) return;
    s->t[i].done = !s->t[i].done;
    if (s->t[i].done)
    {
        snprintf(s->t[i].prio, sizeof s->t[i].prio, "OK");
        s->t[i].prox = 0;
    }
    else if (strcmp(s->t[i].prio, "OK") == 0)
        snprintf(s->t[i].prio, sizeof s->t[i].prio, "Media");
    aplicar(s);
}

static void tab_event(lv_event_t *e)
{
    ta_state *s = g_ta;
    if (!s) return;
    s->tab = (int)(intptr_t)lv_event_get_user_data(e);
    aplicar(s);
}

static void nueva_event(lv_event_t *e)
{
    ta_state *s = g_ta;
    char b[32];
    int i;
    (void)e;
    if (!s || s->n >= MAXT) return;
    i = s->n++;
    snprintf(b, sizeof b, "Nueva tarea %d", i - 5);
    poner_tarea(&s->t[i], b, "12:00 - Sin categoria", "Media", 0,
                s->tab == 1 ? 1 : 0);
    aplicar(s);
}

static void borrar_estado(lv_event_t *e)
{
    ta_state *s = (ta_state *)lv_event_get_user_data(e);
    if (g_ta == s) g_ta = NULL;
    psram_free(s);
}

lv_obj_t *app_tareas(lv_obj_t *parent)
{
    ta_state *s;
    lv_obj_t *v, *bar, *sum, *tabs, *footer, *fab;
    static const char *sumtit[3] = { "Total", "Pendientes", "Hechas" };
    static const char *tabtit[3] = { "Hoy", "Proximas", "Todas" };
    int wtab[3] = { 46, 80, 58 };
    int xtab[3] = { 14, 66, 152 };
    int i;

    if (g_ta && g_ta->v) lv_obj_del(g_ta->v);
    s = (ta_state *)psram_malloc(sizeof(ta_state));
    if (!s) return NULL;
    memset(s, 0, sizeof(*s));
    g_ta = s;
    s->n = 6;
    poner_tarea(&s->t[0], "Revisar configuracion Wi-Fi", "10:30 - Ajustes de red", "Alta", 0, 0);
    poner_tarea(&s->t[1], "Grabar nota de voz", "12:00 - Ideas del proyecto", "Media", 0, 0);
    poner_tarea(&s->t[2], "Organizar fotos", "15:00 - Galeria", "Baja", 0, 1);
    poner_tarea(&s->t[3], "Actualizar playlist", "18:00 - Musica", "Baja", 0, 1);
    poner_tarea(&s->t[4], "Respaldar archivos", "09:00 - Gestor de archivos", "OK", 1, 0);
    poner_tarea(&s->t[5], "Revisar bateria", "08:15 - Sistema", "OK", 1, 0);

    v = lv_obj_create(parent);
    lv_obj_set_size(v, 320, 480);
    s->v = v;
    lv_clean(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(C_TOP), 0);
    lv_obj_set_style_bg_grad_color(v, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_grad_dir(v, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0);

    bar = lv_obj_create(v);
    lv_obj_set_pos(bar, 0, 0); lv_obj_set_size(bar, 320, 34); lv_clean(bar);
    lv_obj_set_style_bg_color(bar, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_50, 0);
    lbl(bar, 10, 0, "Tareas", C_TEXT, &lv_font_montserrat_14);
    lbl(bar, 230, 2, "Jue 19 Nov", C_MUTED, &lv_font_unscii_8);

    lbl(v, 14, 46, "Mis tareas", C_TEXT, &lv_font_montserrat_18);
    s->cab = lbl(v, 14, 70, "4 pendientes - 2 completadas hoy",
                 C_MUTED, &lv_font_unscii_8);

    sum = lv_obj_create(v);
    lv_obj_set_pos(sum, 14, 88); lv_obj_set_size(sum, 292, 50); lv_clean(sum);
    lv_obj_set_style_bg_opa(sum, LV_OPA_TRANSP, 0);
    for (i = 0; i < 3; i++)
    {
        lv_obj_t *c = lv_obj_create(sum);
        lv_obj_set_pos(c, i * 100, 0); lv_obj_set_size(c, 94, 50); lv_clean(c);
        lv_obj_set_style_radius(c, 12, 0);
        lv_obj_set_style_bg_color(c, lv_color_hex(C_CARD), 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(C_BD), 0);
        s->sum[i] = lbl(c, 30, 4, "0", C_TEXT, &lv_font_montserrat_18);
        lv_obj_set_style_text_align(s->sum[i], LV_TEXT_ALIGN_CENTER, 0);
        lbl(c, 12, 32, sumtit[i], C_MUTED, &lv_font_unscii_8);
    }

    tabs = lv_obj_create(v);
    lv_obj_set_pos(tabs, 14, 146); lv_obj_set_size(tabs, 292, 24); lv_clean(tabs);
    lv_obj_set_style_bg_opa(tabs, LV_OPA_TRANSP, 0);
    for (i = 0; i < 3; i++)
    {
        lv_obj_t *b = lv_btn_create(tabs);
        lv_obj_set_pos(b, xtab[i] - 14, 0); lv_obj_set_size(b, wtab[i], 24);
        lv_clean(b);
        lv_obj_set_style_radius(b, 999, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(C_CARD), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(C_BD), 0);
        lv_obj_t *l = lv_label_create(b);
        lv_clean(l);
        lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
        lv_label_set_text(l, tabtit[i]);
        lv_obj_set_style_text_font(l, &lv_font_unscii_8, 0);
        lv_obj_center(l);
        s->tabo[i] = b;
        lv_obj_add_event_cb(b, tab_event, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }

    s->grp[0] = lbl(v, 16, 178, "PENDIENTES", C_MUTED, &lv_font_unscii_8);
    s->grp[1] = lbl(v, 16, 340, "COMPLETADAS", C_MUTED, &lv_font_unscii_8);

    /* filas reservadas; aplicar() decide cuales se ven y donde */
    for (i = 0; i < MAXT; i++)
    {
        lv_obj_t *r = lv_obj_create(v);
        lv_obj_set_pos(r, 12, 190 + i * 36); lv_obj_set_size(r, 296, 33);
        lv_clean(r);
        lv_obj_set_style_radius(r, 12, 0);
        lv_obj_set_style_bg_color(r, lv_color_hex(0x172130), 0);
        lv_obj_set_style_border_width(r, 1, 0);
        lv_obj_set_style_border_color(r, lv_color_hex(C_BD), 0);
        lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
        s->row[i] = r;

        s->cb[i] = lv_btn_create(r);
        lv_obj_set_pos(s->cb[i], 8, 8); lv_obj_set_size(s->cb[i], 17, 17);
        lv_clean(s->cb[i]);
        lv_obj_set_style_radius(s->cb[i], 5, 0);
        lv_obj_set_style_bg_opa(s->cb[i], LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(s->cb[i], 2, 0);
        lv_obj_set_style_border_color(s->cb[i], lv_color_hex(C_ACC), 0);
        s->cbt[i] = lv_label_create(s->cb[i]);
        lv_clean(s->cbt[i]);
        lv_obj_clear_flag(s->cbt[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_text_font(s->cbt[i], &lv_font_unscii_8, 0);
        lv_obj_center(s->cbt[i]);
        lv_obj_add_event_cb(s->cb[i], check_event, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);

        s->tit[i] = lbl(r, 32, 1, "", C_TEXT, &lv_font_montserrat_14);
        s->sub[i] = lbl(r, 32, 18, "", C_MUTED, &lv_font_unscii_8);

        s->tagbg[i] = lv_obj_create(r);
        lv_obj_set_pos(s->tagbg[i], 246, 9); lv_obj_set_size(s->tagbg[i], 42, 15);
        lv_clean(s->tagbg[i]);
        lv_obj_set_style_radius(s->tagbg[i], 999, 0);
        lv_obj_set_style_bg_color(s->tagbg[i], lv_color_hex(C_LOWBG), 0);
        s->tagl[i] = lbl(s->tagbg[i], 6, 3, "Baja", C_LOW, &lv_font_unscii_8);
    }

    footer = lv_obj_create(v);
    lv_obj_set_pos(footer, 0, 420); lv_obj_set_size(footer, 320, 60); lv_clean(footer);
    lv_obj_set_style_bg_color(footer, lv_color_hex(C_BOT), 0);
    lv_obj_set_style_bg_opa(footer, LV_OPA_50, 0);
    lv_obj_set_style_border_width(footer, 1, 0);
    lv_obj_set_style_border_color(footer, lv_color_hex(C_BAR), 0);
    lv_obj_set_style_border_side(footer, LV_BORDER_SIDE_TOP, 0);
    fab = lv_btn_create(footer);
    lv_obj_set_pos(fab, 14, 8); lv_obj_set_size(fab, 292, 40); lv_clean(fab);
    lv_obj_set_style_radius(fab, 12, 0);
    lv_obj_set_style_bg_color(fab, lv_color_hex(C_ACC), 0);
    lv_obj_set_style_bg_grad_color(fab, lv_color_hex(0x6366F1), 0);
    lv_obj_set_style_bg_grad_dir(fab, LV_GRAD_DIR_HOR, 0);
    lv_obj_t *lf = lv_label_create(fab);
    lv_clean(lf);
    lv_obj_clear_flag(lf, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(lf, "+ Nueva tarea");
    lv_obj_set_style_text_font(lf, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lf, lv_color_hex(C_TEXT), 0);
    lv_obj_center(lf);
    lv_obj_add_event_cb(fab, nueva_event, LV_EVENT_CLICKED, NULL);

    aplicar(s);
    lv_obj_add_event_cb(v, borrar_estado, LV_EVENT_DELETE, s);
    return v;
}
