# Supernova.be — réplica de ui/app_supernova.c.
# "Vídeo" de 14 s: estrella azul, colapso, flash, ondas de choque,
# escombros, nebulosa y pulsar con haces giratorios.  Estética REC,
# barra de progreso y timecode; controles Repetir / Pausa / 1x-2x.
import global
import uiutil

supernova = module("Supernova")

var supernova_NPART = 64
var supernova_NNEB = 6
var supernova_NEST = 44
var supernova_CX = 160
var supernova_CY = 192
var supernova_CICLO = 14000
var supernova_T_FLASH = 2800

var supernova_NEB_X = [-34, 28, 44, -52, 6, -70]
var supernova_NEB_Y = [-18, -40, 26, 34, 62, 4]
var supernova_NEB_D = [90, 110, 130, 150, 170, 200]
var supernova_NEB_C = [0x7C3AED, 0xDB2777, 0x2563EB, 0x9333EA, 0xF43F5E, 0x0EA5E9]
var supernova_PALETA = [0xFFFFFF, 0xFFF7CC, 0xFDE68A, 0xFBBF24, 0xF97316,
              0xFB923C, 0xEF4444, 0xDC2626, 0xF43F5E]

var supernova_H = []
var supernova_A = []
var scene
var supernova_estrellas = []
var supernova_neb = []
var supernova_rings = []
var supernova_part = []
var supernova_pang = []
var supernova_pspd = []
var supernova_pdel = []
var supernova_psz = []
var supernova_pcol = []
var supernova_glow = []
var star, flash, fade, core, coreGlow
var beamH = [], beamV = []
var lblPausa, lblSpeed, lblFase, lblTime
var btnPausa, btnSpeed, fill, rec
var paused, speed, fase, lastSec, t, frame, last
var supernova_rnd = 0xC0FFEE11

# Mezcla lineal de colores (para gradientes y opacidad de bordes).
def mezcla(a, b, pct)
    var ar = (a >> 16) & 0xFF
    var ag = (a >> 8) & 0xFF
    var ab = a & 0xFF
    var br = (b >> 16) & 0xFF
    var bg = (b >> 8) & 0xFF
    var bb = b & 0xFF
    var r = ar + (br - ar) * pct / 100
    var g = ag + (bg - ag) * pct / 100
    var bl = ab + (bb - ab) * pct / 100
    return (r << 16) | (g << 8) | bl
end

def fondo(root, arriba, abajo)
    var i = 0
    while i < 16
        var o = uiutil.caja(root, 0, i * 30, 320, 30,
                            mezcla(arriba, abajo, i * 100 / 15))
        global.lv_clear_flag(o, 2)
        i = i + 1
    end
end

def registrar(h, accion)
    supernova_H.push(h)
    supernova_A.push(accion)
end

def txt(p, x, y, s, fuente, color, ancho)
    var o = uiutil.lbl(p, x, y, s, fuente, color)
    global.lv_clear_flag(o, 2)
    if ancho > 0
        global.lv_set_width(o, ancho)
    end
    return o
end

def caja(p, x, y, w, h, color, radio)
    var o = uiutil.caja(p, x, y, w, h, color)
    global.lv_clear_flag(o, 2)
    if radio > 0 global.lv_set_radius(o, radio, global.LV_PART_MAIN) end
    return o
end

def hueco(p, x, y, w, h)
    var o = uiutil.caja(p, x, y, w, h, 0)
    global.lv_clear_flag(o, 2)
    global.lv_set_bg_opa(o, 0, global.LV_PART_MAIN)
    return o
end

def boton(p, x, y, w, h, accion)
    var b = caja(p, x, y, w, h, 0x122036, 8)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(b, 0x28405F, global.LV_PART_MAIN)
    global.lv_add_flag(b, 2)
    registrar(b, accion)
    return b
end

def etiqueta_boton(b, s, ancho)
    var l = txt(b, 0, 0, s, global.LV_FONT_MONTSERRAT_14, 0xD9E7FF, ancho)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    return l
end

