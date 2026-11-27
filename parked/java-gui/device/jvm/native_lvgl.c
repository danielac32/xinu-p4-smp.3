/*
 * native_lvgl.c — natives de esp32p4.LVGL para el dashboard Java.
 *
 * IMPORTANTE: NO hay native de tick.  La hebra lvglui del kernel mueve el
 * reloj y llama a lv_timer_handler(); aqui solo se construyen objetos, se
 * cambian estilos y se sondea una cola de eventos.  Cada rafaga va entre
 * lvgl_lock()/lvgl_unlock().
 *
 * El Java ve MANEJEROS enteros, nunca punteros lv_obj_t*.  Los eventos de
 * LVGL corren dentro de lvglui; el callback solo mete el evento en una cola
 * protegida, sin llamar nunca a la VM.
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <kernel.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <lvgl.h>                       /* device: lvgl_lock/unlock */
#include "lvgl/lvgl.h"                  /* libreria: API lv_* */

#include "simple_jvm.h"
#include "java_lib.h"
#include "jvm_io.h"

#define LVJH_MAX      512
#define EVENT_QUEUE   64

static lv_obj_t *handles[LVJH_MAX];
static int handle_top;                  /* numero de handles usados */

struct lvj_event {
    int code;
    int handle;
    int x, y;
};
static struct lvj_event evq[EVENT_QUEUE];
static int ev_head, ev_tail;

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

/* ---------------------------------------------------------------------- */
/* Cola de eventos (el callback corre en lvglui, NO llama a Java)         */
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

    p.x = 0; p.y = 0;
    if (in != NULL) lv_indev_get_point(in, &p);
    event_push((int)lv_event_get_code(e), handle_find(o), (int)p.x, (int)p.y);
}

static void watch(lv_obj_t *o)
{
    if (o != NULL) lv_obj_add_event_cb(o, event_cb, LV_EVENT_ALL, NULL);
}

/* ---------------------------------------------------------------------- */
/* Fuentes y colores                                                      */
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

int esp32p4_lvgl_screen(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    lv_obj_t *scr;
    (void)p; (void)type;
    lvgl_lock();
    scr = lv_disp_get_scr_act(NULL);
    lvgl_unlock();
    pushInt(stack, handle_add(scr));
    return 0;
}

static int create_obj(StackFrame *stack, lv_obj_t *(*fn)(lv_obj_t *))
{
    int parent = popInt(stack);
    lv_obj_t *o;

    lvgl_lock();
    o = fn(obj_de(parent));
    watch(o);
    lvgl_unlock();
    pushInt(stack, handle_add(o));
    return 0;
}

int esp32p4_lvgl_objCreate(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    (void)p;
    (void)type;
    return create_obj(stack, lv_obj_create);
}

int esp32p4_lvgl_btnCreate(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    (void)p;
    (void)type;
    return create_obj(stack, lv_btn_create);
}

int esp32p4_lvgl_labelCreate(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    (void)p;
    (void)type;
    return create_obj(stack, lv_label_create);
}

int esp32p4_lvgl_imgCreate(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    (void)p;
    (void)type;
    return create_obj(stack, lv_img_create);
}

int esp32p4_lvgl_barCreate(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    (void)p;
    (void)type;
    return create_obj(stack, lv_bar_create);
}

int esp32p4_lvgl_objDel(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    int h = popInt(stack);
    lv_obj_t *o = obj_de(h);
    (void)p; (void)type;
    if (o != NULL)
    {
        lvgl_lock();
        lv_obj_del(o);
        lvgl_unlock();
    }
    handle_del(h);
    return 0;
}

int esp32p4_lvgl_objClean(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    int h = popInt(stack);
    lv_obj_t *o = obj_de(h);
    (void)p; (void)type;
    if (o != NULL)
    {
        lvgl_lock();
        lv_obj_clean(o);
        lvgl_unlock();
    }
    return 0;
}

/* ---------------------------------------------------------------------- */
/* Posicion, tamano y flags                                               */
/* ---------------------------------------------------------------------- */

