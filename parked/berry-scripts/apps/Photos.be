# Photos.be — réplica de ui/app_photos.c (320x480).
# Barra "Fotos / 1,248 elementos", píldoras Fotos/Albumes/Buscar, rejilla de
# 9 miniaturas con los degradados del HTML, sección Hoy/Albumes, tres álbumes,
# pie Fotos/Albumes/Para ti y visor con < > X y swipe.
import global
import uiutil

ph_fotos = module("Photos")

var ph_C_TOP     = 0x121b2f
var ph_C_BOT     = 0x0b1220
var ph_C_BAR_BD  = 0x2a3344
var ph_C_TEXTO   = 0xeaf2ff
var ph_C_MUTED   = 0x9fb3d1
var ph_C_PINK    = 0xec4899
var ph_C_PINK_TX = 0xfbcfe8
var ph_C_TARJ    = 0x192334
var ph_C_TARJ_BD = 0x263246
var ph_C_FONDO_V = 0x070b14

# pares de color de .p1..p9 y .c1..c3 del HTML (paralelos, sin objetos)
var ph_F1 = [0x38bdf8, 0x4ade80, 0xfb923c,
             0xa78bfa, 0xf472b6, 0xfacc15,
             0x22d3ee, 0x94a3b8, 0x34d399]
var ph_F2 = [0x1d4ed8, 0x166534, 0xbe123c,
             0x4338ca, 0x831843, 0xa16207,
             0x155e75, 0x334155, 0x065f46]
var ph_P1 = [0x60a5fa, 0x34d399, 0xfb923c]
var ph_P2 = [0xa78bfa, 0x22d3ee, 0xfb7185]

var ph_indice = 0
var ph_activa = 0
var ph_H = []
var ph_A = []
var ph_tabs = []
var ph_tabLbls = []
var ph_secA = 0
var ph_secB = 0
var ph_viewer = 0
var ph_viewerBase = 0
var ph_viewerHalf = 0
var ph_viewerLbl = 0
var ph_vsx0 = 0
var ph_vsx1 = 0

def ph_reg(o, acc)
    if o > 0
        ph_H.push(o)
        ph_A.push(acc)
    end
end

def ph_accion(h)
    var i = 0
    while i < size(ph_H)
        if h == ph_H[i] return ph_A[i] end
        i = i + 1
    end
    return ""
end

