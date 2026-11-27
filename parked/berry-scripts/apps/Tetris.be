# Tetris.be — réplica de ui/app_tetris.c con cajas en lugar de canvas.
# Tablero 10x20 de 24 px, columna derecha con marcador, siguiente ficha
# y mandos.  La gravedad corre en tick(0) cada 100 ms; CAE/GIRA y toques
# en la mitad izquierda/derecha del tablero llegan como handle en tick(h).
import global
import uiutil

tetris = module("Tetris")

var tetris_COLS = 10
var tetris_ROWS = 20
var tetris_CELL = 24
var tetris_ANCHO = 240
var tetris_ALTO = 480
var tetris_X_TAB = 4
var tetris_PXW = 64
var tetris_PXH = 48
var tetris_PSZ = 16

var tetris_C_FONDO_TOP = 0x152238
var tetris_C_FONDO_BOT = 0x060C16
var tetris_C_TABLERO   = 0x0B1622
var tetris_C_REJILLA   = 0x182C44
var tetris_C_BORDE     = 0x2F6ECE
var tetris_C_TEXTO     = 0xE8D8B0
var tetris_C_AMBER     = 0xFFB302
var tetris_C_ROJO      = 0xE74C3C
var tetris_C_GRIS      = 0x5D6D7E
var tetris_COL_PIEZA   = [0, 0x2E86DE, 0xE67E22, 0x9B59B6, 0x16A085,
                    0xC0392B, 0x2471A3, 0xE1A100]

var tetris_H = []
var tetris_A = []
var tetris_b = []
var tetris_celdas = []
var tetris_mini = []
var tetris_pcells = [[0,0],[0,0],[0,0],[0,0]]
var ptipo, sigi, prot, pcol, prow
var score, nivel, lineas, estado, bajada, rnd
var lEstado, lMarcador
var tetris_last = 0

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
    tetris_H.push(h)
    tetris_A.push(accion)
end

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

def boton(p, x, y, w, h, t, bg, accion, fuente)
    var bt = caja(p, x, y, w, h, bg, 0)
    var l = txt(bt, 0, 0, t, fuente, 0xFFFFFF)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    global.lv_add_flag(bt, 2)
    registrar(bt, accion)
    return bt
end

def color_ficha(t)
    return tetris_COL_PIEZA[t]
end

def ficha_base(tipo, c)
    if tipo == 1
        c[0][0]=0 c[0][1]=0 c[1][0]=1 c[1][1]=0
        c[2][0]=2 c[2][1]=0 c[3][0]=3 c[3][1]=0
    elif tipo == 2
        c[0][0]=0 c[0][1]=0 c[1][0]=1 c[1][1]=0
        c[2][0]=0 c[2][1]=1 c[3][0]=1 c[3][1]=1
    elif tipo == 3
        c[0][0]=0 c[0][1]=1 c[1][0]=1 c[1][1]=1
        c[2][0]=2 c[2][1]=1 c[3][0]=1 c[3][1]=0
    elif tipo == 4
        c[0][0]=1 c[0][1]=0 c[1][0]=2 c[1][1]=0
        c[2][0]=0 c[2][1]=1 c[3][0]=1 c[3][1]=1
    elif tipo == 5
        c[0][0]=0 c[0][1]=0 c[1][0]=1 c[1][1]=0
        c[2][0]=1 c[2][1]=1 c[3][0]=2 c[3][1]=1
    elif tipo == 6
        c[0][0]=0 c[0][1]=0 c[1][0]=0 c[1][1]=1
        c[2][0]=0 c[2][1]=2 c[3][0]=1 c[3][1]=2
    else
        c[0][0]=1 c[0][1]=0 c[1][0]=1 c[1][1]=1
        c[2][0]=0 c[2][1]=2 c[3][0]=1 c[3][1]=2
    end
end

def rotar(c)
    var nc = [[0,0],[0,0],[0,0],[0,0]]
    var k = 0
    var minx = 99
    var miny = 99
    while k < 4
        nc[k][0] = c[k][1]
        nc[k][1] = -c[k][0]
        if nc[k][0] < minx minx = nc[k][0] end
        if nc[k][1] < miny miny = nc[k][1] end
        k = k + 1
    end
    k = 0
    while k < 4
        c[k][0] = nc[k][0] - minx
        c[k][1] = nc[k][1] - miny
        k = k + 1
    end
