# SistemaSolar.be — réplica de ui/app_sistema-solar.c.
# Escena del sol, 8 planetas con órbitas, luna, cinturón de asteroides,
# estrellas que titilan, ficha al tocar un planeta y controles
# Pausa / 1x / 10x / 60x / Reiniciar.
import global
import uiutil

sistemasolar = module("SistemaSolar")

var sistemasolar_NPLANETAS = 8
var sistemasolar_NESTRELLAS = 40
var sistemasolar_NASTEROIDES = 26
var sistemasolar_CX = 160
var sistemasolar_CY = 235
var sistemasolar_EARTH_STEP = 450

var sistemasolar_FICHAS = [
    ["Mercurio", "57.9 M km",  "4,879 km",   "88 dias",    "0 lunas"],
    ["Venus",    "108.2 M km", "12,104 km",  "225 dias",   "0 lunas"],
    ["Tierra",   "149.6 M km", "12,742 km",  "365 dias",   "1 luna"],
    ["Marte",    "227.9 M km", "6,779 km",   "687 dias",   "2 lunas"],
    ["Jupiter",  "778.5 M km", "139,820 km", "11.9 anos",  "95 lunas"],
    ["Saturno",  "1,434 M km", "116,460 km", "29.4 anos",  "146 lunas"],
    ["Urano",    "2,871 M km", "50,724 km",  "84 anos",    "28 lunas"],
    ["Neptuno",  "4,495 M km", "49,244 km",  "164.8 anos", "16 lunas"]
]
var sistemasolar_ORBITA = [36, 52, 70, 88, 108, 127, 142, 156]
var sistemasolar_RADIO = [3, 4, 5, 4, 10, 9, 7, 7]
var sistemasolar_PERIODO = [88, 225, 365, 687, 4333, 10759, 30687, 60190]
var sistemasolar_COLOR = [0x9CA3AF, 0xE6C27A, 0x3B82F6, 0xC1440E,
              0xD8B48A, 0xE3C08A, 0x67E8F9, 0x2563EB]

var sistemasolar_H = []
var sistemasolar_A = []
var sistemasolar_angle = []
var sistemasolar_step = []
var sistemasolar_px = []
var sistemasolar_py = []
var sistemasolar_hit = []
var sistemasolar_cajaP = []
var sistemasolar_orbits = []
var sistemasolar_estrellas = []
var sistemasolar_asteroides = []
var sistemasolar_sol = []
var luna, lunaAngle
var selRing, sel
var info, infoTitle, infoBody
var btnPausa, lblPausa, btnSp = []
var speed, paused, phase, last
var sistemasolar_rnd = 0x12345678
var ultimaEtiqueta

# Mezcla lineal de dos colores RGB (para imitar elgradiente vertical de LVGL).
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
    sistemasolar_H.push(h)
    sistemasolar_A.push(accion)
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

def hueco(p, x, y, w, h, radio)
    var o = uiutil.caja(p, x, y, w, h, 0)
    global.lv_clear_flag(o, 2)
    global.lv_set_bg_opa(o, 0, global.LV_PART_MAIN)
    if radio > 0 global.lv_set_radius(o, radio, global.LV_PART_MAIN) end
    return o
end

def boton(p, x, y, w, h, s, bg, bd, accion)
    var b = caja(p, x, y, w, h, bg, 8)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(b, bd, global.LV_PART_MAIN)
    var l = txt(b, 0, 0, s, global.LV_FONT_MONTSERRAT_14, 0xD9E7FF, w)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    global.lv_add_flag(b, 2)
    registrar(b, accion)
    ultimaEtiqueta = l
    return b
end

# sin(deg)*1000 (Bhaskara) y coseno.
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

