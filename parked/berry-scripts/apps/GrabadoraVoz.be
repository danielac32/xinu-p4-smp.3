# GrabadoraVoz.be — réplica de ui/app_grabadora-voz.c (320x480).
# Franja morada, "Grabando...", cronómetro, 18 barras de onda, tres botones
# circulares y lista de cuatro grabaciones con mini-barra de progreso.
import global
import uiutil

gz_grab = module("GrabadoraVoz")

var gz_BG_TOP  = 0x171225
var gz_BG_MID  = 0x121b2f
var gz_BG_BOT  = 0x0b1220
var gz_TEXTO   = 0xeaf2ff
var gz_MUTED   = 0x9fb3d1
var gz_ROSA    = 0xfb7185
var gz_ROSA2   = 0xf43f5e
var gz_AZUL    = 0x4da3ff
var gz_AZUL_BD = 0x93c5fd
var gz_ITEM_BG = 0x151f30
var gz_ITEM_BD = 0x222e41
var gz_BTN_BG  = 0x1e2839
var gz_BTN_BD  = 0x273349
var gz_AMAR    = 0xfcd34d

var gz_BASE = [12, 24, 38, 20, 46, 30, 50, 26, 40, 18, 34, 22,
               46, 38, 50, 20, 30, 24]

var gz_seg = 0
var gz_grabando = 0
var gz_pausa = 0
var gz_etiqueta = 0
var gz_playIdx = 0
var gz_playProg = 35
var gz_rnd = 12345
var gz_ultimo = 0

var gz_nom = ["Nota reunion", "Idea proyecto", "Recordatorio compras", "Clase guitarra"]
var gz_fec = ["Hoy - 09:15", "Ayer - 18:40", "17 Nov - 12:05", "16 Nov - 20:10"]
var gz_dur = ["01:12", "00:48", "00:23", "03:34"]

var gz_H = []
var gz_A = []
var gz_dot = 0
var gz_stateLbl = 0
var gz_timeLbl = 0
var gz_pauseLbl = 0
var gz_mainLbl = 0
var gz_onda = []
var gz_fila = []
var gz_playLbl = []
var gz_nomLbl = []
var gz_fecLbl = []
var gz_durLbl = []
var gz_barra = []

def gz_reg(o, acc)
    if o > 0
        gz_H.push(o)
        gz_A.push(acc)
    end
end

def gz_accion(h)
    var i = 0
    while i < size(gz_H)
        if h == gz_H[i] return gz_A[i] end
        i = i + 1
    end
    return ""
end

def gz_dos(n)
    if n < 10 return "0" + global.berry_itoa(n) end
    return global.berry_itoa(n)
end

def gz_tiempo(s)
    return gz_dos(s / 60) + ":" + gz_dos(s % 60)
end

def gz_pintar_estado()
    if gz_etiqueta > 0
        global.lv_label_set_text(gz_stateLbl, "Etiqueta anadida")
        global.lv_label_set_color(gz_stateLbl, gz_AMAR, global.LV_PART_MAIN)
    elif gz_grabando == 1 && gz_pausa == 0
        global.lv_label_set_text(gz_stateLbl, "Grabando...")
        global.lv_label_set_color(gz_stateLbl, gz_ROSA, global.LV_PART_MAIN)
    elif gz_grabando == 1 && gz_pausa == 1
        global.lv_label_set_text(gz_stateLbl, "En pausa")
        global.lv_label_set_color(gz_stateLbl, gz_AMAR, global.LV_PART_MAIN)
    else
        global.lv_label_set_text(gz_stateLbl, "Detenida")
        global.lv_label_set_color(gz_stateLbl, gz_MUTED, global.LV_PART_MAIN)
    end
    if gz_grabando == 1 && gz_pausa == 0
        global.lv_clear_flag(gz_dot, global.LV_FLAG_HIDDEN)
    else
        global.lv_add_flag(gz_dot, global.LV_FLAG_HIDDEN)
    end
    global.lv_label_set_text(gz_pauseLbl, gz_pausa == 1 ? ">" : "II")
end

def gz_sensible()
    var i = 0
    while i < 4
        global.lv_label_set_text(gz_nomLbl[i], gz_nom[i])
        global.lv_label_set_text(gz_fecLbl[i], gz_fec[i])
        global.lv_label_set_text(gz_durLbl[i], gz_dur[i])
        var bg = gz_ITEM_BG
        if i == gz_playIdx bg = 0x1b2a40 end
        global.lv_set_bg_color(gz_fila[i], bg, global.LV_PART_MAIN)
        var txt = ">"
        if i == gz_playIdx txt = "II" end
        global.lv_label_set_text(gz_playLbl[i], txt)
        i = i + 1
    end
end