# sin(deg)*1000, aproximación de Bhaskara
def isin(deg)
    var signo = 1
    deg = deg % 360
    if deg < 0 deg = deg + 360 end
    if deg > 180
        deg = deg - 180
        signo = -1
    end
    if deg > 90 deg = 180 - deg end
    var num = 4 * deg * (180 - deg) * 1000
    var den = 40500 - deg * (180 - deg)
    return signo * (num / den)
end

def icos(deg)
    return isin(deg + 90)
end

def crear_escena(root)
    fondo(root, 0x04030A, 0x0B0716)
    scene = hueco(root, 0, 30, 320, 384)

    # campo de estrellas
    var i = 0
    while i < supernova_NEST
        supernova_rnd = (supernova_rnd * 1103515245 + 12345) % 2147483647
        var x = (supernova_rnd / 65536) % 316 + 2
        var y = (supernova_rnd / 256) % 380 + 2
        var d = i % 5 == 0 ? 2 : 1
        var o = caja(scene, x, y, d, d,
                     i % 4 == 0 ? 0xBFDBFE : 0xFFFFFF, 999)
        global.lv_set_bg_opa(o, 80 + (i * 37) % 140, global.LV_PART_MAIN)
        supernova_estrellas.push(o)
        i = i + 1
    end

    # nebulosa
    i = 0
    while i < supernova_NNEB
        var o = caja(scene, supernova_CX, supernova_CY, 2, 2,
                     supernova_NEB_C[i], 999)
        global.lv_set_bg_opa(o, 0, global.LV_PART_MAIN)
        global.lv_add_flag(o, global.LV_FLAG_HIDDEN)
        supernova_neb.push(o)
        i = i + 1
    end

    # ondas de choque (el C ajusta border_opa; aquí se imita mezclando el color)
    var rc = [0xFFFFFF, 0xFDE68A, 0x93C5FD]
    i = 0
    while i < 3
        var r = hueco(scene, 0, 0, 20, 20)
        global.lv_set_radius(r, 999, global.LV_PART_MAIN)
        global.lv_set_border_width(r, 3, global.LV_PART_MAIN)
        global.lv_set_border_color(r, rc[i], global.LV_PART_MAIN)
        global.lv_add_flag(r, global.LV_FLAG_HIDDEN)
        supernova_rings.push(r)
        i = i + 1
    end

    # escombros: color fijo según la paleta, como en el C
    i = 0
    while i < supernova_NPART
        supernova_rnd = (supernova_rnd * 1103515245 + 12345) % 2147483647
        supernova_pang.push((i * 360000 / supernova_NPART +
                             supernova_rnd % 5000) % 360000)
        supernova_pspd.push(150 + (supernova_rnd / 16) % 130)
        supernova_pdel.push((supernova_rnd / 256) % 8 * 35)
        supernova_psz.push(2 + (supernova_rnd / 4096) % 3)
        var col = supernova_PALETA[(supernova_rnd / 65536) % 9]
        supernova_pcol.push(col)
        var o = caja(scene, supernova_CX, supernova_CY,
                     supernova_psz[i], supernova_psz[i], col, 999)
        global.lv_add_flag(o, global.LV_FLAG_HIDDEN)
        supernova_part.push(o)
        i = i + 1
    end

    # estrella precursora
    supernova_glow.push(caja(scene, supernova_CX - 60, supernova_CY - 60,
                             120, 120, 0x60A5FA, 999))
    global.lv_set_bg_opa(supernova_glow[0], 18, global.LV_PART_MAIN)
    supernova_glow.push(caja(scene, supernova_CX - 45, supernova_CY - 45,
                             90, 90, 0x93C5FD, 999))
    global.lv_set_bg_opa(supernova_glow[1], 26, global.LV_PART_MAIN)
    supernova_glow.push(caja(scene, supernova_CX - 32, supernova_CY - 32,
                             64, 64, 0xDBEAFE, 999))
    global.lv_set_bg_opa(supernova_glow[2], 40, global.LV_PART_MAIN)
    star = caja(scene, supernova_CX - 16, supernova_CY - 16,
                32, 32, 0xFFFFFF, 999)

    # resto / pulsar: haces giratorios aproximados con puntos 3x3
    coreGlow = caja(scene, supernova_CX - 23, supernova_CY - 23,
                    46, 46, 0x67E8F9, 999)
    global.lv_set_bg_opa(coreGlow, 0, global.LV_PART_MAIN)
    global.lv_add_flag(coreGlow, global.LV_FLAG_HIDDEN)
    core = caja(scene, supernova_CX - 3, supernova_CY - 3,
                6, 6, 0xFFFFFF, 999)
    global.lv_add_flag(core, global.LV_FLAG_HIDDEN)
    i = 0
    while i < 16
        var a = caja(scene, supernova_CX, supernova_CY, 3, 3,
                     0xE0F2FE, 999)
        global.lv_set_bg_opa(a, 0, global.LV_PART_MAIN)
        global.lv_add_flag(a, global.LV_FLAG_HIDDEN)
        beamH.push(a)
        a = caja(scene, supernova_CX, supernova_CY, 3, 3,
                 0xE0F2FE, 999)
        global.lv_set_bg_opa(a, 0, global.LV_PART_MAIN)
        global.lv_add_flag(a, global.LV_FLAG_HIDDEN)
        beamV.push(a)
        i = i + 1
    end

    flash = caja(scene, 0, 0, 320, 384, 0xF4F8FF, 0)
    global.lv_set_bg_opa(flash, 0, global.LV_PART_MAIN)
    fade = caja(scene, 0, 0, 320, 384, 0x000000, 0)
    global.lv_set_bg_opa(fade, 0, global.LV_PART_MAIN)