def decorar(i, disco)
    var d = sistemasolar_RADIO[i]
    var a
    if i == 0
        a = caja(disco, 1, 1, 2, 2, 0x6B7280, 999)
        global.lv_set_bg_opa(a, 153, global.LV_PART_MAIN)
    elif i == 1
        a = caja(disco, 0, 1, 5, 5, 0xF5E4B8, 999)
        global.lv_set_bg_opa(a, 102, global.LV_PART_MAIN)
    elif i == 2
        a = caja(disco, 1, 1, 4, 4, 0x22C55E, 999)
        global.lv_set_bg_opa(a, 204, global.LV_PART_MAIN)
        a = caja(disco, 5, 4, 3, 3, 0x16A34A, 999)
        global.lv_set_bg_opa(a, 204, global.LV_PART_MAIN)
    elif i == 3
        a = caja(disco, 1, 4, 4, 4, 0x7C2D12, 999)
        global.lv_set_bg_opa(a, 127, global.LV_PART_MAIN)
    elif i == 4
        var by = [3, 6, 10, 14]
        var bh = [2, 3, 2, 2]
        var bc = [0xB98C5E, 0xE8CBA6, 0xA97B52, 0xF0DDBF]
        var k = 0
        while k < 4
            a = caja(disco, -2, by[k], d + 4, bh[k], bc[k], 0)
            global.lv_set_bg_opa(a, 153, global.LV_PART_MAIN)
            k = k + 1
        end
    elif i == 6
        a = caja(disco, -2, 2, d + 4, 2, 0xBDF3FA, 0)
        global.lv_set_bg_opa(a, 102, global.LV_PART_MAIN)
    elif i == 7
        a = caja(disco, 2, 2, 3, 3, 0x1E3A8A, 999)
        global.lv_set_bg_opa(a, 153, global.LV_PART_MAIN)
    end
end

def coloca_planeta(i)
    var deg = (sistemasolar_angle[i] / 1000) % 360
    var x = sistemasolar_CX + sistemasolar_ORBITA[i] * icos(deg) / 1000
    var y = sistemasolar_CY + sistemasolar_ORBITA[i] * isin(deg) / 1000
    sistemasolar_px[i] = x
    sistemasolar_py[i] = y
    global.lv_set_pos(sistemasolar_cajaP[i],
                      x - sistemasolar_hit[i] / 2,
                      y - sistemasolar_hit[i] / 2)
end

def coloca_luna()
    var deg = (lunaAngle / 1000) % 360
    var ex = sistemasolar_px[2]
    var ey = sistemasolar_py[2]
    var x = ex + 10 * icos(deg) / 1000
    var y = ey + 10 * isin(deg) / 1000
    global.lv_set_pos(luna, x - 1, y - 1)
end

def resaltar(idx)
    var i = 0
    while i < sistemasolar_NPLANETAS
        var activa = i == idx ? 1 : 0
        global.lv_set_border_color(sistemasolar_orbits[i],
            activa == 1 ? 0x60A5FA : 0x1E3352, global.LV_PART_MAIN)
        global.lv_set_border_width(sistemasolar_orbits[i],
            activa == 1 ? 2 : 1, global.LV_PART_MAIN)
        i = i + 1
    end
end

def deseleccionar()
    sel = -1
    global.lv_add_flag(info, global.LV_FLAG_HIDDEN)
    global.lv_add_flag(selRing, global.LV_FLAG_HIDDEN)
    resaltar(-1)
end

def seleccionar(i)
    if i < 0 || i >= sistemasolar_NPLANETAS return end
    var f = sistemasolar_FICHAS[i]
    sel = i
    global.lv_label_set_text(infoTitle, f[0])
    global.lv_label_set_text(infoBody, "Distancia: " + f[1] + "\nDiametro: " +
        f[2] + "\nPeriodo: " + f[3] + "\nLunas: " + f[4])
    global.lv_clear_flag(info, global.LV_FLAG_HIDDEN)
    var d = sistemasolar_hit[i] + 8
    global.lv_set_size(selRing, d, d)
    global.lv_set_pos(selRing, sistemasolar_px[i] - d / 2,
                      sistemasolar_py[i] - d / 2)
    global.lv_clear_flag(selRing, global.LV_FLAG_HIDDEN)
    resaltar(i)
end

