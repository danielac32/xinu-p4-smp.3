/*
 * berry_lvobj.c — binding estilo Tasmota para LVGL: las widgets son objetos
 * Berry que guardan el puntero C en `_p` (comptr), no handles enteros.
 *
 * Convivencia: el binding anterior de handles sigue vivo para el dashboard
 * que ya funciona.  Este modulo anade clases globales:
 *   lv_obj, lv_label, lv_btn
 * y la funcion global lv_load_screen(obj).
 */
/* Embedded Xinu, Copyright (C) 2026.  All rights reserved. */

#include <kernel.h>
#include <stddef.h>
#include <string.h>

#include <lvgl.h>
#include "lvgl/lvgl.h"
#include "berry.h"

/* ---------------------------------------------------------------------- */
/* Acceso al puntero C guardado en la instancia                           */
/* ---------------------------------------------------------------------- */

static void *lv_get_ptr(bvm *vm, int index)
{
    void *p;

    if (!be_isinstance(vm, index)) return NULL;
    be_getmember(vm, index, "_p");
    p = be_tocomptr(vm, -1);
    be_pop(vm, 1);
    return p;
}

static void lv_set_ptr(bvm *vm, int index, void *p)
{
    be_pushcomptr(vm, p);
    be_setmember(vm, index, "_p");
}

/* ---------------------------------------------------------------------- */
/* Constructores                                                          */
/* ---------------------------------------------------------------------- */

static int ctor_obj(bvm *vm)
{
    lv_obj_t *parent = (lv_obj_t *)lv_get_ptr(vm, 2);
    lv_obj_t *o;

    lvgl_lock();
    o = lv_obj_create(parent);
    lvgl_unlock();
    lv_set_ptr(vm, 1, o);
    be_return_nil(vm);
}

static int ctor_label(bvm *vm)
{
    lv_obj_t *parent = (lv_obj_t *)lv_get_ptr(vm, 2);
    lv_obj_t *o;

    lvgl_lock();
    o = lv_label_create(parent);
    lvgl_unlock();
    lv_set_ptr(vm, 1, o);
    be_return_nil(vm);
}