end

def crear_ui(root)
    var bar = caja(root, 0, 0, 320, 30, 0x000000, 0)
    global.lv_set_bg_opa(bar, 128, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, 0x1B2A44, global.LV_PART_MAIN)
    txt(bar, 8, 7, "SUPERNOVA", global.LV_FONT_MONTSERRAT_14,
        0xEAF2FF, 0)
    lblFase = txt(bar, 104, 11, "Estrella", global.LV_FONT_UNSCII_8,
                  0x7FA3D6, 120)
    rec = caja(bar, 248, 12, 6, 6, 0xEF4444, 999)
    txt(bar, 258, 11, "REC", global.LV_FONT_UNSCII_8, 0xEF4444, 0)

    bar = caja(root, 0, 414, 320, 66, 0x05070D, 0)
    global.lv_set_bg_opa(bar, 242, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, 0x1B2A44, global.LV_PART_MAIN)

    var b = boton(root, 8, 420, 92, 30, 0)
    etiqueta_boton(b, "Repetir", 92)
    btnPausa = boton(root, 106, 420, 92, 30, 1)
    lblPausa = etiqueta_boton(btnPausa, "Pausa", 92)
    btnSpeed = boton(root, 204, 420, 74, 30, 2)
    lblSpeed = etiqueta_boton(btnSpeed, "1x", 74)

    var pb = caja(root, 10, 458, 250, 4, 0x1F2937, 2)
    fill = caja(root, 10, 458, 3, 4, 0xF59E0B, 2)
    lblTime = txt(root, 278, 451, "0:00",
                  global.LV_FONT_UNSCII_8, 0x8FA3C8, 0)
end

