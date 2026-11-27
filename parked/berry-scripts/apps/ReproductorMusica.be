# ReproductorMusica.be — réplica de ui/app_reproductor-musica.c (320x480).
# Carátula, progreso, cinco controles y lista de cinco canciones. Como el C,
# el estado es estático: se reinicia al abrir y el progreso solo cambia a
# toque de botón (no hay timer en la vista C).
import global
import uiutil

rp_musica = module("ReproductorMusica")

var rp_C_TOP      = 0x1a1033
var rp_C_BOT      = 0x0b1220
var rp_C_MID      = 0x121b2f
var rp_C_LINE     = 0x2a3344
var rp_C_TEXTO    = 0xeaf2ff
var rp_C_MUTED    = 0x9fb3d1
var rp_C_VERDE    = 0x6ee7b7
var rp_C_VERDE_B  = 0x1d3b33
var rp_C_MORADO   = 0x8b5cf6
var rp_C_PINK     = 0xec4899
var rp_C_ACT_BG   = 0x2c1e48
var rp_C_ACT_BD   = 0x59418c
var rp_C_FILA_BG  = 0x1a2434
var rp_C_FILA_BD  = 0x283347
var rp_C_LILA     = 0xa78bfa
var rp_C_BOTON    = 0x222e40
var rp_C_BOTON_ON = 0x4c1d95

var rp_CANCION = ["Lofi Focus Mix", "Midnight Drive", "Soft Piano",
                  "Ocean Breeze", "Energy Boost"]
var rp_AUTOR = ["Chill Beats", "Neon Waves", "Relax Studio",
                "Ambient Lab", "Run Track"]
var rp_DUR = [182, 250, 178, 224, 201]
var rp_INICIAL = ["M", "G", "P", "O", "E"]
var rp_T1 = [0x334155, 0x334155, 0x475569, 0x1e3a5f, 0x78350f]
var rp_T2 = [0x475569, 0x475569, 0x64748b, 0x0e7490, 0xb45309]

var rp_actual = 0
var rp_pos = 83
var rp_sonando = 1
var rp_aleatorio = 0
var rp_repetir = 0

var rp_H = []
var rp_A = []
var rp_titulo = 0
var rp_artista = 0
var rp_tiempo = 0
var rp_relleno = 0
var rp_rellenoHalf = 0
var rp_playLbl = 0
var rp_shuffleBtn = 0
var rp_repeatBtn = 0
var rp_filas = []

def rp_reg(o, acc)
    if o > 0
        rp_H.push(o)
        rp_A.push(acc)
    end
end

def rp_accion(h)
    var i = 0
    while i < size(rp_H)
        if h == rp_H[i] return rp_A[i] end
        i = i + 1
    end
    return ""
end

