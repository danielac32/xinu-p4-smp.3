/*
 * berry_lvgl.c — natives lv_* para los scripts de Berry.
 *
 * Igual que en el puerto Java: el Java/LVGL del kernel (hebra lvglui) es el
 * unico que mueve el reloj y el refresco.  Aqui solo se crean objetos bajo
 * lvgl_lock() y se sondea una cola de eventos.  NO existe ningun native que
 * llame a LVGL_CTRL_TICK ni LVGL_CTRL_TASK.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <kernel.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <lvgl.h>                   /* device: lvgl_lock/unlock */
#include "lvgl/lvgl.h"              /* libreria: API lv_* */

#include "berry.h"

#define LVJH_MAX      512
#define EVENT_QUEUE   64
#define LVJ_TIMERS    16
#define BERRY_LV_EVENT_TIMER 1000

static lv_obj_t *handles[LVJH_MAX];
static int handle_top;

struct berry_lv_event {
    int code;
    int handle;
    int x, y;
};
static struct berry_lv_event evq[EVENT_QUEUE];
static int ev_head, ev_tail;

static lv_timer_t *timers[LVJ_TIMERS];

/* La tabla es estatica entre ejecuciones de `berry`.  Cada VM nueva debe
 * empezar limpia: si no, los handles se agotan y los widgets nuevos quedan
 * con handle 0 (LVGL no los dibuja). */
void berry_lvgl_reset(void)
{
    memset(handles, 0, sizeof(handles));
    memset(timers, 0, sizeof(timers));
    handle_top = 0;
    ev_head = 0;
    ev_tail = 0;
}

/* ---------------------------------------------------------------------- */
/* Handles                                                                */
/* ---------------------------------------------------------------------- */

static lv_obj_t *obj_de(int h)
{
    if (h <= 0 || h > handle_top || handles[h - 1] == NULL) return NULL;
    return handles[h - 1];
}

static int handle_add(lv_obj_t *o)
{
    int i;

    if (o == NULL) return 0;
    for (i = 0; i < handle_top; i++)
        if (handles[i] == NULL) { handles[i] = o; return i + 1; }
    if (handle_top >= LVJH_MAX) return 0;
    handles[handle_top] = o;
    return ++handle_top;
}

/* Puente para el binding de objetos: registra un puntero ya existente y
 * devuelve su handle entero para las natives historicas. */
int berry_lvgl_handle_add(lv_obj_t *o)
{
    return handle_add(o);
}

static void handle_del(int h)
{
    if (h <= 0 || h > handle_top) return;
    handles[h - 1] = NULL;
    while (handle_top > 0 && handles[handle_top - 1] == NULL) handle_top--;
}

static int handle_find(lv_obj_t *o)
{
    int i;
    for (i = 0; i < handle_top; i++)
        if (handles[i] == o) return i + 1;
    return 0;
}

/* LVGL 8: los widgets creados despues de cargar el screen necesitan
 * refresh explicito de tamano/posicion (Tasmota usa refr_size/refr_pos). */
static int l_refr_pos(bvm *vm)
{
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_refr_pos(o); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_refr_size(bvm *vm)
{
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_refr_size(o); lvgl_unlock(); }
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Eventos                                                                */
/* ---------------------------------------------------------------------- */

static void event_push(int code, int h, int x, int y)
{
    irqmask im = disable();
    int next = (ev_tail + 1) % EVENT_QUEUE;

    if (next != ev_head)
    {
        evq[ev_tail].code = code;
        evq[ev_tail].handle = h;
        evq[ev_tail].x = x;
        evq[ev_tail].y = y;
        ev_tail = next;
    }
    restore(im);
}

static void event_cb(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target(e);
    lv_indev_t *in = lv_indev_get_act();
    lv_point_t p;
    int code = (int)lv_event_get_code(e);

    /* LV_EVENT_ALL tambien entrega DRAW_MAIN, REFR_EXT_DRAW_SIZE, etc.
     * Solo nos interesan los cuatro eventos de puntero: los demas llenaban
     * la cola y desplazaban PRESSED/RELEASED del swipe de salida. */
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING &&
        code != LV_EVENT_RELEASED && code != LV_EVENT_CLICKED)
        return;

    p.x = 0; p.y = 0;
    if (in != NULL) lv_indev_get_point(in, &p);
    event_push(code, handle_find(o), (int)p.x, (int)p.y);
}

