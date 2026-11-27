# Tictactoe.be — réplica de ui/app_tictactoe.c.
# Barra "Tic Tac Toe / Modo: 1 jugador", tres tarjetas de marcador,
# estado del turno, tablero 3x3 de celdas redondeadas (X azul, O rosa,
# línea ganadora verde) y dos botones Nueva partida / Reiniciar marcador.
# Reglas completas: turnos, victoria, empate e IA minimax.
import global
import uiutil

tictactoe = module("Tictactoe")

var tictactoe_C_TOP  = 0x121B2F
var tictactoe_C_BOT  = 0x0B1220
var tictactoe_C_BAR  = 0x1A2433
var tictactoe_C_CARD = 0x1A2433
var tictactoe_C_TEXT = 0xEAF2FF
var tictactoe_C_MUTED= 0x9FB3D1
var tictactoe_C_X    = 0x60A5FA
var tictactoe_C_O    = 0xFB7185
var tictactoe_C_WING = 0x1D3B34
var tictactoe_C_WINB = 0x4D9980
var tictactoe_C_CELL = 0x1B2533
var tictactoe_C_BD   = 0x2A3444
var tictactoe_C_PRI  = 0x1D3A5C
var tictactoe_C_PRIB = 0x3D6FA3
var tictactoe_C_OK   = 0x6EE7B7

var tictactoe_LIN = [[0,1,2],[3,4,5],[6,7,8],
           [0,3,6],[1,4,7],[2,5,8],
           [0,4,8],[2,4,6]]

# handles interactivos -> acción (0..8 celdas, 9 nueva, 10 reset)
var tictactoe_H = []
var tictactoe_A = []
var tictactoe_tab = []
var tictactoe_win = []
var tictactoe_cel = []
var tictactoe_lblCel = []
var lSx, lSe, lSo, lEstado
var sx, se, so, turno, fin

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
    tictactoe_H.push(h)
    tictactoe_A.push(accion)
end

# Las etiquetas no capturan el toque: lo hace la caja que las contiene.
def txt(p, x, y, t, fuente, color)
    var o = uiutil.lbl(p, x, y, t, fuente, color)
    global.lv_clear_flag(o, 2)
    return o
end

def caja(p, x, y, w, h, color, radio)
    var o = uiutil.caja(p, x, y, w, h, color)
    global.lv_clear_flag(o, 2)
    if radio > 0 global.lv_set_radius(o, radio, global.LV_PART_MAIN) end
    return o
end

def boton(p, x, y, w, h, t, bg, bd, accion)
    var b = caja(p, x, y, w, h, bg, 12)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(b, bd, global.LV_PART_MAIN)
    var l = txt(b, 0, 0, t, global.LV_FONT_UNSCII_8, tictactoe_C_TEXT)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    global.lv_add_flag(b, 2)
    registrar(b, accion)
    return b
end

def ganador(b)
    var i = 0
    while i < 8
        var a = tictactoe_LIN[i][0]
        var c = tictactoe_LIN[i][1]
        var d = tictactoe_LIN[i][2]
        if b[a] != " " && b[a] == b[c] && b[c] == b[d] return b[a] end
        i = i + 1
    end
    return ""
end

def lleno(b)
    var i = 0
    while i < 9
        if b[i] == " " return false end
        i = i + 1
    end
    return true
end

def copia(b)
    var r = []
    var i = 0
    while i < 9
        r.push(b[i])
        i = i + 1
    end
    return r
end

def minimax(b, turno, prof)
    var g = ganador(b)
    if g == "X" return -10 + prof end
    if g == "O" return 10 - prof end
    if lleno(b) return 0 end
    var mejor = turno == "O" ? -100 : 100
    var i = 0
    while i < 9
        if b[i] == " "
            b[i] = turno
            var sc = minimax(b, turno == "O" ? "X" : "O", prof + 1)
            b[i] = " "
            if turno == "O"
                if sc > mejor mejor = sc end
            else
                if sc < mejor mejor = sc end
            end
        end
        i = i + 1
    end
    return mejor
end