def gz_circulo(p, x, y, d, color)
    var o = uiutil.caja(p, x, y, d, d, color)
    global.lv_set_radius(o, 999, global.LV_PART_MAIN)
    return o
end

def gz_centro(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    return l
end

def gz_principal()
    if gz_grabando == 1
        var i = 3
        while i > 0
            gz_nom[i] = gz_nom[i - 1]
            gz_fec[i] = gz_fec[i - 1]
            gz_dur[i] = gz_dur[i - 1]
            i = i - 1
        end
        gz_nom[0] = "Nueva grabacion"
        gz_fec[0] = "Hoy - ahora"
        gz_dur[0] = gz_tiempo(gz_seg)
        gz_sensible()
        gz_grabando = 0
        gz_pausa = 0
        gz_seg = 0
        global.lv_label_set_text(gz_timeLbl, "00:00")
    else
        gz_grabando = 1
        gz_pausa = 0
        gz_seg = 0
        global.lv_label_set_text(gz_timeLbl, "00:00")
    end
    gz_etiqueta = 0
    gz_pintar_estado()
end

def gz_item_click(i)
    if gz_playIdx == i
        global.lv_label_set_text(gz_playLbl[i], ">")
        gz_playIdx = -1
    else
        if gz_playIdx >= 0
            global.lv_label_set_text(gz_playLbl[gz_playIdx], ">")
            global.lv_set_width(gz_barra[gz_playIdx], 54 * 35 / 100)
        end
        gz_playIdx = i
        gz_playProg = 35
        global.lv_label_set_text(gz_playLbl[i], "II")
    end
    gz_sensible()
end

gz_grab.setup = def (root)
    gz_H = []
    gz_A = []
    gz_onda = []
    gz_fila = []
    gz_playLbl = []
    gz_nomLbl = []
    gz_fecLbl = []
    gz_durLbl = []
    gz_barra = []
    gz_seg = 0
    gz_grabando = 0
    gz_pausa = 0
    gz_etiqueta = 0
    gz_playIdx = 0
    gz_playProg = 35
    gz_rnd = 12345
    gz_ultimo = global.berry_millis()

    uiutil.caja(root, 0, 0, 320, 480, gz_BG_MID)
    uiutil.caja(root, 0, 240, 320, 240, gz_BG_BOT)
    uiutil.caja(root, 0, 0, 320, 180, gz_BG_TOP)

    # .bar
    var bar = uiutil.caja(root, 0, 0, 320, 34, gz_BG_TOP)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, 0x202b3a, global.LV_PART_MAIN)
    uiutil.lbl(bar, 10, 9, "Grabadora de voz", global.LV_FONT_MONTSERRAT_14, gz_TEXTO)
    uiutil.lbl(bar, 208, 12, "12 grabaciones", global.LV_FONT_UNSCII_8, gz_MUTED)

    # .recorder
    gz_dot = uiutil.caja(root, 124, 43, 8, 8, gz_ROSA)
    global.lv_set_radius(gz_dot, 999, global.LV_PART_MAIN)
    gz_stateLbl = gz_centro(root, 140, 39, 110, "Grabando...",
                            global.LV_FONT_UNSCII_8, gz_ROSA)
    gz_timeLbl = gz_centro(root, 0, 56, 320, "00:42",
                           global.LV_FONT_MONTSERRAT_26, gz_TEXTO)

    var i = 0
    while i < 18
        var h = gz_BASE[i]
        gz_onda.push(uiutil.caja(root, 98 + i * 7, 148 - h, 4, h, gz_ROSA))
        i = i + 1
    end

    # .controls: solo los dos botones laterales llevan borde
    var b1 = gz_circulo(root, 71, 162, 42, gz_BTN_BG)
    global.lv_set_border_width(b1, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(b1, gz_BTN_BD, global.LV_PART_MAIN)
    gz_pauseLbl = gz_centro(b1, 0, 12, 42, "II",
                            global.LV_FONT_MONTSERRAT_14, gz_TEXTO)
    var b2 = gz_circulo(root, 131, 154, 58, gz_ROSA2)
    gz_mainLbl = gz_centro(b2, 0, 16, 58, "[]",
                           global.LV_FONT_MONTSERRAT_18, gz_TEXTO)
    var b3 = gz_circulo(root, 207, 162, 42, gz_BTN_BG)
    global.lv_set_border_width(b3, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(b3, gz_BTN_BD, global.LV_PART_MAIN)
    var tagL = gz_centro(b3, 0, 12, 42, "TAG", global.LV_FONT_UNSCII_8, gz_TEXTO)
    gz_reg(b1, "gz_pausa")
    gz_reg(gz_pauseLbl, "gz_pausa")
    gz_reg(b2, "gz_principal")
    gz_reg(gz_mainLbl, "gz_principal")
    gz_reg(b3, "tag")
    gz_reg(tagL, "tag")

    # .list-head
    uiutil.caja(root, 0, 221, 320, 1, 0x202b3a)
    uiutil.lbl(root, 14, 228, "Reproductor / Grabaciones",
               global.LV_FONT_UNSCII_8, gz_MUTED)
    uiutil.lbl(root, 244, 228, "Recientes", global.LV_FONT_UNSCII_8, gz_MUTED)

    # .list
    i = 0
    while i < 4
        var bg = gz_ITEM_BG
        if i == 0 bg = 0x1b2a40 end
        var f = uiutil.caja(root, 10, 250 + i * 55, 300, 50, bg)
        global.lv_set_radius(f, 12, global.LV_PART_MAIN)
        global.lv_set_border_width(f, 1, global.LV_PART_MAIN)
        global.lv_set_border_color(f, gz_ITEM_BD, global.LV_PART_MAIN)
        var pl = gz_circulo(f, 8, 8, 34, i == 0 ? gz_AZUL : 0x1d3a57)
        var pll = gz_centro(pl, 0, 10, 34, i == 0 ? "II" : ">",
                            global.LV_FONT_UNSCII_8,
                            i == 0 ? gz_TEXTO : gz_AZUL_BD)
        gz_nomLbl.push(uiutil.lbl(f, 52, 5, gz_nom[i],
                                  global.LV_FONT_MONTSERRAT_14, gz_TEXTO))
        gz_fecLbl.push(uiutil.lbl(f, 52, 24, gz_fec[i],
                                  global.LV_FONT_UNSCII_8, gz_MUTED))
        gz_durLbl.push(uiutil.lbl(f, 248, 5, gz_dur[i],
                                  global.LV_FONT_UNSCII_8, gz_MUTED))
        uiutil.caja(f, 248, 26, 54, 4, 0x202b3a)
        var fill = uiutil.caja(f, 248, 26, i == 0 ? 18 : 0, 4, gz_AZUL)
        gz_fila.push(f)
        gz_playLbl.push(pll)
        gz_barra.push(fill)
        gz_reg(f, "fila" + global.berry_itoa(i))
        gz_reg(pl, "fila" + global.berry_itoa(i))
        gz_reg(pll, "fila" + global.berry_itoa(i))
        i = i + 1
    end
    gz_pintar_estado()
end

gz_grab.tick = def (h)
    if h == 0
        var ahora = global.berry_millis()
        if ahora - gz_ultimo < 250 return end
        gz_ultimo = ahora
        if gz_etiqueta > 0
            gz_etiqueta = gz_etiqueta - 1
            if gz_etiqueta == 0 gz_pintar_estado() end
        end
        var i = 0
        while i < 18
            gz_rnd = (gz_rnd * 1103515245 + 12345) % 2147483648
            var alt = gz_BASE[i] + int((gz_rnd >> 17) % 9) - 4
            if alt < 4 alt = 4 end
            if alt > 50 alt = 50 end
            if gz_grabando == 1 && gz_pausa == 0
                global.lv_set_height(gz_onda[i], alt)
                global.lv_set_y(gz_onda[i], 148 - alt)
            end
            i = i + 1
        end
        if gz_grabando == 1 && gz_pausa == 0
            gz_seg = gz_seg + 1
            global.lv_label_set_text(gz_timeLbl, gz_tiempo(gz_seg))
        end
        if gz_playIdx >= 0
            gz_playProg = gz_playProg + 2
            if gz_playProg > 100 gz_playProg = 0 end
            global.lv_set_width(gz_barra[gz_playIdx], 54 * gz_playProg / 100)
            if gz_playProg == 0
                global.lv_label_set_text(gz_playLbl[gz_playIdx], ">")
                gz_playIdx = -1
            end
        end
        return
    end
    var acc = gz_accion(h)
    if acc == "gz_pausa"
        if gz_grabando == 1
            if gz_pausa == 1 gz_pausa = 0 else gz_pausa = 1 end
            gz_etiqueta = 0
            gz_pintar_estado()
        end
    elif acc == "gz_principal"
        gz_principal()
    elif acc == "tag"
        gz_etiqueta = 8
        gz_pintar_estado()
    elif acc[0 .. 3] == "fila"
        gz_item_click(int(acc[4 ..]))
    end
end

gz_grab.destroy = def ()
    gz_seg = 0
    gz_grabando = 0
    gz_pausa = 0
    gz_etiqueta = 0
    gz_playIdx = 0
    gz_playProg = 35
    gz_H = []
    gz_A = []
    gz_onda = []
    gz_fila = []
    gz_playLbl = []
    gz_nomLbl = []
    gz_fecLbl = []
    gz_durLbl = []
    gz_barra = []
end

return gz_grab