static void watch(lv_obj_t *o)
{
    if (o != NULL) lv_obj_add_event_cb(o, event_cb, LV_EVENT_ALL, NULL);
}

/* Solo los screens llevan el callback: los widgets tienen EVENT_BUBBLE y
 * suben el evento al screen.  Asi cada toque produce UN evento, no uno por
 * cada ancestor (que desordenaba x0/y0 y rompia el swipe de salida). */
void berry_lvgl_watch(lv_obj_t *o)
{
    watch(o);
}

/* ---------------------------------------------------------------------- */
/* Utilidades                                                             */
/* ---------------------------------------------------------------------- */

static const lv_font_t *font_de(int which)
{
    switch (which) {
    case 1:  return &lv_font_unscii_8;
    case 2:  return &lv_font_unscii_16;
    case 3:  return &lv_font_montserrat_14;
    case 4:  return &lv_font_montserrat_18;
    case 5:  return &lv_font_montserrat_26;
    default: return &lv_font_unscii_8;
    }
}

/* ---------------------------------------------------------------------- */
/* Natives de creacion                                                    */
/* ---------------------------------------------------------------------- */

static int create_obj(bvm *vm, lv_obj_t *(*fn)(lv_obj_t *))
{
    int parent = (int)be_toint(vm, 1);
    lv_obj_t *o;

    lvgl_lock();
    o = fn(obj_de(parent));
    lvgl_unlock();
    be_pushint(vm, handle_add(o));
    be_return(vm);
}

static int l_screen(bvm *vm)
{
    lv_obj_t *scr;
    lvgl_lock();
    scr = lv_disp_get_scr_act(NULL);
    watch(scr);
    lvgl_unlock();
    be_pushint(vm, handle_add(scr));
    be_return(vm);
}

static int l_obj_create(bvm *vm)  { return create_obj(vm, lv_obj_create); }
static int l_btn_create(bvm *vm)  { return create_obj(vm, lv_btn_create); }
static int l_label_create(bvm *vm) { return create_obj(vm, lv_label_create); }
static int l_img_create(bvm *vm)  { return create_obj(vm, lv_img_create); }
static int l_bar_create(bvm *vm)  { return create_obj(vm, lv_bar_create); }

static int l_obj_delete(bvm *vm)
{
    int h = (int)be_toint(vm, 1);
    lv_obj_t *o = obj_de(h);

    if (o != NULL)
    {
        lvgl_lock();
        lv_obj_del(o);
        lvgl_unlock();
    }
    handle_del(h);
    be_return_nil(vm);
}

static int l_obj_clean(bvm *vm)
{
    int h = (int)be_toint(vm, 1);
    lv_obj_t *o = obj_de(h);
    if (o != NULL)
    {
        lvgl_lock();
        lv_obj_clean(o);
        lvgl_unlock();
    }
    be_return_nil(vm);
}