def animar()
    phase = phase + 1
    if paused == 0
        var i = 0
        while i < sistemasolar_NPLANETAS
            sistemasolar_angle[i] = (sistemasolar_angle[i] +
                                     sistemasolar_step[i] * speed) % 360000
            coloca_planeta(i)
            i = i + 1
        end
        lunaAngle = (lunaAngle + 6083 * speed) % 360000
        coloca_luna()
    end
    if sel >= 0
        var d = sistemasolar_hit[sel] + 8
        global.lv_set_pos(selRing, sistemasolar_px[sel] - d / 2,
                          sistemasolar_py[sel] - d / 2)
    end
    # corona del sol
    var p = (phase * 4) % 120
    if p > 60 p = 120 - p end
    global.lv_set_bg_opa(sistemasolar_sol[0], 20 + p / 3, global.LV_PART_MAIN)
    global.lv_set_bg_opa(sistemasolar_sol[1], 30 + p / 2, global.LV_PART_MAIN)
    global.lv_set_bg_opa(sistemasolar_sol[2], 70 + p / 2, global.LV_PART_MAIN)
    # titileo de estrellas (cada 12 fotogramas)
    if phase % 12 == 0
        var i = 0
        while i < 8
            var idx = ((phase / 12) * 5 + i * 7) % sistemasolar_NESTRELLAS
            var opa = 70 + ((phase / 12 + i * 11) % 7) * 25
            global.lv_set_bg_opa(sistemasolar_estrellas[idx], opa,
                                 global.LV_PART_MAIN)
            i = i + 1
        end
    end
end