static int ctor_btn(bvm *vm)
{
    lv_obj_t *parent = (lv_obj_t *)lv_get_ptr(vm, 2);
    lv_obj_t *o;

    lvgl_lock();
    o = lv_btn_create(parent);
    lvgl_unlock();
    lv_set_ptr(vm, 1, o);
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Metodos comunes                                                        */
/* ---------------------------------------------------------------------- */

static int m_set_pos(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int x = (int)be_toint(vm, 2);
    int y = (int)be_toint(vm, 3);

    if (o) { lvgl_lock(); lv_obj_set_pos(o, x, y); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_size(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int w = (int)be_toint(vm, 2);
    int h = (int)be_toint(vm, 3);

    if (o) { lvgl_lock(); lv_obj_set_size(o, w, h); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_width(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int w = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_set_width(o, w); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_align(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int a = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_set_align(o, (lv_align_t)a); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_center(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    if (o) { lvgl_lock(); lv_obj_center(o); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_move_foreground(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    if (o) { lvgl_lock(); lv_obj_move_foreground(o); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_add_flag(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int f = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_add_flag(o, (lv_obj_flag_t)f); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_clear_flag(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int f = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_clear_flag(o, (lv_obj_flag_t)f); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_remove_style_all(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    if (o) { lvgl_lock(); lv_obj_remove_style_all(o); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_refr_pos(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    if (o) { lvgl_lock(); lv_obj_refr_pos(o); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_refr_size(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    if (o) { lvgl_lock(); lv_obj_refr_size(o); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_del(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    if (o)
    {
        lvgl_lock();
        lv_obj_del(o);
        lvgl_unlock();
        lv_set_ptr(vm, 1, NULL);
    }
    be_return_nil(vm);
}

static int m_set_bg_color(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int rgb = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_set_style_bg_color(o, lv_color_hex((uint32_t)rgb), 0); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_bg_opa(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int opa = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_set_style_bg_opa(o, (lv_opa_t)opa, 0); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_radius(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int r = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_set_style_radius(o, (lv_coord_t)r, 0); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_border_color(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int rgb = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_set_style_border_color(o, lv_color_hex((uint32_t)rgb), 0); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_border_width(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int w = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_set_style_border_width(o, (lv_coord_t)w, 0); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_text(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    const char *s = be_tostring(vm, 2);
    if (o) { lvgl_lock(); lv_label_set_text(o, s); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_text_font(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int which = (int)be_toint(vm, 2);
    const lv_font_t *f;

    switch (which) {
    case 1: f = &lv_font_unscii_8; break;
    case 2: f = &lv_font_unscii_16; break;
    case 3: f = &lv_font_montserrat_14; break;
    case 4: f = &lv_font_montserrat_18; break;
    case 5: f = &lv_font_montserrat_26; break;
    default: f = &lv_font_unscii_8; break;
    }
    if (o) { lvgl_lock(); lv_obj_set_style_text_font(o, f, 0); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_text_color(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int rgb = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_obj_set_style_text_color(o, lv_color_hex((uint32_t)rgb), 0); lvgl_unlock(); }
    be_return_nil(vm);
}

static int m_set_long_mode(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    int m = (int)be_toint(vm, 2);
    if (o) { lvgl_lock(); lv_label_set_long_mode(o, (lv_label_long_mode_t)m); lvgl_unlock(); }
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Funcion global: cargar pantalla desde un lv_obj                        */
/* ---------------------------------------------------------------------- */

extern int berry_lvgl_handle_add(lv_obj_t *o);
extern void berry_lvgl_watch(lv_obj_t *o);

static int l_handle(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    if (o != NULL && lv_obj_get_parent(o) == NULL)
        berry_lvgl_watch(o);
    be_pushint(vm, berry_lvgl_handle_add(o));
    be_return(vm);
}

static int l_load_screen(bvm *vm)
{
    lv_obj_t *o = (lv_obj_t *)lv_get_ptr(vm, 1);
    if (o) { lvgl_lock(); lv_scr_load(o); lvgl_unlock(); }
    be_return_nil(vm);
}

/* ---------------------------------------------------------------------- */
/* Registro de clases                                                     */
/* ---------------------------------------------------------------------- */

static const bnfuncinfo obj_methods[] = {
    { "_p", NULL },
    { "init", ctor_obj },
    { "set_pos", m_set_pos },
    { "set_size", m_set_size },
    { "set_width", m_set_width },
    { "set_align", m_set_align },
    { "center", m_center },
    { "move_foreground", m_move_foreground },
    { "add_flag", m_add_flag },
    { "clear_flag", m_clear_flag },
    { "remove_style_all", m_remove_style_all },
    { "refr_pos", m_refr_pos },
    { "refr_size", m_refr_size },
    { "set_bg_color", m_set_bg_color },
    { "set_bg_opa", m_set_bg_opa },
    { "set_radius", m_set_radius },
    { "set_border_color", m_set_border_color },
    { "set_border_width", m_set_border_width },
    { "set_text", m_set_text },
    { "set_text_font", m_set_text_font },
    { "set_text_color", m_set_text_color },
    { "set_long_mode", m_set_long_mode },
    { "del", m_del },
    { NULL, NULL }
};

static const bnfuncinfo label_methods[] = {
    { "_p", NULL },
    { "init", ctor_label },
    { "set_pos", m_set_pos },
    { "set_size", m_set_size },
    { "set_width", m_set_width },
    { "set_align", m_set_align },
    { "center", m_center },
    { "move_foreground", m_move_foreground },
    { "add_flag", m_add_flag },
    { "clear_flag", m_clear_flag },
    { "remove_style_all", m_remove_style_all },
    { "refr_pos", m_refr_pos },
    { "refr_size", m_refr_size },
    { "set_bg_color", m_set_bg_color },
    { "set_bg_opa", m_set_bg_opa },
    { "set_radius", m_set_radius },
    { "set_text", m_set_text },
    { "set_text_font", m_set_text_font },
    { "set_text_color", m_set_text_color },
    { "set_long_mode", m_set_long_mode },
    { "del", m_del },
    { NULL, NULL }
};

static const bnfuncinfo btn_methods[] = {
    { "_p", NULL },
    { "init", ctor_btn },
    { "set_pos", m_set_pos },
    { "set_size", m_set_size },
    { "set_width", m_set_width },
    { "set_align", m_set_align },
    { "center", m_center },
    { "move_foreground", m_move_foreground },
    { "add_flag", m_add_flag },
    { "clear_flag", m_clear_flag },
    { "remove_style_all", m_remove_style_all },
    { "refr_pos", m_refr_pos },
    { "refr_size", m_refr_size },
    { "set_bg_color", m_set_bg_color },
    { "set_bg_opa", m_set_bg_opa },
    { "set_radius", m_set_radius },
    { "set_border_color", m_set_border_color },
    { "set_border_width", m_set_border_width },
    { "del", m_del },
    { NULL, NULL }
};

void berry_lvobj_register(bvm *vm)
{
    be_regclass(vm, "lv_obj", obj_methods);
    be_regclass(vm, "lv_label", label_methods);
    be_regclass(vm, "lv_btn", btn_methods);
    be_regfunc(vm, "lv_load_screen", l_load_screen);
    be_regfunc(vm, "lv_handle", l_handle);
}