def rp_centro(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    return l
end

def rp_derecho(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_RIGHT_MID)
    return l
end

def rp_dos(n)
    if n < 10 return "0" + global.berry_itoa(n) end
    return global.berry_itoa(n)
end

# degradado horizontal: base con c2 y mitad izquierda con c1
def rp_degradado(p, x, y, w, h, c1, c2)
    var base = uiutil.caja(p, x, y, w, h, c2)
    var mitad = uiutil.caja(p, x, y, w / 2, h, c1)
    return [base, mitad]
end

def rp_pintar_progreso()
    var ancho = 288 * rp_pos / rp_DUR[rp_actual]
    global.lv_label_set_text(rp_tiempo, rp_dos(rp_pos / 60) + ":" + rp_dos(rp_pos % 60))
    global.lv_set_width(rp_relleno, ancho)
    global.lv_set_width(rp_rellenoHalf, ancho / 2)
end

def rp_seleccionar(n)
    if n < 0 n = 4 end
    if n > 4 n = 0 end
    rp_actual = n
    rp_pos = 83
    rp_sonando = 1
    global.lv_label_set_text(rp_titulo, rp_CANCION[n])
    global.lv_label_set_text(rp_artista, rp_AUTOR[n])
    global.lv_label_set_text(rp_playLbl, "||")
    var i = 0
    while i < 5
        if i == n
            global.lv_set_bg_color(rp_filas[i], rp_C_ACT_BG, global.LV_PART_MAIN)
            global.lv_set_border_color(rp_filas[i], rp_C_ACT_BD, global.LV_PART_MAIN)
        else
            global.lv_set_bg_color(rp_filas[i], rp_C_FILA_BG, global.LV_PART_MAIN)
            global.lv_set_border_color(rp_filas[i], rp_C_FILA_BD, global.LV_PART_MAIN)
        end
        i = i + 1
    end
    rp_pintar_progreso()
end

def rp_circulo(p, x, y, size, bg, texto, acc, grande)
    var b = global.lv_btn_create(p)
    uiutil.limpio(b)
    global.lv_set_pos(b, x, y)
    global.lv_set_size(b, size, size)
    global.lv_set_radius(b, 999, global.LV_PART_MAIN)
    global.lv_set_bg_color(b, bg, global.LV_PART_MAIN)
    if grande == 1
        # bg indigo con gradiente horizontal a morado: mitad derecha morada
        var mg = uiutil.caja(b, size / 2, 0, size / 2, size, rp_C_MORADO)
        global.lv_set_radius(mg, 999, global.LV_PART_MAIN)
    end
    var l = rp_centro(b, 0, 0, size, texto,
                      global.LV_FONT_MONTSERRAT_14, rp_C_TEXTO)
    rp_reg(b, acc)
    return [b, l]
end

rp_musica.setup = def (root)
    rp_H = []
    rp_A = []
    rp_filas = []
    rp_actual = 0
    rp_pos = 83
    rp_sonando = 1
    rp_aleatorio = 0
    rp_repetir = 0

    uiutil.caja(root, 0, 0, 320, 480, rp_C_TOP)
    uiutil.caja(root, 0, 240, 320, 240, rp_C_BOT)

    # .bar
    var bar = uiutil.caja(root, 0, 0, 320, 34, rp_C_MID)
    global.lv_set_bg_opa(bar, 178, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, rp_C_LINE, global.LV_PART_MAIN)
    uiutil.lbl(bar, 10, 9, "Musica", global.LV_FONT_MONTSERRAT_14, rp_C_TEXTO)
    uiutil.lbl(bar, 176, 11, "Biblioteca - 128 canciones",
               global.LV_FONT_UNSCII_8, rp_C_MUTED)

    # .now: carátula con la nota en blanco
    var cover = uiutil.caja(root, 14, 46, 84, 84, rp_C_MORADO)
    global.lv_set_radius(cover, 16, global.LV_PART_MAIN)
    var cg = rp_degradado(cover, 0, 0, 84, 84, rp_C_MORADO, rp_C_PINK)
    global.lv_set_radius(cg[0], 16, global.LV_PART_MAIN)
    global.lv_set_radius(cg[1], 16, global.LV_PART_MAIN)
    var nx = [44, 30, 50]
    var ny = [20, 50, 20]
    var nw = [6, 20, 12]
    var nh = [38, 14, 7]
    var nr = [3, 8, 8]
    var i = 0
    while i < 3
        var nota = uiutil.caja(cover, nx[i], ny[i], nw[i], nh[i], 0xffffff)
        global.lv_set_radius(nota, nr[i], global.LV_PART_MAIN)
        i = i + 1
    end

    rp_titulo = uiutil.lbl(root, 110, 50, rp_CANCION[0],
                            global.LV_FONT_MONTSERRAT_14, rp_C_TEXTO)
    rp_artista = uiutil.lbl(root, 110, 72, "Chill Beats - Album Daily Focus",
                             global.LV_FONT_UNSCII_8, rp_C_MUTED)
    var badge = uiutil.caja(root, 110, 92, 88, 16, rp_C_VERDE_B)
    global.lv_set_radius(badge, 999, global.LV_PART_MAIN)
    rp_centro(badge, 0, 3, 88, "ALTA CALIDAD",
              global.LV_FONT_UNSCII_8, rp_C_VERDE)

    # .progress-wrap
    rp_tiempo = uiutil.lbl(root, 14, 138, "01:23",
                           global.LV_FONT_UNSCII_8, rp_C_MUTED)
    uiutil.lbl(root, 260, 138, "03:02", global.LV_FONT_UNSCII_8, rp_C_MUTED)
    var barra = uiutil.caja(root, 14, 154, 288, 5, 0x243144)
    global.lv_set_radius(barra, 999, global.LV_PART_MAIN)
    rp_relleno = uiutil.caja(barra, 0, 0, 121, 5, rp_C_PINK)
    rp_rellenoHalf = uiutil.caja(rp_relleno, 0, 0, 60, 5, rp_C_MORADO)
    global.lv_set_radius(rp_relleno, 999, global.LV_PART_MAIN)

    # .controls
    var sh = rp_circulo(root, 33, 170, 34, rp_C_BOTON, "SHF", "shuffle", 0)
    rp_shuffleBtn = sh[0]
    rp_circulo(root, 85, 170, 34, rp_C_BOTON, "<<", "prev", 0)
    var pl = rp_circulo(root, 137, 164, 46, 0x6366f1, "||", "play", 1)
    rp_playLbl = pl[1]
    rp_circulo(root, 189, 170, 34, rp_C_BOTON, ">>", "next", 0)
    var rp = rp_circulo(root, 241, 170, 34, rp_C_BOTON, "RPT", "repeat", 0)
    rp_repeatBtn = rp[0]

    # .list-head
    var head = uiutil.caja(root, 0, 216, 320, 24, 0x000000)
    global.lv_set_bg_opa(head, 0, global.LV_PART_MAIN)
    global.lv_set_border_width(head, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(head, rp_C_LINE, global.LV_PART_MAIN)
    uiutil.lbl(head, 14, 6, "Lista de canciones",
               global.LV_FONT_UNSCII_8, rp_C_MUTED)
    rp_derecho(head, 175, 6, 130, "Reproduciendo ahora",
               global.LV_FONT_UNSCII_8, rp_C_MUTED)

    # .list: cinco canciones, la primera activa
    i = 0
    while i < 5
        var r = global.lv_btn_create(root)
        uiutil.limpio(r)
        global.lv_set_pos(r, 8, 242 + i * 45)
        global.lv_set_size(r, 304, 42)
        global.lv_set_radius(r, 10, global.LV_PART_MAIN)
        global.lv_set_bg_color(r, rp_C_FILA_BG, global.LV_PART_MAIN)
        global.lv_set_border_width(r, 1, global.LV_PART_MAIN)
        global.lv_set_border_color(r, rp_C_FILA_BD, global.LV_PART_MAIN)
        var th = uiutil.caja(r, 6, 4, 34, 34, rp_T2[i])
        global.lv_set_radius(th, 8, global.LV_PART_MAIN)
        var thg = rp_degradado(th, 0, 0, 34, 34, rp_T1[i], rp_T2[i])
        global.lv_set_radius(thg[0], 8, global.LV_PART_MAIN)
        global.lv_set_radius(thg[1], 8, global.LV_PART_MAIN)
        rp_centro(th, 0, 9, 34, rp_INICIAL[i],
                  global.LV_FONT_MONTSERRAT_14, rp_C_TEXTO)
        uiutil.lbl(r, 48, 4, rp_CANCION[i],
                   global.LV_FONT_MONTSERRAT_14, rp_C_TEXTO)
        uiutil.lbl(r, 48, 23, rp_AUTOR[i],
                   global.LV_FONT_UNSCII_8, rp_C_MUTED)
        rp_derecho(r, 258, 15, 44,
                   rp_dos(rp_DUR[i] / 60) + ":" + rp_dos(rp_DUR[i] % 60),
                   global.LV_FONT_UNSCII_8, rp_C_MUTED)
        rp_filas.push(r)
        rp_reg(r, "cancion" + global.berry_itoa(i))
        i = i + 1
    end

    # .eq: tres barras sobre la fila activa
    var cajaEq = uiutil.caja(root, 272, 254, 16, 14, 0x000000)
    global.lv_set_bg_opa(cajaEq, 0, global.LV_PART_MAIN)
    var alt = [6, 12, 8]
    i = 0
    while i < 3
        var b = uiutil.caja(cajaEq, i * 5, 12 - alt[i], 3, alt[i], rp_C_LILA)
        global.lv_set_radius(b, 2, global.LV_PART_MAIN)
        i = i + 1
    end

    # estado inicial del HTML/C: pista 1, 01:23, en reproducción
    rp_seleccionar(0)
end

rp_musica.tick = def (h)
    if h == 0 return end
    var acc = rp_accion(h)
    if acc == "play"
        if rp_sonando == 1 rp_sonando = 0 else rp_sonando = 1 end
        global.lv_label_set_text(rp_playLbl, rp_sonando == 1 ? "||" : ">")
    elif acc == "prev"
        rp_seleccionar(rp_actual - 1)
    elif acc == "next"
        rp_seleccionar(rp_actual + 1)
    elif acc == "shuffle"
        if rp_aleatorio == 1 rp_aleatorio = 0 else rp_aleatorio = 1 end
        global.lv_set_bg_color(rp_shuffleBtn,
            rp_aleatorio == 1 ? rp_C_BOTON_ON : rp_C_BOTON, global.LV_PART_MAIN)
    elif acc == "repeat"
        if rp_repetir == 1 rp_repetir = 0 else rp_repetir = 1 end
        global.lv_set_bg_color(rp_repeatBtn,
            rp_repetir == 1 ? rp_C_BOTON_ON : rp_C_BOTON, global.LV_PART_MAIN)
    elif acc[0 .. 6] == "cancion"
        rp_seleccionar(int(acc[7 ..]))
    end
end

rp_musica.destroy = def ()
    rp_actual = 0
    rp_pos = 83
    rp_sonando = 1
    rp_aleatorio = 0
    rp_repetir = 0
    rp_H = []
    rp_A = []
    rp_filas = []
    rp_titulo = 0
    rp_artista = 0
    rp_tiempo = 0
    rp_relleno = 0
    rp_rellenoHalf = 0
    rp_playLbl = 0
end

return rp_musica