end

def choca(dx, dy)
    var k = 0
    while k < 4
        var x = pcol + tetris_pcells[k][0] + dx
        var y = prow + tetris_pcells[k][1] + dy
        if x < 0 || x >= tetris_COLS || y >= tetris_ROWS return 1 end
        if y >= 0 && tetris_b[y * tetris_COLS + x] != 0 return 1 end
        k = k + 1
    end
    return 0
end

def limpiar_lineas()
    var r = tetris_ROWS - 1
    var n = 0
    while r >= 0
        var c = 0
        var llena = 1
        while c < tetris_COLS
            if tetris_b[r * tetris_COLS + c] == 0
                llena = 0
                break
            end
            c = c + 1
        end
        if llena == 0
            r = r - 1
            continue
        end
        var rr = r
        while rr > 0
            c = 0
            while c < tetris_COLS
                tetris_b[rr * tetris_COLS + c] =
                    tetris_b[(rr - 1) * tetris_COLS + c]
                c = c + 1
            end
            rr = rr - 1
        end
        c = 0
        while c < tetris_COLS
            tetris_b[c] = 0
            c = c + 1
        end
        n = n + 1
    end
    lineas = lineas + n
    return n
end

def nueva_ficha()
    rnd = (rnd * 1103515245 + 12345) % 2147483647
    ptipo = sigi
    sigi = ((rnd / 65536) % 7) + 1
    prot = 0
    ficha_base(ptipo, tetris_pcells)
    pcol = 3
    prow = 0
    if choca(0, 0) estado = 1 end
end

# Prototipos: Berry resuelve la función al llamarla.
def dibujar() end
def dibujar_sig() end

def fijar()
    var k = 0
    while k < 4
        var x = pcol + tetris_pcells[k][0]
        var y = prow + tetris_pcells[k][1]
        if x >= 0 && x < tetris_COLS && y >= 0 && y < tetris_ROWS
            tetris_b[y * tetris_COLS + x] = ptipo
        end
        k = k + 1
    end
    var n = limpiar_lineas()
    if n > 0 score = score + 100 * n * nivel end
    nivel = lineas / 10 + 1
    nueva_ficha()
    dibujar()
    dibujar_sig()
end

def paso_gravedad()
    if choca(0, 1)
        fijar()
    else
        prow = prow + 1
        dibujar()
    end
end

def caer()
    var d = 0
    while choca(0, 1) == 0
        prow = prow + 1
        d = d + 1
    end
    score = score + 2 * d
    fijar()
end

def mover(dx)
    if choca(dx, 0) == 0
        pcol = pcol + dx
        dibujar()
    end
end

def girar()
    var guard = [[0,0],[0,0],[0,0],[0,0]]
    var k = 0
    while k < 4
        guard[k][0] = tetris_pcells[k][0]
        guard[k][1] = tetris_pcells[k][1]
        k = k + 1
    end
    rotar(tetris_pcells)
    if choca(0, 0)
        k = 0
        while k < 4
            tetris_pcells[k][0] = guard[k][0]
            tetris_pcells[k][1] = guard[k][1]
            k = k + 1
        end
        return
    end
    prot = (prot + 1) % 4
    dibujar()
end

def gravedad_ms()
    var ms = 700 - (nivel - 1) * 60
    if ms < 80 ms = 80 end
    return ms
end