def mejor_cpu(t)
    var b = copia(t)
    var mejor = -100
    var jug = -1
    var i = 0
    while i < 9
        if b[i] == " "
            b[i] = "O"
            var sc = minimax(b, "X", 0)
            b[i] = " "
            if sc > mejor
                mejor = sc
                jug = i
            end
        end
        i = i + 1
    end
    return jug
end

# El C centra el texto dentro de 320 px; here se estima el ancho.
def marcar(t, color)
    global.lv_label_set_text(lEstado, t)
    global.lv_label_set_color(lEstado, color, global.LV_PART_MAIN)
    global.lv_set_pos(lEstado, (320 - size(t) * 9) / 2, 112)
end

def linea_ganadora()
    var i = 0
    tictactoe_win = [-1, -1, -1]
    while i < 8
        var a = tictactoe_LIN[i][0]
        var c = tictactoe_LIN[i][1]
        var d = tictactoe_LIN[i][2]
        if tictactoe_tab[a] != " " && tictactoe_tab[a] == tictactoe_tab[c] && tictactoe_tab[c] == tictactoe_tab[d]
            tictactoe_win = [a, c, d]
            return
        end
        i = i + 1
    end
end

def pintar()
    var i = 0
    while i < 9
        var gana = 0
        var j = 0
        while j < 3
            if tictactoe_win[j] == i gana = 1 end
            j = j + 1
        end
        global.lv_label_set_text(tictactoe_lblCel[i], tictactoe_tab[i])
        global.lv_label_set_color(tictactoe_lblCel[i],
            tictactoe_tab[i] == "X" ? tictactoe_C_X : tictactoe_C_O,
            global.LV_PART_MAIN)
        global.lv_set_bg_color(tictactoe_cel[i],
            gana == 1 ? tictactoe_C_WING : tictactoe_C_CELL,
            global.LV_PART_MAIN)
        global.lv_set_border_color(tictactoe_cel[i],
            gana == 1 ? tictactoe_C_WINB : tictactoe_C_BD,
            global.LV_PART_MAIN)
        i = i + 1
    end
    global.lv_label_set_text(lSx, global.berry_itoa(sx))
    global.lv_label_set_text(lSe, global.berry_itoa(se))
    global.lv_label_set_text(lSo, global.berry_itoa(so))
end

def nueva_partida()
    var i = 0
    while i < 9
        tictactoe_tab[i] = " "
        i = i + 1
    end
    tictactoe_win = [-1, -1, -1]
    turno = 0
    fin = 0
    pintar()
    marcar("Turno: Jugador X", tictactoe_C_X)
end