def ph_centro(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    return l
end

def ph_derecho(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_RIGHT_MID)
    return l
end

# degradado horizontal: base con c2 y mitad izquierda con c1
def ph_degradado(p, x, y, w, h, c1, c2)
    var base = uiutil.caja(p, x, y, w, h, c2)
    var mitad = uiutil.caja(p, x, y, w / 2, h, c1)
    return [base, mitad]
end

def ph_mostrar(n)
    if n < 0 n = 8 end
    if n > 8 n = 0 end
    ph_indice = n
    global.lv_set_bg_color(ph_viewerBase, ph_F2[n], global.LV_PART_MAIN)
    global.lv_set_bg_color(ph_viewerHalf, ph_F1[n], global.LV_PART_MAIN)
    global.lv_label_set_text(ph_viewerLbl, "FOTO " + global.berry_itoa(n + 1) + " DE 9")
end

def ph_abrir(n)
    global.lv_clear_flag(ph_viewer, global.LV_FLAG_HIDDEN)
    global.lv_move_foreground(ph_viewer)
    ph_mostrar(n)
end

def ph_cerrar()
    global.lv_add_flag(ph_viewer, global.LV_FLAG_HIDDEN)
end

def ph_tab_click(n)
    ph_activa = n
    var i = 0
    while i < 3
        if i == n
            global.lv_set_bg_color(ph_tabs[i], 0x46243a, global.LV_PART_MAIN)
            global.lv_set_bg_opa(ph_tabs[i], 255, global.LV_PART_MAIN)
            global.lv_set_border_width(ph_tabs[i], 1, global.LV_PART_MAIN)
            global.lv_set_border_color(ph_tabs[i], ph_C_PINK, global.LV_PART_MAIN)
        else
            global.lv_set_bg_color(ph_tabs[i], 0x222e40, global.LV_PART_MAIN)
            global.lv_set_bg_opa(ph_tabs[i], 204, global.LV_PART_MAIN)
            global.lv_set_border_width(ph_tabs[i], 0, global.LV_PART_MAIN)
        end
        i = i + 1
    end
    # igual que el C: el texto de la píldora activa no se recolorea
    if n == 0
        global.lv_label_set_text(ph_secA, "Hoy")
        global.lv_label_set_text(ph_secB, "9 fotos")
    elif n == 1
        global.lv_label_set_text(ph_secA, "Albumes")
        global.lv_label_set_text(ph_secB, "3 elementos")
    else
        global.lv_label_set_text(ph_secA, "Buscar")
        global.lv_label_set_text(ph_secB, "todos")
    end
end

def ph_btn(p, x, y, w, h, texto, bg, lx, color, acc)
    var b = global.lv_btn_create(p)
    uiutil.limpio(b)
    global.lv_set_pos(b, x, y)
    global.lv_set_size(b, w, h)
    global.lv_set_radius(b, 12, global.LV_PART_MAIN)
    global.lv_set_bg_color(b, bg, global.LV_PART_MAIN)
    var l = uiutil.lbl(b, lx, 12, texto, global.LV_FONT_MONTSERRAT_18, color)
    ph_reg(b, acc)
    ph_reg(l, acc)
    return b
end

ph_fotos.setup = def (root)
    ph_H = []
    ph_A = []
    ph_tabs = []
    ph_tabLbls = []
    ph_indice = 0
    ph_activa = 0
    ph_viewer = 0

    uiutil.caja(root, 0, 0, 320, 480, ph_C_TOP)
    uiutil.caja(root, 0, 240, 320, 240, ph_C_BOT)

    # .bar
    var bar = uiutil.caja(root, 0, 0, 320, 34, ph_C_TOP)
    global.lv_set_bg_opa(bar, 178, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, ph_C_BAR_BD, global.LV_PART_MAIN)
    uiutil.lbl(bar, 10, 9, "Fotos", global.LV_FONT_MONTSERRAT_14, ph_C_TEXTO)
    uiutil.lbl(bar, 205, 11, "1,248 elementos", global.LV_FONT_UNSCII_8, ph_C_MUTED)

    # .tabs
    var nombres = ["Fotos", "Albumes", "Buscar"]
    var i = 0
    while i < 3
        var t = global.lv_btn_create(root)
        uiutil.limpio(t)
        global.lv_set_pos(t, 10 + i * 74, 40)
        global.lv_set_size(t, 68, 26)
        global.lv_set_radius(t, 999, global.LV_PART_MAIN)
        global.lv_set_bg_color(t, 0x222e40, global.LV_PART_MAIN)
        global.lv_set_bg_opa(t, 204, global.LV_PART_MAIN)
        var tl = ph_centro(t, 0, 7, 68, nombres[i], global.LV_FONT_UNSCII_8,
                          i == 0 ? ph_C_PINK_TX : ph_C_MUTED)
        ph_tabs.push(t)
        ph_tabLbls.push(tl)
        ph_reg(t, "tab" + global.berry_itoa(i))
        ph_reg(tl, "tab" + global.berry_itoa(i))
        i = i + 1
    end
    ph_tab_click(0)

    # .section Hoy (transparente, como en el C)
    ph_secA = uiutil.lbl(root, 12, 70, "Hoy", global.LV_FONT_UNSCII_8, ph_C_MUTED)
    ph_secB = ph_derecho(root, 212, 70, 96, "9 fotos", global.LV_FONT_UNSCII_8, ph_C_MUTED)

    # .grid: 9 miniaturas con degradado diagonal del HTML
    i = 0
    while i < 9
        var col = i % 3
        var fil = i / 3
        var g = ph_degradado(root, 32 + col * 88, 88 + fil * 86, 80, 80, ph_F1[i], ph_F2[i])
        global.lv_set_radius(g[0], 8, global.LV_PART_MAIN)
        global.lv_set_radius(g[1], 8, global.LV_PART_MAIN)
        if i == 2
            uiutil.lbl(g[0], 52, 64, "HDR", global.LV_FONT_UNSCII_8, ph_C_TEXTO)
        end
        if i == 7
            uiutil.lbl(g[0], 58, 62, ">", global.LV_FONT_MONTSERRAT_14, ph_C_TEXTO)
        end
        ph_reg(g[0], "celda" + global.berry_itoa(i))
        ph_reg(g[1], "celda" + global.berry_itoa(i))
        i = i + 1
    end

    # .section Albumes
    uiutil.lbl(root, 12, 344, "Albumes", global.LV_FONT_UNSCII_8, ph_C_MUTED)
    ph_derecho(root, 212, 344, 96, "Ver todo", global.LV_FONT_UNSCII_8, ph_C_MUTED)

    var albumN = ["Camara", "Capturas", "Favoritos"]
    var albumD = ["Ultima: Hoy 09:12", "Ultima: Ayer", "Seleccionados"]
    var albumC = ["842", "126", "48"]
    i = 0
    while i < 3
        var a = uiutil.caja(root, 10, 356 + i * 46, 300, 42, ph_C_TARJ)
        global.lv_set_radius(a, 12, global.LV_PART_MAIN)
        global.lv_set_border_width(a, 1, global.LV_PART_MAIN)
        global.lv_set_border_color(a, ph_C_TARJ_BD, global.LV_PART_MAIN)
        var port = ph_degradado(a, 8, 4, 34, 34, ph_P1[i], ph_P2[i])
        global.lv_set_radius(port[0], 10, global.LV_PART_MAIN)
        global.lv_set_radius(port[1], 10, global.LV_PART_MAIN)
        uiutil.lbl(a, 50, 4, albumN[i], global.LV_FONT_MONTSERRAT_14, ph_C_TEXTO)
        uiutil.lbl(a, 50, 22, albumD[i], global.LV_FONT_UNSCII_8, ph_C_MUTED)
        ph_derecho(a, 250, 15, 42, albumC[i], global.LV_FONT_UNSCII_8, ph_C_MUTED)
        i = i + 1
    end

    # .footer
    var foot = uiutil.caja(root, 0, 450, 320, 30, ph_C_BOT)
    global.lv_set_bg_opa(foot, 229, global.LV_PART_MAIN)
    ph_centro(foot, 0, 9, 320, "Fotos       Albumes       Para ti",
              global.LV_FONT_UNSCII_8, ph_C_MUTED)

    # visor (oculto hasta tocar una miniatura)
    ph_viewer = uiutil.caja(root, 0, 0, 320, 480, ph_C_FONDO_V)
    var gv = ph_degradado(ph_viewer, 20, 46, 280, 280, ph_F1[0], ph_F2[0])
    ph_viewerBase = gv[0]
    ph_viewerHalf = gv[1]
    global.lv_set_radius(ph_viewerBase, 16, global.LV_PART_MAIN)
    global.lv_set_radius(ph_viewerHalf, 16, global.LV_PART_MAIN)
    ph_viewerLbl = ph_centro(ph_viewer, 0, 340, 320, "FOTO 1 DE 9",
                             global.LV_FONT_MONTSERRAT_14, ph_C_TEXTO)
    ph_btn(ph_viewer, 30, 388, 74, 44, "<", 0x222e40, 30, ph_C_TEXTO, "prev")
    ph_btn(ph_viewer, 123, 388, 74, 44, "X", 0x3a2231, 25, ph_C_PINK_TX, "close")
    ph_btn(ph_viewer, 216, 388, 74, 44, ">", 0x222e40, 30, ph_C_TEXTO, "next")
    ph_centro(ph_viewer, 0, 450, 320, "SWIPE PARA PASAR FOTO",
              global.LV_FONT_UNSCII_8, ph_C_MUTED)
    ph_reg(ph_viewerBase, "ver")
    ph_reg(ph_viewerHalf, "ver")
    global.lv_add_flag(ph_viewer, global.LV_FLAG_HIDDEN)
end

ph_fotos.tick = def (h)
    if h == 0 return end
    var acc = ph_accion(h)
    if acc == "prev"
        ph_mostrar(ph_indice - 1)
    elif acc == "next"
        ph_mostrar(ph_indice + 1)
    elif acc == "close"
        ph_cerrar()
    elif acc[0 .. 2] == "tab"
        ph_tab_click(int(acc[3 ..]))
    elif acc[0 .. 4] == "celda"
        ph_abrir(int(acc[5 ..]))
    elif acc == "ver"
        # el C usa swipe; aquí se decide por la x del toque
        var x = global.lv_event_point_x()
        if x < 100
            ph_mostrar(ph_indice - 1)
        elif x > 220
            ph_mostrar(ph_indice + 1)
        end
    end
end

ph_fotos.destroy = def ()
    ph_indice = 0
    ph_activa = 0
    ph_H = []
    ph_A = []
    ph_tabs = []
    ph_tabLbls = []
    ph_viewer = 0
    ph_viewerBase = 0
    ph_viewerHalf = 0
    ph_viewerLbl = 0
end

return ph_fotos