int esp32p4_lvgl_objSetPos(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int y = popInt(s), x = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_pos(o, x, y); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_objSetSize(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int hh = popInt(s), w = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_size(o, w, hh); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_objSetWidth(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int w = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_width(o, w); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_objSetHeight(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int hh = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_height(o, hh); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_objSetAlign(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int a = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_align(o, (lv_align_t)a); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_objAddFlag(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int f = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_add_flag(o, (lv_obj_flag_t)f); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_objClearFlag(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int f = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_clear_flag(o, (lv_obj_flag_t)f); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_objMoveBackground(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_move_background(o); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_scrLoad(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_scr_load(o); lvgl_unlock(); }
    return 0;
}

/* ---------------------------------------------------------------------- */
/* Estilos                                                                */
/* ---------------------------------------------------------------------- */

int esp32p4_lvgl_setBgColor(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int sel = popInt(s), rgb = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_style_bg_color(o, lv_color_hex((uint32_t)rgb), sel); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_setBgOpa(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int sel = popInt(s), opa = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_style_bg_opa(o, (lv_opa_t)opa, sel); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_setRadius(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int sel = popInt(s), r = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_style_radius(o, (lv_coord_t)r, sel); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_setBorderColor(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int sel = popInt(s), rgb = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_style_border_color(o, lv_color_hex((uint32_t)rgb), sel); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_setBorderWidth(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int sel = popInt(s), w = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_style_border_width(o, (lv_coord_t)w, sel); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_setPadAll(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int sel = popInt(s), pad = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o)
    {
        lvgl_lock();
        lv_obj_set_style_pad_top(o, pad, sel);
        lv_obj_set_style_pad_bottom(o, pad, sel);
        lv_obj_set_style_pad_left(o, pad, sel);
        lv_obj_set_style_pad_right(o, pad, sel);
        lvgl_unlock();
    }
    return 0;
}

int esp32p4_lvgl_objRemoveStyleAll(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_remove_style_all(o); lvgl_unlock(); }
    return 0;
}

/* ---------------------------------------------------------------------- */
/* Labels, barras y texto                                                 */
/* ---------------------------------------------------------------------- */

int esp32p4_lvgl_labelSetText(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    char buf[512];
    lv_obj_t *o;
    int h;

    /* Convencion de la VM: el ultimo argumento Java (el String) esta arriba. */
    jvm_pop_text(stack, p, buf, (int)sizeof(buf));
    h = popInt(stack);
    (void)type;

    o = obj_de(h);
    if (o != NULL)
    {
        lvgl_lock();
        lv_label_set_text(o, buf);
        lvgl_unlock();
    }
    return 0;
}

int esp32p4_lvgl_labelSetFont(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int which = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_style_text_font(o, font_de(which), 0); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_labelSetColor(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int sel = popInt(s), rgb = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_style_text_color(o, lv_color_hex((uint32_t)rgb), sel); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_labelSetAlign(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int a = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_obj_set_align(o, (lv_align_t)a); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_labelSetLongMode(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int m = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_label_set_long_mode(o, (lv_label_long_mode_t)m); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_barSetValue(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int v = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_bar_set_value(o, v, LV_ANIM_OFF); lvgl_unlock(); }
    return 0;
}

int esp32p4_lvgl_barSetRange(StackFrame *s, SimpleConstantPool *p, char *t)
{
    int max = popInt(s), min = popInt(s), h = popInt(s);
    lv_obj_t *o = obj_de(h); (void)p;(void)t;
    if (o) { lvgl_lock(); lv_bar_set_range(o, min, max); lvgl_unlock(); }
    return 0;
}

/* ---------------------------------------------------------------------- */
/* Eventos                                                                */
/* ---------------------------------------------------------------------- */

int esp32p4_lvgl_pollEvent(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    int got = 0;
    (void)p; (void)type;
    {
        irqmask im = disable();
        if (ev_head != ev_tail) got = 1;
        restore(im);
    }
    pushInt(stack, got);
    return 0;
}

int esp32p4_lvgl_eventCode(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    int v = 0;
    (void)p; (void)type;
    { irqmask im = disable(); if (ev_head != ev_tail) v = evq[ev_head].code; restore(im); }
    pushInt(stack, v);
    return 0;
}

int esp32p4_lvgl_eventWidget(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    int v = 0;
    (void)p; (void)type;
    { irqmask im = disable(); if (ev_head != ev_tail) v = evq[ev_head].handle; restore(im); }
    pushInt(stack, v);
    return 0;
}

int esp32p4_lvgl_eventPointX(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    int v = 0;
    (void)p; (void)type;
    { irqmask im = disable(); if (ev_head != ev_tail) v = evq[ev_head].x; restore(im); }
    pushInt(stack, v);
    return 0;
}

int esp32p4_lvgl_eventPointY(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    int v = 0;
    (void)p; (void)type;
    { irqmask im = disable(); if (ev_head != ev_tail) v = evq[ev_head].y; restore(im); }
    pushInt(stack, v);
    return 0;
}

int esp32p4_lvgl_eventPop(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    (void)stack; (void)p; (void)type;
    { irqmask im = disable(); if (ev_head != ev_tail) ev_head = (ev_head + 1) % EVENT_QUEUE; restore(im); }
    return 0;
}

/* placeholders: las vistas de app se cargaran como applets en una fase posterior */
int esp32p4_lvgl_appOpen(StackFrame *stack, SimpleConstantPool *p, char *type)
{
    char nombre[128];
    jvm_pop_text(stack, p, nombre, (int)sizeof(nombre));
    (void)type;
    printf("[ui-java] app '%s' pendiente de cargar como applet\r\n", nombre);
    pushInt(stack, 0);
    return 0;
}