def dibujar()
    var r = 0
    while r < tetris_ROWS
        var c = 0
        while c < tetris_COLS
            var idx = r * tetris_COLS + c
            var v = tetris_b[idx]
            if v != 0
                global.lv_set_bg_color(tetris_celdas[idx],
                                       color_ficha(v), global.LV_PART_MAIN)
                global.lv_set_bg_opa(tetris_celdas[idx], 255,
                                     global.LV_PART_MAIN)
            else
                global.lv_set_bg_opa(tetris_celdas[idx], 0,
                                     global.LV_PART_MAIN)
            end
            c = c + 1
        end
        r = r + 1
    end
    if estado == 0
        # proyección de la ficha (LV_OPA_20) sobre celdas libres
        var d = 0
        while choca(0, d + 1) == 0
            d = d + 1
        end
        var k = 0
        while k < 4
            var x = pcol + tetris_pcells[k][0]
            var y = prow + tetris_pcells[k][1] + d
            if y >= 0 && d > 0 && x >= 0 && x < tetris_COLS && y < tetris_ROWS
                var idx = y * tetris_COLS + x
                if tetris_b[idx] == 0
                    global.lv_set_bg_color(tetris_celdas[idx],
                        color_ficha(ptipo), global.LV_PART_MAIN)
                    global.lv_set_bg_opa(tetris_celdas[idx], 51,
                                         global.LV_PART_MAIN)
                end
            end
            k = k + 1
        end
        # ficha activa
        k = 0
        while k < 4
            x = pcol + tetris_pcells[k][0]
            y = prow + tetris_pcells[k][1]
            if y >= 0 && x >= 0 && x < tetris_COLS && y < tetris_ROWS
                idx = y * tetris_COLS + x
                global.lv_set_bg_color(tetris_celdas[idx],
                                       color_ficha(ptipo), global.LV_PART_MAIN)
                global.lv_set_bg_opa(tetris_celdas[idx], 255,
                                     global.LV_PART_MAIN)
            end
            k = k + 1
        end
    end
end

def dibujar_sig()
    var c = [[0,0],[0,0],[0,0],[0,0]]
    var k = 0
    var minx = 99
    var maxx = -99
    var miny = 99
    var maxy = -99
    ficha_base(sigi, c)
    while k < 4
        if c[k][0] < minx minx = c[k][0] end
        if c[k][0] > maxx maxx = c[k][0] end
        if c[k][1] < miny miny = c[k][1] end
        if c[k][1] > maxy maxy = c[k][1] end
        k = k + 1
    end
    var offx = (tetris_PXW - (maxx - minx + 1) * tetris_PSZ) / 2 - minx * tetris_PSZ
    var offy = (tetris_PXH - (maxy - miny + 1) * tetris_PSZ) / 2 - miny * tetris_PSZ
    k = 0
    while k < 16
        if k < 4
            global.lv_set_pos(tetris_mini[k],
                offx + c[k][0] * tetris_PSZ + 1,
                offy + c[k][1] * tetris_PSZ + 1)
            global.lv_set_bg_color(tetris_mini[k], color_ficha(sigi),
                                   global.LV_PART_MAIN)
            global.lv_set_bg_opa(tetris_mini[k], 255, global.LV_PART_MAIN)
        else
            global.lv_set_bg_opa(tetris_mini[k], 0, global.LV_PART_MAIN)
        end
        k = k + 1
    end
end

def poner_estado(t, color)
    global.lv_label_set_text(lEstado, t)
    global.lv_label_set_color(lEstado, color, global.LV_PART_MAIN)
end

def poner_marcador()
    global.lv_label_set_text(lMarcador,
        "PTS " + global.berry_itoa(score) + "\nNIV " +
        global.berry_itoa(nivel) + "\nLIN " + global.berry_itoa(lineas))
end

def refrescar()
    poner_marcador()
    if estado == 1 poner_estado("FIN", tetris_C_ROJO) end
end

def reiniciar()
    var i = 0
    while i < tetris_ROWS * tetris_COLS
        tetris_b[i] = 0
        i = i + 1
    end
    score = 0
    nivel = 1
    lineas = 0
    bajada = 0
    estado = 0
    rnd = 0x1234567
    rnd = (rnd * 1103515245 + 12345) % 2147483647
    sigi = ((rnd / 65536) % 7) + 1
    nueva_ficha()
    poner_estado("JUEGA", tetris_C_TEXTO)
    poner_marcador()
    dibujar()
    dibujar_sig()
end

