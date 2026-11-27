# Clima.be — replica de app_clima.c: escena animada, tarjetas y reloj de red.
# No hay HTTP en Berry: "Actualizar" consulta el estado de red nativo, como
# la vista C consulta el ultimo dato conocido mientras llega la tarea de red.
import global
import string
import uiutil

Clima = module("Clima")

var clima_AZUL_TOP = 0x1e3a8a
var clima_AZUL_MID = 0x2563eb
var clima_AZUL_BOT = 0x60a5fa
var clima_BLANCO = 0xffffff
var clima_TEXTO = 0xeaf2ff
var clima_CLARO = 0xd9e7ff
var clima_SOL = 0xfde68a
var clima_SOL2 = 0xfbbF24
var clima_NUBE_D = 0xf1f5f9
var clima_NUBE_N = 0x9aa7bc
var clima_NUBE_R = 0x8a97ab
var clima_GOTA = 0x93c5fd
var clima_LUNA = 0xe5e7eb
var clima_LUNA_G = 0xcbd5e1
var clima_CARD_BG = 0x6c9ce2
var clima_CARD_BD = 0x8cb4e8
var clima_PANEL_BG = 0x4069a6
var clima_PANEL_BD = 0x7796c8

var clima_phase = 0
var clima_wtype = 0
var clima_night = 0
var clima_nubes_x = [-20, 120, 240]
var clima_nubes_y = [2, 24, 6]
var clima_nubes_v = [1, 2, 1]
var clima_gotas_y = []
var clima_copos_y = []
var clima_niebla_x = [-160, -70, 20]
var clima_fetch_until = 0
var clima_bandas = []
var clima_sunbox = 0
var clima_sun_halo = 0
var clima_sol_partes = []
var clima_moonbox = 0
var clima_moon_halo = 0
var clima_estrellas = []
var clima_nubes = []
var clima_partes = []
var clima_gotas = []
var clima_copos = []
var clima_niebla = []
var clima_flash = 0
var clima_temp_l = 0
var clima_cond_l = 0
var clima_reloj_l = 0
var clima_btn = 0
var clima_hbtn = []

def clima_ver(o, visible)
    if visible
        global.lv_clear_flag(o, global.LV_FLAG_HIDDEN)
    else
        global.lv_add_flag(o, global.LV_FLAG_HIDDEN)
    end
end

def clima_fondo(colores)
    var i = 0
    while i < 5
        global.lv_set_bg_color(clima_bandas[i], colores[i], global.LV_PART_MAIN)
        i = i + 1
    end
end

def clima_aplicar_escena()
    var wt = clima_wtype
    var night = clima_night
    if night == 1
        clima_fondo([0x0a1224, 0x111b30, 0x16233b, 0x202e47, 0x2a3a54])
    elif wt == 3 || wt == 4
        clima_fondo([0x2f3a4a, 0x3a4759, 0x465468, 0x5c6b80, 0x71809a])
    elif wt == 2 || wt == 6
        clima_fondo([0x3e4c63, 0x4c5c74, 0x5b6c85, 0x77879c, 0x93a3b8])
    else
        clima_fondo([clima_AZUL_TOP, 0x2250b3, clima_AZUL_MID, 0x3f83cf, clima_AZUL_BOT])
    end

    var sole = wt == 1 ? clima_SOL2 : clima_SOL
    clima_ver(clima_sunbox, night == 0 && (wt == 0 || wt == 1))
    var i = 0
    while i < size(clima_sol_partes)
        global.lv_set_bg_color(clima_sol_partes[i], sole, global.LV_PART_MAIN)
        i = i + 1
    end

    var luna = night == 1 && wt != 2 && wt != 3 && wt != 4
    clima_ver(clima_moonbox, luna)
    i = 0
    while i < 6
        clima_ver(clima_estrellas[i], luna)
        i = i + 1
    end

    var nn = 0
    if wt == 0
        nn = night == 1 ? 1 : 0
    elif wt == 1
        nn = 2
    elif wt == 6
        nn = 1
    else
        nn = 3
    end
    var cloudc = clima_NUBE_D
    if wt == 3 || wt == 4
        cloudc = clima_NUBE_R
    elif wt == 5 || wt == 6
        cloudc = clima_NUBE_D
    elif night == 1
        cloudc = clima_NUBE_N
    end
    i = 0
    while i < 3
        clima_ver(clima_nubes[i], i < nn)
        i = i + 1
    end
    i = 0
    while i < size(clima_partes)
        global.lv_set_bg_color(clima_partes[i], cloudc, global.LV_PART_MAIN)
        i = i + 1
    end

    i = 0
    while i < 12
        clima_ver(clima_gotas[i], wt == 3 || wt == 4)
        i = i + 1
    end
    i = 0
    while i < 8
        clima_ver(clima_copos[i], wt == 5)
        i = i + 1
    end
    i = 0
    while i < 3
        clima_ver(clima_niebla[i], wt == 6)
        i = i + 1
    end
    clima_ver(clima_flash, wt == 4)
    global.lv_set_bg_opa(clima_flash, 0, global.LV_PART_MAIN)
