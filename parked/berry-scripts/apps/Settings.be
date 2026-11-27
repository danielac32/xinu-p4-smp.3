# Settings.be — réplica de ui/app_settings.c (320x480).
# PANTALLA (brillo y tiempo de espera), CONEXIONES (Wi-Fi real vía natives,
# Bluetooth y modo avión), SONIDO (volumen) y SISTEMA (batería real).
import global
import uiutil

st_settings = module("Settings")

var st_C_TOP      = 0x121b2f
var st_C_BOT      = 0x0b1220
var st_C_BAR_BD   = 0x2a3344
var st_C_TEXTO    = 0xeaf2ff
var st_C_MUTED    = 0x9fb3d1
var st_C_GRUPO    = 0x1b2638
var st_C_GRUPO_BD = 0x2a3344
var st_C_SEP      = 0x263145
var st_C_VERDE    = 0x34d399
var st_C_GRIS     = 0x3a4557
var st_C_AZUL     = 0x4da3ff
var st_C_AMAR     = 0xfacc15
var st_C_SLIDER_W = 70
var st_C_SLIDER_X = 230

var st_TIMEOUT_TXT = ["1 min", "2 min", "5 min", "10 min", "Nunca"]

var st_bri = 70
var st_vol = 45
var st_timeout_i = 1
var st_bt = 1
var st_air = 0
var st_wifi = 0
var st_wifi_pending = -1
var st_wifi_ticks = 0
var st_ultimo = 0

var st_H = []
var st_A = []
var st_subs = []
var st_togs = []
var st_fillBri = 0
var st_fillVol = 0
var st_valTimeout = 0
var st_batLbl = 0

def st_reg(o, acc)
    if o > 0
        st_H.push(o)
        st_A.push(acc)
    end
end

def st_accion(h)
    var i = 0
    while i < size(st_H)
        if h == st_H[i] return st_A[i] end
        i = i + 1
    end
    return ""
end