tictactoe.setup = def (root)
    tictactoe_H = []
    tictactoe_A = []
    fondo(root, tictactoe_C_TOP, tictactoe_C_BOT)

    # barra superior
    var bar = caja(root, 0, 0, 320, 34, tictactoe_C_BOT, 0)
    global.lv_set_bg_opa(bar, 128, global.LV_PART_MAIN)
    txt(bar, 10, 0, "Tic Tac Toe", global.LV_FONT_MONTSERRAT_14,
        tictactoe_C_TEXT)
    txt(bar, 190, 2, "Modo: 1 jugador", global.LV_FONT_UNSCII_8,
        tictactoe_C_MUTED)

    # marcador: 3 tarjetas
    var nom = ["Jugador (X)", "Empates", "CPU (O)"]
    var col = [tictactoe_C_X, tictactoe_C_MUTED, tictactoe_C_O]
    var ini = [3, 1, 2]
    var i = 0
    while i < 3
        var c = caja(root, 14 + i * 100, 46, 94, 58,
                     tictactoe_C_CARD, 12)
        global.lv_set_border_width(c, 1, global.LV_PART_MAIN)
        global.lv_set_border_color(c, tictactoe_C_BAR, global.LV_PART_MAIN)
        txt(c, 5, 8, nom[i], global.LV_FONT_UNSCII_8, tictactoe_C_MUTED)
        var n = txt(c, 34, 26, global.berry_itoa(ini[i]),
                    global.LV_FONT_MONTSERRAT_18, col[i])
        if i == 0 lSx = n
        elif i == 1 lSe = n
        else lSo = n
        end
        i = i + 1
    end

    lEstado = txt(root, 100, 112, "Ganaste!",
                  global.LV_FONT_MONTSERRAT_14, tictactoe_C_OK)

    # tablero 260x260 con celdas de 81 y hueco de 8
    var board = uiutil.caja(root, 30, 140, 260, 260, tictactoe_C_TOP)
    global.lv_set_bg_opa(board, 0, global.LV_PART_MAIN)
    global.lv_clear_flag(board, 2)
    tictactoe_cel = []
    tictactoe_lblCel = []
    i = 0
    while i < 9
        var cx = i % 3
        var cy = i / 3
        var c = caja(board, cx * 89, cy * 89, 81, 81,
                     tictactoe_C_CELL, 16)
        global.lv_set_border_width(c, 1, global.LV_PART_MAIN)
        global.lv_set_border_color(c, tictactoe_C_BD, global.LV_PART_MAIN)
        tictactoe_cel.push(c)
        var l = txt(c, 0, 0, "", global.LV_FONT_MONTSERRAT_26, tictactoe_C_X)
        global.lv_set_align(l, global.LV_ALIGN_CENTER)
        tictactoe_lblCel.push(l)
        global.lv_add_flag(c, 2)
        registrar(c, i)
        i = i + 1
    end

    boton(root, 14, 418, 142, 42, "Nueva partida",
          tictactoe_C_PRI, tictactoe_C_PRIB, 9)
    boton(root, 164, 418, 142, 42, "Reiniciar marcador",
          tictactoe_C_CARD, tictactoe_C_BD, 10)

    # estado inicial del HTML: diagonal X ganadora
    sx = 3
    se = 1
    so = 2
    tictactoe_tab = ["X", "O", "X", "O", "X", " ", "O", " ", "X"]
    tictactoe_win = [0, 4, 8]
    turno = 0
    fin = 1
    pintar()
    marcar("Ganaste!", tictactoe_C_OK)
end

tictactoe.tick = def (h)
    if h == 0 return end
    var i = 0
    var accion = -1
    while i < size(tictactoe_H)
        if h == tictactoe_H[i]
            accion = tictactoe_A[i]
            break
        end
        i = i + 1
    end
    if accion < 0 return end

    if accion <= 8
        if fin == 1
            nueva_partida()
            return
        end
        if turno != 0 return end
        if tictactoe_tab[accion] != " " return end
        tictactoe_tab[accion] = "X"
        var g = ganador(tictactoe_tab)
        if g == "X"
            sx = sx + 1
            linea_ganadora()
            fin = 1
            pintar()
            marcar("Ganaste!", tictactoe_C_OK)
            return
        end
        if lleno(tictactoe_tab)
            se = se + 1
            fin = 1
            pintar()
            marcar("Empate", tictactoe_C_MUTED)
            return
        end
        turno = 1
        var m = mejor_cpu(tictactoe_tab)
        if m >= 0 tictactoe_tab[m] = "O" end
        g = ganador(tictactoe_tab)
        if g == "O"
            so = so + 1
            linea_ganadora()
            fin = 1
            pintar()
            marcar("CPU gana", tictactoe_C_O)
        elif lleno(tictactoe_tab)
            se = se + 1
            fin = 1
            pintar()
            marcar("Empate", tictactoe_C_MUTED)
        else
            turno = 0
            pintar()
            marcar("Turno: Jugador X", tictactoe_C_X)
        end
    elif accion == 9
        nueva_partida()
    elif accion == 10
        sx = 0
        se = 0
        so = 0
        nueva_partida()
    end
end

tictactoe.destroy = def ()
    tictactoe_H = []
    tictactoe_A = []
    tictactoe_tab = []
    tictactoe_win = []
    tictactoe_cel = []
    tictactoe_lblCel = []
    sx = 0
    se = 0
    so = 0
    turno = 0
    fin = 0
end

return tictactoe