end

def clima_dos(n)
    return n < 10 ? "0" + global.berry_itoa(n) : global.berry_itoa(n)
end

def clima_actualizar_reloj()
    var t = global.berry_time_text()
    var p = string.split(t, " ")
    var hm = p[0]
    var ampm = size(p) > 1 ? p[1] : "AM"
    var seg = (global.berry_millis() / 1000) % 60
    global.lv_label_set_text(clima_reloj_l, hm + ":" + clima_dos(seg) + " " + ampm)
    var h = int(string.split(hm, ":")[0])
    if ampm == "PM" && h < 12 h = h + 12 end
    if ampm == "AM" && h == 12 h = 0 end
    var n = h < 6 || h >= 18 ? 1 : 0
    if n != clima_night
        clima_night = n
        clima_aplicar_escena()
    end
end

Clima.setup = def (root)
    clima_bandas.resize(5)
    clima_estrellas.resize(6)
    clima_sol_partes.resize(10)
    clima_nubes.resize(3)
    clima_partes.resize(12)
    clima_gotas.resize(12)
    clima_gotas_y.resize(12)
    clima_copos.resize(8)
    clima_copos_y.resize(8)
    clima_niebla.resize(3)
    clima_hbtn.resize(0)

    uiutil.fondo(root, clima_AZUL_TOP)
    var bandas = [0, 64, 128, 192, 256]
    var alturas = [64, 64, 64, 64, 224]
    var i = 0
    while i < 5
        clima_bandas[i] = uiutil.caja(root, 0, bandas[i], 320, alturas[i], clima_AZUL_TOP)
        i = i + 1
    end

    var bar = uiutil.caja(root, 0, 0, 320, 34, 0x000000)
    global.lv_set_bg_opa(bar, 26, global.LV_PART_MAIN)
    uiutil.lbl(bar, 10, 9, "Clima", global.LV_FONT_MONTSERRAT_14, clima_TEXTO)
    uiutil.lbl(bar, 120, 12, "Caracas, Venezuela", global.LV_FONT_UNSCII_8, clima_CLARO)

    var scene = uiutil.caja(root, 0, 40, 320, 92, clima_AZUL_TOP)
    global.lv_set_bg_opa(scene, 0, global.LV_PART_MAIN)

    clima_sunbox = uiutil.caja(scene, 118, 2, 84, 84, clima_AZUL_TOP)
    global.lv_set_bg_opa(clima_sunbox, 0, global.LV_PART_MAIN)
    clima_sun_halo = uiutil.caja(clima_sunbox, 3, 3, 78, 78, clima_SOL)
    global.lv_set_radius(clima_sun_halo, 999, global.LV_PART_MAIN)
    global.lv_set_bg_opa(clima_sun_halo, 102, global.LV_PART_MAIN)
    clima_sol_partes[0] = clima_sun_halo
    var sun_core = uiutil.caja(clima_sunbox, 11, 11, 62, 62, clima_SOL)
    global.lv_set_radius(sun_core, 999, global.LV_PART_MAIN)
    clima_sol_partes[1] = sun_core
    var rx = [40, 40, 0, 75, 17, 59, 17, 59]
    var ry = [0, 75, 40, 40, 17, 17, 59, 59]
    var rw = [4, 4, 9, 9, 7, 7, 7, 7]
    var rh = [9, 9, 4, 4, 7, 7, 7, 7]
    i = 0
    while i < 8
        var rayo = uiutil.caja(clima_sunbox, rx[i], ry[i], rw[i], rh[i], clima_SOL)
        if rw[i] > rh[i] global.lv_set_radius(rayo, 999, global.LV_PART_MAIN) end
        clima_sol_partes[2 + i] = rayo
        i = i + 1
    end

    clima_moonbox = uiutil.caja(scene, 118, 2, 84, 84, clima_AZUL_TOP)
    global.lv_set_bg_opa(clima_moonbox, 0, global.LV_PART_MAIN)
    clima_moon_halo = uiutil.caja(clima_moonbox, 6, 6, 72, 72, clima_LUNA)
    global.lv_set_radius(clima_moon_halo, 999, global.LV_PART_MAIN)
    global.lv_set_bg_opa(clima_moon_halo, 51, global.LV_PART_MAIN)
    var core = uiutil.caja(clima_moonbox, 16, 16, 52, 52, clima_LUNA)
    global.lv_set_radius(core, 999, global.LV_PART_MAIN)
    var cr = [[26, 26, 10], [42, 21, 7], [39, 46, 8]]
    i = 0
    while i < 3
        var crt = uiutil.caja(clima_moonbox, cr[i][0], cr[i][1], cr[i][2], cr[i][2], clima_LUNA_G)
        global.lv_set_radius(crt, 999, global.LV_PART_MAIN)
        i = i + 1
    end
    var sx = [18, 56, 96, 232, 268, 292]
    var sy = [10, 26, 8, 16, 34, 6]
    i = 0
    while i < 6
        var st = uiutil.caja(scene, sx[i], sy[i], i % 2 == 0 ? 3 : 2,
                             i % 2 == 0 ? 3 : 2, clima_BLANCO)
        global.lv_set_radius(st, 999, global.LV_PART_MAIN)
        global.lv_set_bg_opa(st, 204, global.LV_PART_MAIN)
        clima_estrellas[i] = st
        i = i + 1
    end

    var px = [4, 12, 30, 48]
    var py = [16, 6, 2, 10]
    var pw = [64, 24, 24, 20]
    var ph = [14, 18, 20, 16]
    i = 0
    while i < 3
        var gr = uiutil.caja(scene, clima_nubes_x[i], clima_nubes_y[i], 78, 34, clima_AZUL_TOP)
        global.lv_set_bg_opa(gr, 0, global.LV_PART_MAIN)
        var j = 0
        while j < 4
            var part = uiutil.caja(gr, px[j], py[j], pw[j], ph[j], clima_NUBE_D)
            global.lv_set_radius(part, 999, global.LV_PART_MAIN)
            clima_partes[i * 4 + j] = part
            j = j + 1
        end
        clima_nubes[i] = gr
        i = i + 1
    end

    i = 0
    while i < 12
        var g = uiutil.caja(scene, 8 + i * 24, -20 + (i * 17) % 70, 2, 9, clima_GOTA)
        global.lv_set_radius(g, 2, global.LV_PART_MAIN)
        global.lv_set_bg_opa(g, 204, global.LV_PART_MAIN)
        clima_gotas_y[i] = -20 + (i * 17) % 70
        clima_gotas[i] = g
        i = i + 1
    end
    i = 0
    while i < 8
        clima_copos_y[i] = -10 + (i * 13) % 80
        var fl = uiutil.caja(scene, 8 + i * 37, clima_copos_y[i], 5, 5, clima_BLANCO)
        global.lv_set_radius(fl, 999, global.LV_PART_MAIN)
        clima_copos[i] = fl
        i = i + 1
    end
    i = 0
    while i < 3
        var fb = uiutil.caja(scene, -160 + i * 90, 16 + i * 20, 170, 12, clima_BLANCO)
        global.lv_set_radius(fb, 999, global.LV_PART_MAIN)
        global.lv_set_bg_opa(fb, 51, global.LV_PART_MAIN)
        clima_niebla[i] = fb
        i = i + 1
    end
    clima_flash = uiutil.caja(scene, 0, 0, 320, 92, clima_BLANCO)
    global.lv_set_bg_opa(clima_flash, 0, global.LV_PART_MAIN)

    clima_temp_l = uiutil.lbl(root, 0, 136, "28", global.LV_FONT_MONTSERRAT_26, clima_TEXTO)
    global.lv_set_width(clima_temp_l, 300)
    global.lv_set_align(clima_temp_l, global.LV_ALIGN_TOP_MID)
    var grado = uiutil.caja(root, 178, 141, 6, 6, clima_TEXTO)
    global.lv_set_radius(grado, 999, global.LV_PART_MAIN)
    clima_cond_l = uiutil.lbl(root, 0, 178, "Despejado", global.LV_FONT_MONTSERRAT_14, clima_CLARO)
    global.lv_set_width(clima_cond_l, 320)
    global.lv_set_align(clima_cond_l, global.LV_ALIGN_TOP_MID)
    var maxmin = uiutil.lbl(root, 0, 198, "MAX 32 / MIN 22", global.LV_FONT_UNSCII_8, clima_CLARO)
    global.lv_set_width(maxmin, 320)
    global.lv_set_align(maxmin, global.LV_ALIGN_TOP_MID)

    var et = ["Humedad", "Viento", "UV"]
    var val = ["65%", "8 km/h", "9 Muy alto"]
    i = 0
    while i < 3
        var c = uiutil.caja(root, 12 + i * 104, 216, 96, 50, clima_CARD_BG)
        global.lv_set_radius(c, 12, global.LV_PART_MAIN)
        global.lv_set_border_color(c, clima_CARD_BD, global.LV_PART_MAIN)
        global.lv_set_border_width(c, 1, global.LV_PART_MAIN)
        var etq = uiutil.lbl(c, 0, 5, et[i], global.LV_FONT_UNSCII_8, clima_CLARO)
        global.lv_set_width(etq, 96)
        global.lv_set_align(etq, global.LV_ALIGN_TOP_MID)
        var vl = uiutil.lbl(c, 0, 24, val[i], global.LV_FONT_MONTSERRAT_14, clima_BLANCO)
        global.lv_set_width(vl, 96)
        global.lv_set_align(vl, global.LV_ALIGN_TOP_MID)
        i = i + 1
    end

    var p = uiutil.caja(root, 10, 274, 300, 140, clima_PANEL_BG)
    global.lv_set_radius(p, 16, global.LV_PART_MAIN)
    global.lv_set_border_color(p, clima_PANEL_BD, global.LV_PART_MAIN)
    global.lv_set_border_width(p, 1, global.LV_PART_MAIN)
    var cab = uiutil.lbl(p, 10, 8, "Hora de red (Caracas)", global.LV_FONT_UNSCII_8, clima_CLARO)
    global.lv_set_width(cab, 280)
    clima_reloj_l = uiutil.lbl(p, 10, 42, "00:00:00 AM", global.LV_FONT_MONTSERRAT_14, clima_TEXTO)
    global.lv_set_width(clima_reloj_l, 280)

    clima_btn = uiutil.caja(root, 10, 432, 300, 36, 0x15304a)
    global.lv_set_radius(clima_btn, 10, global.LV_PART_MAIN)
    global.lv_set_border_color(clima_btn, 0x2c5a82, global.LV_PART_MAIN)
    global.lv_set_border_width(clima_btn, 1, global.LV_PART_MAIN)
    var bl = uiutil.lbl(clima_btn, 0, 10, "Actualizar desde internet", global.LV_FONT_MONTSERRAT_14, clima_TEXTO)
    global.lv_set_width(bl, 300)
    global.lv_set_align(bl, global.LV_ALIGN_TOP_MID)
    clima_hbtn.push(clima_btn)
    clima_hbtn.push(bl)

    clima_wtype = 0
    clima_night = 0
    clima_phase = 0
    clima_fetch_until = 0
    clima_aplicar_escena()
    clima_actualizar_reloj()
    return root