def st_centro(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    return l
end

def st_derecho(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_RIGHT_MID)
    return l
end

def st_seccion(p, y, t)
    uiutil.lbl(p, 12, y, t, global.LV_FONT_UNSCII_8, st_C_MUTED)
end

def st_grupo(p, y, h)
    var g = uiutil.caja(p, 8, y, 304, h, st_C_GRUPO)
    global.lv_set_border_width(g, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(g, st_C_GRUPO_BD, global.LV_PART_MAIN)
    global.lv_set_radius(g, 14, global.LV_PART_MAIN)
    return g
end

def st_poner_tog(id, on)
    var t = st_togs[id]
    if t == nil return end
    global.lv_set_bg_color(t[0], on == 1 ? st_C_VERDE : st_C_GRIS, global.LV_PART_MAIN)
    global.lv_set_pos(t[1], on == 1 ? 16 : 2, 2)
end

def st_actualizar_wifi()
    st_poner_tog(2, st_wifi)
    if st_wifi_pending > 0
        global.lv_label_set_text(st_subs[2], "Procesando...")
    elif st_wifi == 1
        global.lv_label_set_text(st_subs[2], "Conectado")
    elif global.berry_net_connected() == 1
        global.lv_label_set_text(st_subs[2], "Desconectado")
    else
        global.lv_label_set_text(st_subs[2], "Apagado")
    end
end

def st_aplicar_brillo(pct)
    if pct < 0 pct = 0 end
    if pct > 100 pct = 100 end
    st_bri = pct
    global.lv_set_width(st_fillBri, st_C_SLIDER_W * pct / 100)
    global.lv_label_set_text(st_subs[0], "Brillo " + global.berry_itoa(pct) + "%")
end

def st_aplicar_volumen(pct)
    if pct < 0 pct = 0 end
    if pct > 100 pct = 100 end
    st_vol = pct
    global.lv_set_width(st_fillVol, st_C_SLIDER_W * pct / 100)
    global.lv_label_set_text(st_subs[5], "Volumen " + global.berry_itoa(pct) + "%")
end

def st_aplicar_timeout()
    global.lv_label_set_text(st_valTimeout, st_TIMEOUT_TXT[st_timeout_i])
end

def st_leer_bateria()
    var p = global.berry_power_percent()
    if p < 0
        global.lv_label_set_text(st_batLbl, "No disponible")
    else
        global.lv_label_set_text(st_batLbl, global.berry_itoa(p) + "%")
    end
end

def st_fila(g, id, y, ic, letra, titulo, sub, acc)
    var r = uiutil.caja(g, 0, y, 304, 37, 0x000000)
    global.lv_set_bg_opa(r, 0, global.LV_PART_MAIN)
    var sep = uiutil.caja(r, 0, 36, 304, 1, st_C_SEP)
    global.lv_set_bg_opa(sep, 204, global.LV_PART_MAIN)
    var ico = uiutil.caja(r, 8, 4, 28, 28, ic)
    global.lv_set_radius(ico, 8, global.LV_PART_MAIN)
    global.lv_set_bg_opa(ico, 153, global.LV_PART_MAIN)
    st_centro(ico, 0, 7, 28, letra, global.LV_FONT_UNSCII_8, st_C_TEXTO)
    uiutil.lbl(r, 44, 3, titulo, global.LV_FONT_MONTSERRAT_14, st_C_TEXTO)
    while size(st_subs) <= id st_subs.push(0) end
    st_subs[id] = uiutil.lbl(r, 44, 20, sub, global.LV_FONT_UNSCII_8, st_C_MUTED)
    if acc != ""
        st_reg(r, acc)
    end
    return r
end

def st_slider(row, id, pct)
    var s = uiutil.caja(row, 222, 16, st_C_SLIDER_W, 5, 0x243144)
    global.lv_set_radius(s, 999, global.LV_PART_MAIN)
    var f = uiutil.caja(s, 0, 0, st_C_SLIDER_W * pct / 100, 5, st_C_AZUL)
    global.lv_set_radius(f, 999, global.LV_PART_MAIN)
    st_reg(s, "slider" + global.berry_itoa(id))
    st_reg(f, "slider" + global.berry_itoa(id))
    return f
end

def st_toggle(row, id, on)
    var t = uiutil.caja(row, 250, 8, 34, 20,
                        on == 1 ? st_C_VERDE : st_C_GRIS)
    global.lv_set_radius(t, 999, global.LV_PART_MAIN)
    var knob = uiutil.caja(t, on == 1 ? 16 : 2, 2, 16, 16, 0xffffff)
    global.lv_set_radius(knob, 999, global.LV_PART_MAIN)
    st_reg(t, "tog" + global.berry_itoa(id))
    while size(st_togs) <= id st_togs.push([0, 0]) end
    st_togs[id] = [t, knob]
end

st_settings.setup = def (root)
    st_H = []
    st_A = []
    st_subs = []
    st_togs = []
    st_wifi = global.berry_net_connected()
    st_wifi_pending = -1
    st_wifi_ticks = 0
    st_ultimo = global.berry_millis()

    uiutil.caja(root, 0, 0, 320, 480, st_C_TOP)
    uiutil.caja(root, 0, 240, 320, 240, st_C_BOT)

    # .bar
    var bar = uiutil.caja(root, 0, 0, 320, 34, st_C_TOP)
    global.lv_set_bg_opa(bar, 178, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, st_C_BAR_BD, global.LV_PART_MAIN)
    uiutil.lbl(bar, 10, 9, "Ajustes", global.LV_FONT_MONTSERRAT_14, st_C_TEXTO)
    uiutil.lbl(bar, 220, 11, "Configuracion", global.LV_FONT_UNSCII_8, st_C_MUTED)
    uiutil.lbl(root, 14, 44, "Ajustes", global.LV_FONT_MONTSERRAT_18, st_C_TEXTO)

    # ---- PANTALLA ----
    st_seccion(root, 74, "PANTALLA")
    var g = st_grupo(root, 86, 74)
    var r = st_fila(g, 0, 0, 0x2d5a8a, "B", "Brillo", "Brillo 70%", "")
    st_fillBri = st_slider(r, 0, st_bri)
    r = st_fila(g, 1, 37, 0x1d5c66, "T", "Tiempo de espera",
                "Apagar pantalla", "row1")
    st_valTimeout = st_derecho(r, 222, 13, 72,
                               st_TIMEOUT_TXT[st_timeout_i],
                               global.LV_FONT_UNSCII_8, st_C_MUTED)
    st_reg(st_valTimeout, "row1")

    # ---- CONEXIONES ----
    st_seccion(root, 164, "CONEXIONES")
    g = st_grupo(root, 176, 111)
    r = st_fila(g, 2, 0, 0x1e6048, "W", "Wi-Fi", "Conectado", "")
    st_toggle(r, 2, st_wifi)
    r = st_fila(g, 3, 37, 0x2d5a8a, "B", "Bluetooth", "Activado", "")
    st_toggle(r, 3, st_bt)
    r = st_fila(g, 4, 74, 0x7a4a20, "A", "Modo avion", "Desactivado", "")
    st_toggle(r, 4, st_air)

    # ---- SONIDO ----
    st_seccion(root, 291, "SONIDO")
    g = st_grupo(root, 303, 37)
    r = st_fila(g, 5, 0, 0x7a4a20, "V", "Volumen", "Volumen 45%", "")
    st_fillVol = st_slider(r, 5, st_vol)

    # ---- SISTEMA ----
    st_seccion(root, 344, "SISTEMA")
    g = st_grupo(root, 356, 37)
    st_fila(g, 6, 0, 0x1d5c66, "P", "Bateria", "100%", "")
    st_batLbl = st_subs[6]

    st_aplicar_brillo(st_bri)
    st_aplicar_volumen(st_vol)
    st_aplicar_timeout()
    st_actualizar_wifi()
    st_leer_bateria()
end

st_settings.tick = def (h)
    if h == 0
        var ahora = global.berry_millis()
        if ahora - st_ultimo < 1000 return end
        st_ultimo = ahora
        if st_wifi_pending >= 0
            st_wifi_ticks = st_wifi_ticks + 1
            if st_wifi_ticks >= 1
                st_wifi = st_wifi_pending
                st_wifi_pending = -1
                st_wifi_ticks = 0
                st_actualizar_wifi()
            end
        end
        st_leer_bateria()
        return
    end
    var acc = st_accion(h)
    if acc == "row1"
        st_timeout_i = st_timeout_i + 1
        if st_timeout_i >= size(st_TIMEOUT_TXT) st_timeout_i = 0 end
        st_aplicar_timeout()
    elif acc == "slider0"
        var x = global.lv_event_point_x() - st_C_SLIDER_X
        if x < 0 x = 0 end
        if x > st_C_SLIDER_W x = st_C_SLIDER_W end
        st_aplicar_brillo(x * 100 / st_C_SLIDER_W)
    elif acc == "slider5"
        var x = global.lv_event_point_x() - st_C_SLIDER_X
        if x < 0 x = 0 end
        if x > st_C_SLIDER_W x = st_C_SLIDER_W end
        st_aplicar_volumen(x * 100 / st_C_SLIDER_W)
    elif acc == "tog2"
        if st_wifi == 1
            st_wifi_pending = 0
            global.lv_label_set_text(st_subs[2], "Desconectando...")
        else
            st_wifi_pending = 1
            global.lv_label_set_text(st_subs[2], "Conectando...")
        end
        st_wifi_ticks = 0
    elif acc == "tog3"
        if st_bt == 1 st_bt = 0 else st_bt = 1 end
        st_poner_tog(3, st_bt)
        global.lv_label_set_text(st_subs[3], st_bt == 1 ? "Activado" : "Desactivado")
    elif acc == "tog4"
        if st_air == 1 st_air = 0 else st_air = 1 end
        st_poner_tog(4, st_air)
        global.lv_label_set_text(st_subs[4], st_air == 1 ? "Activado" : "Desactivado")
        if st_air == 1 && st_wifi == 1
            st_wifi = 0
            st_wifi_pending = -1
            st_actualizar_wifi()
        end
    end
end

st_settings.destroy = def ()
    st_H = []
    st_A = []
    st_subs = []
    st_togs = []
    st_wifi_pending = -1
    st_wifi_ticks = 0
end

return st_settings