tetris.setup = def (root)
    tetris_H = []
    tetris_A = []
    fondo(root, tetris_C_FONDO_TOP, tetris_C_FONDO_BOT)

    # tablero 240x480 con rejilla y 200 celdas
    var tab = caja(root, tetris_X_TAB, 0, tetris_ANCHO, tetris_ALTO,
                   tetris_C_TABLERO, 0)
    global.lv_set_border_width(tab, 2, global.LV_PART_MAIN)
    global.lv_set_border_color(tab, tetris_C_BORDE, global.LV_PART_MAIN)
    global.lv_add_flag(tab, 2)
    registrar(tab, 4)
    var i = 1
    while i < tetris_COLS
        var ln = uiutil.caja(tab, i * tetris_CELL, 0, 1, tetris_ALTO,
                             tetris_C_REJILLA)
        global.lv_clear_flag(ln, 2)
        i = i + 1
    end
    i = 1
    while i < tetris_ROWS
        ln = uiutil.caja(tab, 0, i * tetris_CELL, tetris_ANCHO, 1,
                         tetris_C_REJILLA)
        global.lv_clear_flag(ln, 2)
        i = i + 1
    end
    tetris_celdas = []
    var r = 0
    while r < tetris_ROWS
        var c = 0
        while c < tetris_COLS
            var o = caja(tab, c * tetris_CELL + 1, r * tetris_CELL + 1,
                         tetris_CELL - 2, tetris_CELL - 2,
                         tetris_C_TABLERO, 3)
            global.lv_set_bg_opa(o, 0, global.LV_PART_MAIN)
            tetris_celdas.push(o)
            c = c + 1
        end
        r = r + 1
    end

    # columna derecha
    txt(root, 252, 6, "TETRIS", global.LV_FONT_UNSCII_8, tetris_C_AMBER)
    lEstado = txt(root, 252, 22, "JUEGA",
                  global.LV_FONT_UNSCII_8, tetris_C_TEXTO)
    lMarcador = txt(root, 252, 40, "PTS 0\nNIV 1\nLIN 0",
                    global.LV_FONT_UNSCII_8, tetris_C_TEXTO)
    txt(root, 252, 112, "SIGUIENTE", global.LV_FONT_UNSCII_8, tetris_C_GRIS)
    var prev = caja(root, 252, 140, tetris_PXW, tetris_PXH,
                    tetris_C_TABLERO, 0)
    tetris_mini = []
    i = 0
    while i < 16
        var m = caja(prev, (i % 4) * tetris_PSZ + 1,
                     (i / 4) * tetris_PSZ + 1,
                     tetris_PSZ - 2, tetris_PSZ - 2,
                     tetris_C_TABLERO, 3)
        global.lv_set_bg_opa(m, 0, global.LV_PART_MAIN)
        tetris_mini.push(m)
        i = i + 1
    end
    txt(root, 252, 384, "BOT=GIRA", global.LV_FONT_UNSCII_8, tetris_C_GRIS)

    # mandos: CAE (azul, flecha abajo) y GIRA (morado, flecha giratoria)
    boton(root, 252, 210, 64, 48, "\xEF\x81\xB8", 0x2E86DE, 0,
          global.LV_FONT_MONTSERRAT_14)
    boton(root, 252, 268, 64, 48, "\xEF\x80\xA1", 0x9B59B6, 1,
          global.LV_FONT_MONTSERRAT_14)

    tetris_b = []
    i = 0
    while i < tetris_ROWS * tetris_COLS
        tetris_b.push(0)
        i = i + 1
    end
    tetris_last = global.berry_millis()
    reiniciar()
end

tetris.tick = def (h)
    if h != 0
        var i = 0
        var accion = -1
        while i < size(tetris_H)
            if h == tetris_H[i]
                accion = tetris_A[i]
                break
            end
            i = i + 1
        end
        if accion < 0 || estado != 0 return end
        if accion == 0
            caer()
            refrescar()
        elif accion == 1
            girar()
        elif accion == 4
            # el C usa swipe horizontal; aquí se imita con el punto de toque
            var x = global.lv_event_point_x()
            mover(x < 160 ? -1 : 1)
        end
        return
    end
    var ahora = global.berry_millis()
    if ahora - tetris_last < 100 return end
    tetris_last = ahora
    if estado != 0 return end
    bajada = bajada + 100
    if bajada >= gravedad_ms()
        bajada = 0
        paso_gravedad()
        refrescar()
    end
end

tetris.destroy = def ()
    tetris_H = []
    tetris_A = []
    tetris_b = []
    tetris_celdas = []
    tetris_mini = []
    score = 0
    nivel = 1
    lineas = 0
    estado = 0
    bajada = 0
    tetris_last = 0
end

return tetris
