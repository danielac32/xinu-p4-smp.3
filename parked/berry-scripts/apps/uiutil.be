# uiutil.be — helpers comunes para las apps del dashboard Berry.
import global

def limpio(o)
    global.lv_remove_style_all(o)
    global.lv_clear_flag(o, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(o, global.LV_FLAG_EVENT_BUBBLE)
end

def caja(p, x, y, w, h, color)
    var o = global.lv_obj_create(p)
    limpio(o)
    global.lv_set_pos(o, x, y)
    global.lv_set_size(o, w, h)
    global.lv_set_bg_color(o, color, global.LV_PART_MAIN)
    global.lv_set_bg_opa(o, 255, global.LV_PART_MAIN)
    return o
end

def lbl(p, x, y, texto, fuente, color)
    var o = global.lv_label_create(p)
    limpio(o)
    global.lv_set_pos(o, x, y)
    global.lv_label_set_font(o, fuente)
    global.lv_label_set_color(o, color, global.LV_PART_MAIN)
    global.lv_label_set_text(o, texto)
    return o
end

def boton(p, x, y, w, h, texto, bg)
    var b = global.lv_btn_create(p)
    limpio(b)
    global.lv_set_pos(b, x, y)
    global.lv_set_size(b, w, h)
    global.lv_set_radius(b, 8, global.LV_PART_MAIN)
    global.lv_set_bg_color(b, bg, global.LV_PART_MAIN)
    var t = lbl(b, 0, 0, texto, global.LV_FONT_UNSCII_8, 0xeaf2ff)
    global.lv_set_align(t, global.LV_ALIGN_CENTER)
    return b
end

def barra(p, x, y, w, color)
    var track = global.lv_obj_create(p)
    limpio(track)
    global.lv_set_pos(track, x, y)
    global.lv_set_size(track, w, 8)
    global.lv_set_radius(track, 999, global.LV_PART_MAIN)
    global.lv_set_bg_color(track, 0x253349, global.LV_PART_MAIN)
    var fill = global.lv_obj_create(track)
    limpio(fill)
    global.lv_set_size(fill, w, 8)
    global.lv_set_radius(fill, 999, global.LV_PART_MAIN)
    global.lv_set_bg_color(fill, color, global.LV_PART_MAIN)
    return fill
end

def fondo(p, color)
    var o = global.lv_obj_create(p)
    limpio(o)
    global.lv_set_size(o, 320, 480)
    global.lv_set_bg_color(o, color, global.LV_PART_MAIN)
    return o
end

uiutil = module("uiutil")
uiutil.limpio = limpio
uiutil.caja = caja
uiutil.lbl = lbl
uiutil.boton = boton
uiutil.barra = barra
uiutil.fondo = fondo
return uiutil
