# Snake.be — réplica de ui/app_snake.c.
# Barra 34 px, tres tarjetas, arena 16x16 sobre fondo #07140d con serpiente
# verde y comida roja, D-pad de 4 flechas y botones Pausa / Reiniciar.
# La gravedad corre en tick(0) cada 180 ms; los toques llegan como handle.
import global
import uiutil

snake = module("Snake")

var snake_C_TOP    = 0x121B2F
var snake_C_BOT    = 0x0B1220
var snake_C_BAR    = 0x1A2433
var snake_C_CARD   = 0x1A2433
var snake_C_TEXT   = 0xEAF2FF
var snake_C_MUTED  = 0x9FB3D1
var snake_C_VERDE  = 0x6EE7B7
var snake_C_BODY   = 0x10B981
var snake_C_HEAD   = 0x34D399
var snake_C_COMIDA = 0xEF4444
var snake_C_BRILLO = 0xFDA4AF
var snake_C_ARENA  = 0x07140D
var snake_C_REJILLA= 0x0F1E16
var snake_C_BORDEA = 0x1C3A2C
var snake_C_KEY    = 0x1E2633
var snake_C_KEYBD  = 0x2C394B

var snake_N   = 16
var snake_AW  = 300
var snake_AH  = 250
var snake_AX  = 10
var snake_AY  = 92
var snake_NSEG = 64

var snake_H = []
var snake_A = []
var snake_cx = []
var snake_cy = []
var len, dx, dy, fx, fy
var pts, rec, pausa, fin
var lPts, lLen, lRec, lEstado, lMsg, lblPausa
var snake_seg = []
var comidaObj, comidaBrillo
var snake_rnd = 0x13579BDF
var snake_last = 0

# Gradiente vertical aproximado (LVGL no expone bg_grad en Berry).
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
    snake_H.push(h)
    snake_A.push(accion)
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

def boton(p, x, y, w, h, t, bg, bd, accion, fuente)
    var b = caja(p, x, y, w, h, bg, 8)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(b, bd, global.LV_PART_MAIN)
    var l = txt(b, 0, 0, t, fuente, snake_C_TEXT)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    global.lv_add_flag(b, 2)
    registrar(b, accion)
    return l
end

def comida()
    var x, y, k, i
    if len >= snake_N * snake_N
        fx = -1
        fy = -1
        return
    end
    i = 0
    while i < 200
        snake_rnd = (snake_rnd * 1103515245 + 12345) % 2147483647
        x = snake_rnd % snake_N
        y = (snake_rnd / snake_N) % snake_N
        k = 0
        while k < len
            if snake_cx[k] == x && snake_cy[k] == y break end
            k = k + 1
        end
        if k >= len
            fx = x
            fy = y
            return
        end
        i = i + 1
    end
    fx = 10
    fy = 1
end

def estado()
    if fin == 1
        global.lv_label_set_text(lEstado, "FIN")
        global.lv_label_set_color(lEstado, snake_C_COMIDA, global.LV_PART_MAIN)
        global.lv_label_set_text(lMsg, "FIN - REINICIA")
        global.lv_label_set_color(lMsg, snake_C_COMIDA, global.LV_PART_MAIN)
    elif pausa == 1
        global.lv_label_set_text(lEstado, "PAUSA")
        global.lv_label_set_color(lEstado, snake_C_MUTED, global.LV_PART_MAIN)
        global.lv_label_set_text(lMsg, "PAUSA")
        global.lv_label_set_color(lMsg, snake_C_MUTED, global.LV_PART_MAIN)
    else
        global.lv_label_set_text(lEstado, "EN JUEGO")
        global.lv_label_set_color(lEstado, snake_C_VERDE, global.LV_PART_MAIN)
        global.lv_label_set_text(lMsg, "")
    end
end