static int l_scr_load(bvm *vm)
{
    int h = (int)be_toint(vm, 1);
    lv_obj_t *o = obj_de(h);
    if (o != NULL)
    {
        lvgl_lock();
        lv_scr_load(o);
        lvgl_unlock();
    }
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Geometria y flags                                                      */
/* ---------------------------------------------------------------------- */

static int l_set_pos(bvm *vm)
{
    int y = (int)be_toint(vm, 3);
    int x = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_pos(o, x, y); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_size(bvm *vm)
{
    int hh = (int)be_toint(vm, 3);
    int w = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_size(o, w, hh); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_width(bvm *vm)
{
    int w = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_width(o, w); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_height(bvm *vm)
{
    int hh = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_height(o, hh); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_align(bvm *vm)
{
    int a = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_align(o, (lv_align_t)a); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_add_flag(bvm *vm)
{
    int f = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_add_flag(o, (lv_obj_flag_t)f); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_clear_flag(bvm *vm)
{
    int f = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_clear_flag(o, (lv_obj_flag_t)f); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_move_background(bvm *vm)
{
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_move_background(o); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_move_foreground(bvm *vm)
{
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_move_foreground(o); lvgl_unlock(); }
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Estilos                                                                */
/* ---------------------------------------------------------------------- */

static int l_set_bg_color(bvm *vm)
{
    int sel = (int)be_toint(vm, 3);
    int rgb = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_style_bg_color(o, lv_color_hex((uint32_t)rgb), sel); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_bg_opa(bvm *vm)
{
    int sel = (int)be_toint(vm, 3);
    int opa = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_style_bg_opa(o, (lv_opa_t)opa, sel); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_radius(bvm *vm)
{
    int sel = (int)be_toint(vm, 3);
    int r = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_style_radius(o, (lv_coord_t)r, sel); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_border_color(bvm *vm)
{
    int sel = (int)be_toint(vm, 3);
    int rgb = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_style_border_color(o, lv_color_hex((uint32_t)rgb), sel); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_border_width(bvm *vm)
{
    int sel = (int)be_toint(vm, 3);
    int w = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_style_border_width(o, (lv_coord_t)w, sel); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_set_pad_all(bvm *vm)
{
    int sel = (int)be_toint(vm, 3);
    int pad = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o)
    {
        lvgl_lock();
        lv_obj_set_style_pad_top(o, pad, sel);
        lv_obj_set_style_pad_bottom(o, pad, sel);
        lv_obj_set_style_pad_left(o, pad, sel);
        lv_obj_set_style_pad_right(o, pad, sel);
        lvgl_unlock();
    }
    be_return_nil(vm);
}

static int l_remove_style_all(bvm *vm)
{
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_remove_style_all(o); lvgl_unlock(); }
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Labels y barras                                                        */
/* ---------------------------------------------------------------------- */

static int l_label_set_text(bvm *vm)
{
    const char *text = be_tostring(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_label_set_text(o, text); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_label_set_font(bvm *vm)
{
    int which = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_style_text_font(o, font_de(which), 0); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_label_set_color(bvm *vm)
{
    int sel = (int)be_toint(vm, 3);
    int rgb = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_obj_set_style_text_color(o, lv_color_hex((uint32_t)rgb), sel); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_label_set_long_mode(bvm *vm)
{
    int m = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_label_set_long_mode(o, (lv_label_long_mode_t)m); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_bar_set_value(bvm *vm)
{
    int v = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_bar_set_value(o, v, LV_ANIM_OFF); lvgl_unlock(); }
    be_return_nil(vm);
}

static int l_bar_set_range(bvm *vm)
{
    int max = (int)be_toint(vm, 3);
    int min = (int)be_toint(vm, 2);
    lv_obj_t *o = obj_de((int)be_toint(vm, 1));
    if (o) { lvgl_lock(); lv_bar_set_range(o, min, max); lvgl_unlock(); }
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Eventos                                                                */
/* ---------------------------------------------------------------------- */

static int l_poll_event(bvm *vm)
{
    int got = 0;
    { irqmask im = disable(); if (ev_head != ev_tail) got = 1; restore(im); }
    be_pushint(vm, got);
    be_return(vm);
}

static int l_event_code(bvm *vm)
{
    int v = 0;
    { irqmask im = disable(); if (ev_head != ev_tail) v = evq[ev_head].code; restore(im); }
    be_pushint(vm, v);
    be_return(vm);
}

static int l_event_widget(bvm *vm)
{
    int v = 0;
    { irqmask im = disable(); if (ev_head != ev_tail) v = evq[ev_head].handle; restore(im); }
    be_pushint(vm, v);
    be_return(vm);
}

static int l_event_point_x(bvm *vm)
{
    int v = 0;
    { irqmask im = disable(); if (ev_head != ev_tail) v = evq[ev_head].x; restore(im); }
    be_pushint(vm, v);
    be_return(vm);
}

static int l_event_point_y(bvm *vm)
{
    int v = 0;
    { irqmask im = disable(); if (ev_head != ev_tail) v = evq[ev_head].y; restore(im); }
    be_pushint(vm, v);
    be_return(vm);
}

/* Solo para banco de pruebas: inyecta un evento en la cola como si viniera
 * del puntero.  Permite verificar el swipe de salida sin tocar la pantalla. */
static int l_inject_event(bvm *vm)
{
    int code = (int)be_toint(vm, 1);
    int h = (int)be_toint(vm, 2);
    int x = (int)be_toint(vm, 3);
    int y = (int)be_toint(vm, 4);
    event_push(code, h, x, y);
    be_return_nil(vm);
}

static int l_event_pop(bvm *vm)
{
    { irqmask im = disable(); if (ev_head != ev_tail) ev_head = (ev_head + 1) % EVENT_QUEUE; restore(im); }
    be_return_nil(vm);
}

static int l_sleep(bvm *vm)
{
    int ms = (int)be_toint(vm, 1);
    if (ms < 0) ms = 0;
    sleep((uint)ms);
    be_return_nil(vm);
}

/* El timer de LVGL corre dentro de lvglui; solo encola el id, nunca llama
 * a la VM.  El dashboard Berry despacha el evento en su propio bucle. */
static void timer_cb(lv_timer_t *t)
{
    int i;

    for (i = 0; i < LVJ_TIMERS; i++)
    {
        if (timers[i] == t)
        {
            event_push(BERRY_LV_EVENT_TIMER, i + 1, 0, 0);
            return;
        }
    }
}

static int l_timer_create(bvm *vm)
{
    int period = (int)be_toint(vm, 2);
    int id = (int)be_toint(vm, 1);

    if (id <= 0 || id > LVJ_TIMERS || period <= 0)
    {
        be_pushint(vm, 0);
        be_return(vm);
    }
    lvgl_lock();
    if (timers[id - 1] != NULL) lv_timer_del(timers[id - 1]);
    timers[id - 1] = lv_timer_create(timer_cb, (uint32_t)period, NULL);
    lvgl_unlock();
    be_pushint(vm, id);
    be_return(vm);
}

static int l_timer_delete(bvm *vm)
{
    int id = (int)be_toint(vm, 1);

    if (id <= 0 || id > LVJ_TIMERS)
    {
        be_return_nil(vm);
    }
    lvgl_lock();
    if (timers[id - 1] != NULL) lv_timer_del(timers[id - 1]);
    timers[id - 1] = NULL;
    lvgl_unlock();
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Registro                                                               */
/* ---------------------------------------------------------------------- */

static void regfunc(bvm *vm, const char *name, bntvfunc fn)
{
    be_regfunc(vm, name, fn);
}

static void regconst(bvm *vm, const char *name, int value)
{
    be_pushint(vm, value);
    be_setglobal(vm, name);
    be_pop(vm, 1);
}

void berry_lvgl_register(bvm *vm)
{
    regfunc(vm, "lv_screen", l_screen);
    regfunc(vm, "lv_obj_create", l_obj_create);
    regfunc(vm, "lv_btn_create", l_btn_create);
    regfunc(vm, "lv_label_create", l_label_create);
    regfunc(vm, "lv_img_create", l_img_create);
    regfunc(vm, "lv_bar_create", l_bar_create);
    regfunc(vm, "lv_obj_delete", l_obj_delete);
    regfunc(vm, "lv_obj_clean", l_obj_clean);
    regfunc(vm, "lv_scr_load", l_scr_load);
    regfunc(vm, "lv_set_pos", l_set_pos);
    regfunc(vm, "lv_set_size", l_set_size);
    regfunc(vm, "lv_set_width", l_set_width);
    regfunc(vm, "lv_set_height", l_set_height);
    regfunc(vm, "lv_set_align", l_set_align);
    regfunc(vm, "lv_add_flag", l_add_flag);
    regfunc(vm, "lv_clear_flag", l_clear_flag);
    regfunc(vm, "lv_move_background", l_move_background);
    regfunc(vm, "lv_move_foreground", l_move_foreground);
    regfunc(vm, "lv_refr_pos", l_refr_pos);
    regfunc(vm, "lv_refr_size", l_refr_size);
    regfunc(vm, "lv_set_bg_color", l_set_bg_color);
    regfunc(vm, "lv_set_bg_opa", l_set_bg_opa);
    regfunc(vm, "lv_set_radius", l_set_radius);
    regfunc(vm, "lv_set_border_color", l_set_border_color);
    regfunc(vm, "lv_set_border_width", l_set_border_width);
    regfunc(vm, "lv_set_pad_all", l_set_pad_all);
    regfunc(vm, "lv_remove_style_all", l_remove_style_all);
    regfunc(vm, "lv_label_set_text", l_label_set_text);
    regfunc(vm, "lv_label_set_font", l_label_set_font);
    regfunc(vm, "lv_label_set_color", l_label_set_color);
    regfunc(vm, "lv_label_set_long_mode", l_label_set_long_mode);
    regfunc(vm, "lv_bar_set_value", l_bar_set_value);
    regfunc(vm, "lv_bar_set_range", l_bar_set_range);
    regfunc(vm, "lv_poll_event", l_poll_event);
    regfunc(vm, "lv_event_code", l_event_code);
    regfunc(vm, "lv_event_widget", l_event_widget);
    regfunc(vm, "lv_event_point_x", l_event_point_x);
    regfunc(vm, "lv_event_point_y", l_event_point_y);
    regfunc(vm, "lv_event_pop", l_event_pop);
    regfunc(vm, "berry_inject_event", l_inject_event);
    regfunc(vm, "berry_sleep", l_sleep);
    regfunc(vm, "lv_timer_create", l_timer_create);
    regfunc(vm, "lv_timer_delete", l_timer_delete);

    regconst(vm, "LV_ALIGN_DEFAULT", LV_ALIGN_DEFAULT);
    regconst(vm, "LV_ALIGN_TOP_LEFT", LV_ALIGN_TOP_LEFT);
    regconst(vm, "LV_ALIGN_TOP_MID", LV_ALIGN_TOP_MID);
    regconst(vm, "LV_ALIGN_TOP_RIGHT", LV_ALIGN_TOP_RIGHT);
    regconst(vm, "LV_ALIGN_BOTTOM_LEFT", LV_ALIGN_BOTTOM_LEFT);
    regconst(vm, "LV_ALIGN_BOTTOM_MID", LV_ALIGN_BOTTOM_MID);
    regconst(vm, "LV_ALIGN_BOTTOM_RIGHT", LV_ALIGN_BOTTOM_RIGHT);
    regconst(vm, "LV_ALIGN_LEFT_MID", LV_ALIGN_LEFT_MID);
    regconst(vm, "LV_ALIGN_RIGHT_MID", LV_ALIGN_RIGHT_MID);
    regconst(vm, "LV_ALIGN_CENTER", LV_ALIGN_CENTER);
    regconst(vm, "LV_FLAG_HIDDEN", (int)LV_OBJ_FLAG_HIDDEN);
    regconst(vm, "LV_FLAG_SCROLLABLE", (int)LV_OBJ_FLAG_SCROLLABLE);
    regconst(vm, "LV_FLAG_EVENT_BUBBLE", (int)LV_OBJ_FLAG_EVENT_BUBBLE);
    regconst(vm, "LV_PART_MAIN", 0);
    regconst(vm, "LV_FONT_UNSCII_8", 1);
    regconst(vm, "LV_FONT_UNSCII_16", 2);
    regconst(vm, "LV_FONT_MONTSERRAT_14", 3);
    regconst(vm, "LV_FONT_MONTSERRAT_18", 4);
    regconst(vm, "LV_FONT_MONTSERRAT_26", 5);
    regconst(vm, "LV_LABEL_LONG_WRAP", 0);
    regconst(vm, "LV_LABEL_LONG_DOT", 1);
    regconst(vm, "LV_EVENT_PRESSED", LV_EVENT_PRESSED);
    regconst(vm, "LV_EVENT_PRESSING", LV_EVENT_PRESSING);
    regconst(vm, "LV_EVENT_CLICKED", LV_EVENT_CLICKED);
    regconst(vm, "LV_EVENT_RELEASED", LV_EVENT_RELEASED);
    regconst(vm, "LV_EVENT_TIMER", BERRY_LV_EVENT_TIMER);
}