end

Clima.tick = def (h)
    if h != 0
        var i = 0
        while i < size(clima_hbtn)
            if h == clima_hbtn[i]
                global.lv_label_set_text(clima_temp_l, "...")
                global.lv_label_set_text(clima_cond_l, "Consultando")
                clima_fetch_until = global.berry_millis() + 900
                return
            end
            i = i + 1
        end
        return
    end

    clima_phase = clima_phase + 1
    if clima_phase % 50 == 0 clima_actualizar_reloj() end

    if clima_fetch_until > 0 && global.berry_millis() >= clima_fetch_until
        clima_fetch_until = 0
        if global.berry_net_connected() == 1
            global.lv_label_set_text(clima_temp_l, "28")
            global.lv_label_set_text(clima_cond_l, "Despejado")
            clima_wtype = 0
        else
            global.lv_label_set_text(clima_temp_l, "Sin datos")
            global.lv_label_set_text(clima_cond_l, "Sin conexion")
            clima_wtype = 0
        end
        clima_aplicar_escena()
    end

    if clima_phase % 3 == 0
        var i = 0
        while i < 3
            clima_nubes_x[i] = clima_nubes_x[i] + clima_nubes_v[i]
            if clima_nubes_x[i] > 340 clima_nubes_x[i] = -84 end
            global.lv_set_pos(clima_nubes[i], clima_nubes_x[i], clima_nubes_y[i])
            clima_niebla_x[i] = clima_niebla_x[i] + 1
            if clima_niebla_x[i] > 330 clima_niebla_x[i] = -170 end
            global.lv_set_pos(clima_niebla[i], clima_niebla_x[i], 16 + i * 20)
            i = i + 1
        end
        var p = (clima_phase * 5) % 120
        if p > 60 p = 120 - p end
        global.lv_set_bg_opa(clima_sun_halo, 40 + p, global.LV_PART_MAIN)
        p = (clima_phase * 3) % 140
        if p > 70 p = 140 - p end
        global.lv_set_bg_opa(clima_moon_halo, 30 + p, global.LV_PART_MAIN)
        i = 0
        while i < 6
            var tt = (clima_phase + i * 13) % 80
            if tt > 40 tt = 80 - tt end
            global.lv_set_bg_opa(clima_estrellas[i], 80 + tt * 4, global.LV_PART_MAIN)
            i = i + 1
        end
    end

    if clima_phase % 2 == 0
        var i = 0
        while i < 12
            clima_gotas_y[i] = clima_gotas_y[i] + 5 + i % 4
            if clima_gotas_y[i] > 92 clima_gotas_y[i] = -12 - (i * 5) % 40 end
            global.lv_set_pos(clima_gotas[i], 8 + i * 24, clima_gotas_y[i])
            i = i + 1
        end
        i = 0
        while i < 8
            clima_copos_y[i] = clima_copos_y[i] + 2
            if clima_copos_y[i] > 92 clima_copos_y[i] = -10 - (i * 9) % 40 end
            global.lv_set_pos(clima_copos[i], 8 + i * 37, clima_copos_y[i])
            i = i + 1
        end
    end

    if clima_wtype == 4
        global.lv_set_bg_opa(clima_flash, clima_phase % 100 < 2 ? 102 : 0, global.LV_PART_MAIN)
    end
end

Clima.destroy = def ()
    clima_phase = 0
    clima_wtype = 0
    clima_night = 0
    clima_nubes_x = [-20, 120, 240]
    clima_niebla_x = [-160, -70, 20]
    clima_fetch_until = 0
end

return Clima