def pinta()
    var i
    # titileo de estrellas
    if frame % 12 == 0
        i = 0
        while i < 8
            var idx = ((frame / 12) * 5 + i * 7) % supernova_NEST
            var opa = 60 + ((frame / 12 + i * 11) % 8) * 24
            global.lv_set_bg_opa(supernova_estrellas[idx], opa,
                                 global.LV_PART_MAIN)
            i = i + 1
        end
    end

    # estrella precursora: pulso y colapso
    if t < supernova_T_FLASH
        var pul = isin((t / 6) % 360)
        var dc, d0, d1, d2
        if t < 2000
            dc = 30 + pul * 4 / 1000
            d0 = 120
            d1 = 90
            d2 = 64
            global.lv_set_bg_opa(supernova_glow[0], 18, global.LV_PART_MAIN)
            global.lv_set_bg_opa(supernova_glow[1], 26, global.LV_PART_MAIN)
            global.lv_set_bg_opa(supernova_glow[2], 40, global.LV_PART_MAIN)
        else
            var k = (t - 2000) * 100 / 800
            dc = 34 - 29 * k / 100
            d0 = 120 - 72 * k / 100
            d1 = 90 - 58 * k / 100
            d2 = 64 - 42 * k / 100
            global.lv_set_bg_opa(supernova_glow[0], 18 + 47 * k / 100,
                                 global.LV_PART_MAIN)
            global.lv_set_bg_opa(supernova_glow[1], 26 + 54 * k / 100,
                                 global.LV_PART_MAIN)
            global.lv_set_bg_opa(supernova_glow[2], 40 + 50 * k / 100,
                                 global.LV_PART_MAIN)
        end
        global.lv_set_size(supernova_glow[0], d0, d0)
        global.lv_set_pos(supernova_glow[0],
                          supernova_CX - d0 / 2, supernova_CY - d0 / 2)
        global.lv_set_size(supernova_glow[1], d1, d1)
        global.lv_set_pos(supernova_glow[1],
                          supernova_CX - d1 / 2, supernova_CY - d1 / 2)
        global.lv_set_size(supernova_glow[2], d2, d2)
        global.lv_set_pos(supernova_glow[2],
                          supernova_CX - d2 / 2, supernova_CY - d2 / 2)
        global.lv_set_size(star, dc, dc)
        global.lv_set_pos(star, supernova_CX - dc / 2,
                          supernova_CY - dc / 2)
        i = 0
        while i < 3
            global.lv_clear_flag(supernova_glow[i], global.LV_FLAG_HIDDEN)
            i = i + 1
        end
        global.lv_clear_flag(star, global.LV_FLAG_HIDDEN)
    else
        i = 0
        while i < 3
            global.lv_add_flag(supernova_glow[i], global.LV_FLAG_HIDDEN)
            i = i + 1
        end
        global.lv_add_flag(star, global.LV_FLAG_HIDDEN)
    end

    # flash blanco
    var opa = 0
    if t >= supernova_T_FLASH && t < supernova_T_FLASH + 1000
        var e = t - supernova_T_FLASH
        opa = e < 120 ? e * 255 / 120 : 255 - (e - 120) * 255 / 880
    end
    global.lv_set_bg_opa(flash, opa, global.LV_PART_MAIN)

    # ondas de choque
    var rc = [0xFFFFFF, 0xFDE68A, 0x93C5FD]
    i = 0
    while i < 3
        var ini = supernova_T_FLASH + 120 + i * 230
        if t >= ini && t < ini + 1500
            var e = t - ini
            var d = 12 + e * 380 / 1500
            global.lv_set_size(supernova_rings[i], d, d)
            global.lv_set_pos(supernova_rings[i],
                              supernova_CX - d / 2, supernova_CY - d / 2)
            global.lv_set_border_color(supernova_rings[i],
                mezcla(rc[i], 0x04030A, (255 - 220 * (1500 - e) / 1500) * 100 / 255),
                global.LV_PART_MAIN)
            global.lv_clear_flag(supernova_rings[i], global.LV_FLAG_HIDDEN)
        else
            global.lv_add_flag(supernova_rings[i], global.LV_FLAG_HIDDEN)
        end
        i = i + 1
    end

    # escombros
    i = 0
    while i < supernova_NPART
        var ini = supernova_T_FLASH + 80 + supernova_pdel[i]
        var de = t - ini
        if de < 0 || t > 11500
            global.lv_add_flag(supernova_part[i], global.LV_FLAG_HIDDEN)
        else
            var r = supernova_pspd[i] * de / (de + 420)
            var deg = supernova_pang[i] / 1000
            var x = supernova_CX + r * icos(deg) / 1000
            var y = supernova_CY + r * isin(deg) / 1000
            var o = 255 - de * 255 / 8500
            if o < 0 o = 0 end
            global.lv_set_pos(supernova_part[i],
                              x - supernova_psz[i] / 2,
                              y - supernova_psz[i] / 2)
            global.lv_set_bg_opa(supernova_part[i], o, global.LV_PART_MAIN)
            global.lv_clear_flag(supernova_part[i], global.LV_FLAG_HIDDEN)
        end
        i = i + 1
    end

    # nebulosa (cada 3 fotogramas)
    if frame % 3 == 0
        i = 0
        while i < supernova_NNEB
            var e = t - (3100 + i * 160)
            if e < 0
                global.lv_add_flag(supernova_neb[i], global.LV_FLAG_HIDDEN)
            else
                var grow = 900
                var d = supernova_NEB_D[i] * (e < grow ? e : grow) / grow
                var drift = e / 200
                var x = supernova_CX + supernova_NEB_X[i] +
                        supernova_NEB_X[i] * drift / 140
                var y = supernova_CY + supernova_NEB_Y[i] +
                        supernova_NEB_Y[i] * drift / 140
                var o = e < grow ? 70 * e / grow : 70
                if t > 12000
                    o = 70 * (supernova_CICLO - t) / 2000
                end
                if o < 0 o = 0 end
                if d < 4 d = 4 end
                global.lv_set_size(supernova_neb[i], d, d)
                global.lv_set_pos(supernova_neb[i], x - d / 2, y - d / 2)
                global.lv_set_bg_opa(supernova_neb[i], o, global.LV_PART_MAIN)
                global.lv_clear_flag(supernova_neb[i], global.LV_FLAG_HIDDEN)
            end
            i = i + 1
        end
    end

    # pulsar: estrella de neutrones y haces giratorios
    if t > 4800
        var pul = isin((t / 4) % 360)
        var gd = 46 + pul * 8 / 1000
        var gopa = 24 + (pul + 1000) * 18 / 2000
        var bopa = 70 + (pul + 1000) * 50 / 2000
        if t > 13000
            var k = (supernova_CICLO - t) * 100 / 1000
            gopa = gopa * k / 100
            bopa = bopa * k / 100
        end
        global.lv_set_size(coreGlow, gd, gd)
        global.lv_set_pos(coreGlow, supernova_CX - gd / 2,
                          supernova_CY - gd / 2)
        global.lv_set_bg_opa(coreGlow, gopa, global.LV_PART_MAIN)
        global.lv_clear_flag(coreGlow, global.LV_FLAG_HIDDEN)
        global.lv_clear_flag(core, global.LV_FLAG_HIDDEN)

        var ang = (t / 3) % 360
        var ca = icos(ang)
        var sa = isin(ang)
        i = 0
        while i < 16
            var dd = -45 + i * 6
            var x = supernova_CX + dd * ca / 1000
            var y = supernova_CY + dd * sa / 1000
            global.lv_set_pos(beamH[i], x - 1, y - 1)
            global.lv_set_bg_opa(beamH[i], bopa, global.LV_PART_MAIN)
            global.lv_clear_flag(beamH[i], global.LV_FLAG_HIDDEN)
            x = supernova_CX - dd * sa / 1000
            y = supernova_CY + dd * ca / 1000
            global.lv_set_pos(beamV[i], x - 1, y - 1)
            global.lv_set_bg_opa(beamV[i], bopa, global.LV_PART_MAIN)
            global.lv_clear_flag(beamV[i], global.LV_FLAG_HIDDEN)
            i = i + 1
        end
    else
        global.lv_add_flag(coreGlow, global.LV_FLAG_HIDDEN)
        global.lv_add_flag(core, global.LV_FLAG_HIDDEN)
        i = 0
        while i < 16
            global.lv_add_flag(beamH[i], global.LV_FLAG_HIDDEN)
            global.lv_add_flag(beamV[i], global.LV_FLAG_HIDDEN)
            i = i + 1
        end
    end

    # fundido de entrada y salida del bucle
    opa = 0
    if t < 350
        opa = 255 - t * 255 / 350
    elif t > supernova_CICLO - 500
        opa = (t - (supernova_CICLO - 500)) * 255 / 500
    end
    global.lv_set_bg_opa(fade, opa, global.LV_PART_MAIN)

    # fase, progreso y timecode
    var f = t < 2000 ? 0 : t < supernova_T_FLASH ? 1 : t < 6500 ? 2 : 3
    if f != fase
        var fases = ["Estrella", "Colapso", "Explosion", "Resto"]
        fase = f
        global.lv_label_set_text(lblFase, fases[f])
    end
    var w = t * 250 / supernova_CICLO
    if w < 3 w = 3 end
    global.lv_set_width(fill, w)
    var sec = t / 1000
    if sec != lastSec
        lastSec = sec
        var tc = sec < 10 ? "0:0" + global.berry_itoa(sec) :
                            "0:" + global.berry_itoa(sec)
        global.lv_label_set_text(lblTime, tc)
        global.lv_set_pos(lblTime, 310 - size(tc) * 8, 451)
    end