def pintar()
    var i = 0
    var x, y
    while i < snake_NSEG
        if i < len
            x = (snake_cx[i] * snake_AW) / snake_N + 1
            y = (snake_cy[i] * snake_AH) / snake_N + 1
            global.lv_set_pos(snake_seg[i], x, y)
            global.lv_set_size(snake_seg[i],
                               snake_AW / snake_N - 2,
                               snake_AH / snake_N - 2)
            global.lv_set_radius(snake_seg[i], i == 0 ? 5 : 4,
                                 global.LV_PART_MAIN)
            global.lv_set_bg_color(snake_seg[i],
                                   i == 0 ? snake_C_HEAD : snake_C_BODY,
                                   global.LV_PART_MAIN)
            global.lv_set_bg_opa(snake_seg[i], 255, global.LV_PART_MAIN)
            global.lv_set_border_width(snake_seg[i], i == 0 ? 0 : 1,
                                       global.LV_PART_MAIN)
            global.lv_set_border_color(snake_seg[i], snake_C_HEAD,
                                       global.LV_PART_MAIN)
            global.lv_clear_flag(snake_seg[i], global.LV_FLAG_HIDDEN)
        else
            global.lv_add_flag(snake_seg[i], global.LV_FLAG_HIDDEN)
        end
        i = i + 1
    end
    if fx >= 0 && fy >= 0
        x = (fx * snake_AW) / snake_N
        y = (fy * snake_AH) / snake_N
        global.lv_set_pos(comidaObj, x + 6, y + 5)
        global.lv_set_pos(comidaBrillo, x + 8, y + 7)
        global.lv_clear_flag(comidaObj, global.LV_FLAG_HIDDEN)
        global.lv_clear_flag(comidaBrillo, global.LV_FLAG_HIDDEN)
    else
        global.lv_add_flag(comidaObj, global.LV_FLAG_HIDDEN)
        global.lv_add_flag(comidaBrillo, global.LV_FLAG_HIDDEN)
    end
    global.lv_label_set_text(lPts, global.berry_itoa(pts))
    global.lv_label_set_text(lLen, global.berry_itoa(len))
    global.lv_label_set_text(lRec, global.berry_itoa(rec))
end

def reiniciar()
    var i = 0
    len = 3
    dx = 1
    dy = 0
    pts = 0
    pausa = 0
    fin = 0
    snake_cx = []
    snake_cy = []
    snake_cx.push(6)
    snake_cx.push(5)
    snake_cx.push(4)
    snake_cy.push(4)
    snake_cy.push(4)
    snake_cy.push(4)
    fx = 10
    fy = 1
    if lblPausa != nil global.lv_label_set_text(lblPausa, "Pausa") end
    estado()
    pintar()
end

def paso()
    var nx = snake_cx[0] + dx
    var ny = snake_cy[0] + dy
    var come, tope, i
    if nx < 0 || nx >= snake_N || ny < 0 || ny >= snake_N
        fin = 1
        estado()
        return
    end
    come = (nx == fx && ny == fy) ? 1 : 0
    tope = come == 1 ? len : len - 1
    i = 0
    while i < tope
        if snake_cx[i] == nx && snake_cy[i] == ny
            fin = 1
            estado()
            return
        end
        i = i + 1
    end
    if come == 1
        i = len
        while i > 0
            snake_cx[i] = snake_cx[i - 1]
            snake_cy[i] = snake_cy[i - 1]
            i = i - 1
        end
        if len < snake_N * snake_N len = len + 1 end
        pts = pts + 10
        if pts > rec rec = pts end
        comida()
    else
        i = len - 1
        while i > 0
            snake_cx[i] = snake_cx[i - 1]
            snake_cy[i] = snake_cy[i - 1]
            i = i - 1
        end
    end
    snake_cx[0] = nx
    snake_cy[0] = ny
    pintar()
end