sistemasolar.setup = def (root)
    sistemasolar_H = []
    sistemasolar_A = []
    sistemasolar_angle = []
    sistemasolar_step = []
    sistemasolar_px = []
    sistemasolar_py = []
    sistemasolar_hit = []
    sistemasolar_cajaP = []
    sistemasolar_orbits = []
    sistemasolar_estrellas = []
    sistemasolar_asteroides = []
    sistemasolar_sol = []
    btnSp = []

    fondo(root, 0x060A14, 0x0C1730)

    # capa táctil de fondo: deselecciona al tocar el espacio
    var touch = caja(root, 0, 0, 320, 480, 0x000000, 0)
    global.lv_set_bg_opa(touch, 0, global.LV_PART_MAIN)
    global.lv_add_flag(touch, 2)
    registrar(touch, 8)

    # estrellas
    var i = 0
    while i < sistemasolar_NESTRELLAS
        sistemasolar_rnd = (sistemasolar_rnd * 1103515245 + 12345) % 2147483647
        var x = (sistemasolar_rnd / 65536) % 316 + 2
        var y = (sistemasolar_rnd / 256) % 440 + 38
        var d = i % 5 == 0 ? 2 : 1
        var o = caja(root, x, y, d, d,
                     i % 4 == 0 ? 0xBFDBFE : 0xFFFFFF, 999)
        global.lv_set_bg_opa(o, 90 + (i * 37) % 130, global.LV_PART_MAIN)
        sistemasolar_estrellas.push(o)
        i = i + 1
    end
    # cinturón de asteroides
    i = 0
    while i < sistemasolar_NASTEROIDES
        var a = (i * 360) / sistemasolar_NASTEROIDES + (i * 13) % 9
        var r = 99 + (i * 7) % 7
        var x = sistemasolar_CX + r * icos(a) / 1000
        var y = sistemasolar_CY + r * isin(a) / 1000
        var d = i % 3 == 0 ? 2 : 1
        sistemasolar_asteroides.push(caja(root, x, y, d, d,
            (i & 1) == 1 ? 0x8A7A63 : 0x6B5E4C, 999))
        i = i + 1
    end

    # órbitas
    i = 0
    while i < sistemasolar_NPLANETAS
        var r = sistemasolar_ORBITA[i]
        var o = hueco(root, sistemasolar_CX - r, sistemasolar_CY - r,
                      2 * r, 2 * r, 999)
        global.lv_set_border_width(o, 1, global.LV_PART_MAIN)
        global.lv_set_border_color(o, 0x1E3352, global.LV_PART_MAIN)
        sistemasolar_orbits.push(o)
        i = i + 1
    end

    # planetas
    i = 0
    while i < sistemasolar_NPLANETAS
        var d = sistemasolar_RADIO[i]
        var hit = d < 24 ? 24 : d + 6
        var off = (hit - d) / 2
        var box = hueco(root, 0, 0, hit, hit, 0)
        global.lv_add_flag(box, 2)
        global.lv_add_flag(box, 524288)   # OVERFLOW_VISIBLE: anillos de Saturno
        registrar(box, i)
        sistemasolar_cajaP.push(box)
        if i == 5
            var rw = d * 2 + 14
            var r1 = caja(box, (hit - rw) / 2, hit / 2 - 2, rw, 5,
                          0xCBB68A, 999)
            global.lv_set_bg_opa(r1, 178, global.LV_PART_MAIN)
            var rw2 = d * 2 + 20
            var r2 = caja(box, (hit - rw2) / 2, hit / 2 - 1, rw2, 3,
                          0xB8A37A, 999)
            global.lv_set_bg_opa(r2, 127, global.LV_PART_MAIN)
        end
        var disco = caja(box, off, off, d, d, sistemasolar_COLOR[i], 999)
        decorar(i, disco)
        sistemasolar_angle.push((i * 45000) % 360000)
        var st = sistemasolar_EARTH_STEP * 365 / sistemasolar_PERIODO[i]
        if st < 1 st = 1 end
        sistemasolar_step.push(st)
        sistemasolar_px.push(sistemasolar_CX)
        sistemasolar_py.push(sistemasolar_CY)
        sistemasolar_hit.push(hit)
        i = i + 1
    end

    # sol y luna
    sistemasolar_sol.push(caja(root, sistemasolar_CX - 34,
        sistemasolar_CY - 34, 68, 68, 0xF59E0B, 999))
    global.lv_set_bg_opa(sistemasolar_sol[0], 51, global.LV_PART_MAIN)
    sistemasolar_sol.push(caja(root, sistemasolar_CX - 26,
        sistemasolar_CY - 26, 52, 52, 0xFBBF24, 999))
    global.lv_set_bg_opa(sistemasolar_sol[1], 76, global.LV_PART_MAIN)
    sistemasolar_sol.push(caja(root, sistemasolar_CX - 19,
        sistemasolar_CY - 19, 38, 38, 0xFDE68A, 999))
    global.lv_set_bg_opa(sistemasolar_sol[2], 153, global.LV_PART_MAIN)
    sistemasolar_sol.push(caja(root, sistemasolar_CX - 15,
        sistemasolar_CY - 15, 30, 30, 0xFDE68A, 999))
    luna = caja(root, 0, 0, 2, 2, 0xD1D5DB, 999)
    lunaAngle = 0
    i = 0
    while i < sistemasolar_NPLANETAS
        coloca_planeta(i)
        i = i + 1
    end
    coloca_luna()

    selRing = hueco(root, 0, 0, 32, 32, 999)
    global.lv_set_border_width(selRing, 2, global.LV_PART_MAIN)
    global.lv_set_border_color(selRing, 0x93C5FD, global.LV_PART_MAIN)
    global.lv_add_flag(selRing, global.LV_FLAG_HIDDEN)

    # ficha del planeta
    info = caja(root, 10, 312, 300, 78, 0x0B1830, 10)
    global.lv_set_bg_opa(info, 230, global.LV_PART_MAIN)
    global.lv_set_border_width(info, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(info, 0x2C4A75, global.LV_PART_MAIN)
    global.lv_add_flag(info, 2)
    registrar(info, 8)
    infoTitle = txt(info, 10, 6, "Tierra", global.LV_FONT_MONTSERRAT_14,
                    0xEAF2FF, 280)
    infoBody = txt(info, 10, 24, "", global.LV_FONT_UNSCII_8, 0xAEC6E8, 280)
    global.lv_label_set_long_mode(infoBody, global.LV_LABEL_LONG_WRAP)
    global.lv_add_flag(info, global.LV_FLAG_HIDDEN)

    # controles
    var cbar = caja(root, 0, 400, 320, 80, 0x060B16, 0)
    global.lv_set_bg_opa(cbar, 230, global.LV_PART_MAIN)
    global.lv_set_border_width(cbar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(cbar, 0x1B2A44, global.LV_PART_MAIN)
    btnPausa = boton(root, 8, 408, 64, 32, "Pausa", 0x122036, 0x28405F, 9)
    lblPausa = ultimaEtiqueta
    var spTxt = ["1x", "10x", "60x"]
    i = 0
    while i < 3
        btnSp.push(boton(root, 78 + i * 46, 408, 42, 32, spTxt[i],
            i == 0 ? 0x1D4ED8 : 0x122036,
            i == 0 ? 0x60A5FA : 0x28405F, 10 + i))
        i = i + 1
    end
    boton(root, 220, 408, 92, 32, "Reiniciar", 0x122036, 0x28405F, 13)
    txt(root, 70, 450, "Toca un planeta para ver sus datos",
        global.LV_FONT_UNSCII_8, 0x66748F, 0)

    # cabecera
    var bar = caja(root, 0, 0, 320, 34, 0x000000, 0)
    global.lv_set_bg_opa(bar, 51, global.LV_PART_MAIN)
    txt(bar, 10, 9, "Sistema Solar", global.LV_FONT_MONTSERRAT_14, 0xEAF2FF, 0)
    txt(bar, 160, 12, "8 planetas - escala visual",
        global.LV_FONT_UNSCII_8, 0xD9E7FF, 150)

    sel = -1
    speed = 1
    paused = 0
    phase = 0
    last = global.berry_millis()
end

sistemasolar.tick = def (h)
    if h != 0
        var i = 0
        var accion = -1
        while i < size(sistemasolar_H)
            if h == sistemasolar_H[i]
                accion = sistemasolar_A[i]
                break
            end
            i = i + 1
        end
        if accion < 0 return end
        if accion <= 7
            seleccionar(accion)
        elif accion == 8
            deseleccionar()
        elif accion == 9
            paused = paused == 0 ? 1 : 0
            global.lv_label_set_text(lblPausa, paused == 1 ? "Seguir" : "Pausa")
            global.lv_set_bg_color(btnPausa,
                paused == 1 ? 0x1D4ED8 : 0x122036, global.LV_PART_MAIN)
        elif accion >= 10 && accion <= 12
            var sp = [1, 10, 60]
            speed = sp[accion - 10]
            i = 0
            while i < 3
                var act = i == accion - 10 ? 1 : 0
                global.lv_set_bg_color(btnSp[i],
                    act == 1 ? 0x1D4ED8 : 0x122036, global.LV_PART_MAIN)
                global.lv_set_border_color(btnSp[i],
                    act == 1 ? 0x60A5FA : 0x28405F, global.LV_PART_MAIN)
                i = i + 1
            end
        elif accion == 13
            i = 0
            while i < sistemasolar_NPLANETAS
                sistemasolar_angle[i] = (i * 45000) % 360000
                coloca_planeta(i)
                i = i + 1
            end
            lunaAngle = 0
            coloca_luna()
            paused = 0
            global.lv_label_set_text(lblPausa, "Pausa")
            global.lv_set_bg_color(btnPausa, 0x122036, global.LV_PART_MAIN)
        end
        return
    end
    var ahora = global.berry_millis()
    if ahora - last < 50 return end
    last = ahora
    animar()
end

sistemasolar.destroy = def ()
    sistemasolar_H = []
    sistemasolar_A = []
    sistemasolar_angle = []
    sistemasolar_step = []
    sistemasolar_px = []
    sistemasolar_py = []
    sistemasolar_hit = []
    sistemasolar_cajaP = []
    sistemasolar_orbits = []
    sistemasolar_estrellas = []
    sistemasolar_asteroides = []
    sistemasolar_sol = []
    btnSp = []
    sel = -1
    speed = 1
    paused = 0
    phase = 0
    last = 0
end

return sistemasolar