end

supernova.setup = def (root)
    supernova_H = []
    supernova_A = []
    supernova_estrellas = []
    supernova_neb = []
    supernova_rings = []
    supernova_part = []
    supernova_pang = []
    supernova_pspd = []
    supernova_pdel = []
    supernova_psz = []
    supernova_pcol = []
    supernova_glow = []
    beamH = []
    beamV = []
    paused = 0
    speed = 1
    fase = -1
    lastSec = -1
    t = 0
    frame = 0
    supernova_rnd = 0xC0FFEE11
    crear_escena(root)
    crear_ui(root)
    last = global.berry_millis()
    pinta()
end

supernova.tick = def (h)
    if h != 0
        var i = 0
        var accion = -1
        while i < size(supernova_H)
            if h == supernova_H[i]
                accion = supernova_A[i]
                break
            end
            i = i + 1
        end
        if accion == 0
            t = 0
            paused = 0
            global.lv_label_set_text(lblPausa, "Pausa")
            global.lv_set_bg_color(btnPausa, 0x122036, global.LV_PART_MAIN)
            pinta()
        elif accion == 1
            paused = paused == 0 ? 1 : 0
            global.lv_label_set_text(lblPausa, paused == 1 ? "Seguir" : "Pausa")
            global.lv_set_bg_color(btnPausa,
                paused == 1 ? 0x1D4ED8 : 0x122036, global.LV_PART_MAIN)
        elif accion == 2
            speed = speed == 1 ? 2 : 1
            global.lv_label_set_text(lblSpeed, speed == 2 ? "2x" : "1x")
            global.lv_set_bg_color(btnSpeed,
                speed == 2 ? 0x1D4ED8 : 0x122036, global.LV_PART_MAIN)
            global.lv_set_border_color(btnSpeed,
                speed == 2 ? 0x60A5FA : 0x28405F, global.LV_PART_MAIN)
        end
        return
    end
    var ahora = global.berry_millis()
    if ahora - last < 50 return end
    last = ahora
    frame = frame + 1
    if frame % 8 == 0
        global.lv_set_bg_opa(rec, frame / 8 % 2 == 0 ? 255 : 60,
                             global.LV_PART_MAIN)
    end
    if paused == 1 return end
    t = t + 50 * speed
    if t >= supernova_CICLO t = t % supernova_CICLO end
    pinta()
end

supernova.destroy = def ()
    supernova_H = []
    supernova_A = []
    supernova_estrellas = []
    supernova_neb = []
    supernova_rings = []
    supernova_part = []
    supernova_pang = []
    supernova_pspd = []
    supernova_pdel = []
    supernova_psz = []
    supernova_pcol = []
    supernova_glow = []
    beamH = []
    beamV = []
    paused = 0
    speed = 1
    fase = -1
    lastSec = -1
    t = 0
    frame = 0
    last = 0
end

return supernova