snake.setup = def (root)
    snake_H = []
    snake_A = []
    fondo(root, snake_C_TOP, snake_C_BOT)

    # barra superior
    var bar = caja(root, 0, 0, 320, 34, snake_C_BOT, 0)
    global.lv_set_bg_opa(bar, 128, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, snake_C_BAR, global.LV_PART_MAIN)
    txt(bar, 10, 0, "Snake", global.LV_FONT_MONTSERRAT_14, snake_C_TEXT)
    var cir = caja(bar, 226, 14, 6, 6, snake_C_VERDE, 3)
    lEstado = txt(bar, 238, 0, "EN JUEGO",
                  global.LV_FONT_UNSCII_8, snake_C_VERDE)

    # tres tarjetas de estadísticas
    var stats = uiutil.caja(root, 10, 42, 300, 42, snake_C_TOP)
    global.lv_set_bg_opa(stats, 0, global.LV_PART_MAIN)
    global.lv_clear_flag(stats, 2)
    var tit = ["Puntos", "Longitud", "Record"]
    var i = 0
    while i < 3
        var c = caja(stats, i * 102, 0, 94, 42, snake_C_CARD, 10)
        global.lv_set_border_width(c, 1, global.LV_PART_MAIN)
        global.lv_set_border_color(c, snake_C_BAR, global.LV_PART_MAIN)
        txt(c, 27, 4, tit[i], global.LV_FONT_UNSCII_8, snake_C_MUTED)
        var v = txt(c, i == 1 ? 38 : 36, 20, "0",
                    global.LV_FONT_MONTSERRAT_14,
                    i == 2 ? snake_C_VERDE : snake_C_TEXT)
        if i == 0 lPts = v
        elif i == 1 lLen = v
        else lRec = v
        end
        i = i + 1
    end

    # arena 300x250 con rejilla 16x16
    var arena = caja(root, snake_AX - 1, snake_AY - 1,
                     snake_AW + 2, snake_AH + 2, snake_C_ARENA, 14)
    global.lv_set_border_width(arena, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(arena, snake_C_BORDEA, global.LV_PART_MAIN)
    i = 1
    while i < snake_N
        var p = (i * snake_AW) / snake_N
        var q = (i * snake_AH) / snake_N
        var ln = uiutil.caja(arena, p, 0, 1, snake_AH, snake_C_REJILLA)
        global.lv_clear_flag(ln, 2)
        ln = uiutil.caja(arena, 0, q, snake_AW, 1, snake_C_REJILLA)
        global.lv_clear_flag(ln, 2)
        i = i + 1
    end

    comidaObj = caja(arena, 0, 0, 7, 7, snake_C_COMIDA, 0)
    comidaBrillo = caja(arena, 0, 0, 3, 3, snake_C_BRILLO, 0)
    snake_seg = []
    i = 0
    while i < snake_NSEG
        var s = caja(arena, -30, -30,
                     snake_AW / snake_N - 2,
                     snake_AH / snake_N - 2, snake_C_BODY, 4)
        snake_seg.push(s)
        i = i + 1
    end
    lMsg = txt(arena, 86, snake_AH / 2 - 12, "",
               global.LV_FONT_MONTSERRAT_18, snake_C_COMIDA)

    # D-pad inferior: Pausa | 4 flechas | Reiniciar
    var dpad = caja(root, 0, 350, 320, 130, snake_C_BOT, 0)
    global.lv_set_bg_opa(dpad, 128, global.LV_PART_MAIN)
    global.lv_set_border_width(dpad, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(dpad, snake_C_BAR, global.LV_PART_MAIN)
    lblPausa = boton(dpad, 8, 45, 60, 40, "Pausa", 0x15304A, 0x2C5A82, 4,
                     global.LV_FONT_UNSCII_8)
    boton(dpad, 252, 45, 60, 40, "Reiniciar", 0x15304A, 0x2C5A82, 5,
          global.LV_FONT_UNSCII_8)

    var sym = ["\xEF\x81\xB7", "\xEF\x81\xB8", "\xEF\x81\x93", "\xEF\x81\x94"]
    var px = [143, 143, 100, 186]
    var py = [360, 436, 398, 398]
    i = 0
    while i < 4
        boton(root, px[i], py[i], 34, 34, sym[i],
              snake_C_KEY, snake_C_KEYBD, i, global.LV_FONT_MONTSERRAT_14)
        i = i + 1
    end

    rec = 245
    snake_last = global.berry_millis()
    reiniciar()
end

snake.tick = def (h)
    if h != 0
        var i = 0
        var accion = -1
        while i < size(snake_H)
            if h == snake_H[i]
                accion = snake_A[i]
                break
            end
            i = i + 1
        end
        if accion < 0 return end
        if accion <= 3
            if fin == 1 return end
            if accion == 0 && dx != 0
                dx = 0
                dy = -1
            end
            if accion == 1 && dx != 0
                dx = 0
                dy = 1
            end
            if accion == 2 && dy != 0
                dx = -1
                dy = 0
            end
            if accion == 3 && dy != 0
                dx = 1
                dy = 0
            end
        elif accion == 4
            if fin == 1 return end
            pausa = pausa == 0 ? 1 : 0
            if lblPausa != nil
                global.lv_label_set_text(lblPausa, pausa == 1 ? "Seguir" : "Pausa")
            end
            estado()
        elif accion == 5
            reiniciar()
        end
        return
    end
    var ahora = global.berry_millis()
    if ahora - snake_last < 180 return end
    snake_last = ahora
    if fin == 1 || pausa == 1 return end
    paso()
end

snake.destroy = def ()
    snake_H = []
    snake_A = []
    snake_cx = []
    snake_cy = []
    snake_seg = []
    len = 0
    dx = 1
    dy = 0
    fx = -1
    fy = -1
    pts = 0
    rec = 0
    pausa = 0
    fin = 0
    snake_last = 0
end

return snake
