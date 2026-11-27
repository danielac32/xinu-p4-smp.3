# Pong.be — réplica de ui/app_pong.c (320x480): primero a 11, IA y dos botones.
# Barra 34 px, marcador con ":", etiquetas TU/CPU, cancha con red discontinua,
# palas blanca/verde, pelota redonda y controles ARRIBA/ABAJO.
import global
import uiutil

pg_pong = module("Pong")

var pg_C_BG_TOP   = 0x13263f
var pg_C_BG_BOT   = 0x0b1220
var pg_C_BAR_BD   = 0x1a2638
var pg_C_TEXT     = 0xeaf2ff
var pg_C_MUTED    = 0x9fb3d1
var pg_C_ACC      = 0x4da3ff
var pg_C_ACC2     = 0x6ee7b7
var pg_C_BTN_BG   = 0x1a2433
var pg_C_BTN_BD   = 0x202b3a
var pg_C_COURT_BD = 0x2a3444
var pg_C_COURT_BG = 0x0d1624
var pg_C_NET      = 0x8899aa

# cancha (court-wrap: padding 8px 14px)
var pg_CW  = 292
var pg_CH  = 304
var pg_PX  = 14
var pg_PY  = 96
var pg_PW  = 8
var pg_PH  = 56
var pg_P1X = 10
var pg_P2X = 274
var pg_BW  = 12
var pg_WIN = 11

var pg_bx = 0
var pg_by = 0
var pg_bdx = 3
var pg_bdy = 2
var pg_p1 = 90
var pg_p2 = 150
var pg_s1 = 0
var pg_s2 = 0
var pg_fin = 0
var pg_ultimo = 0

var pg_ball = 0
var pg_pad1 = 0
var pg_pad2 = 0
var pg_m1 = 0
var pg_m2 = 0
var pg_msg = 0
var pg_H = []
var pg_A = []

def pg_reg(o, acc)
    if o > 0
        pg_H.push(o)
        pg_A.push(acc)
    end
end

def pg_accion(h)
    var i = 0
    while i < size(pg_H)
        if h == pg_H[i] return pg_A[i] end
        i = i + 1
    end
    return ""
end

def pg_centro(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    return l
end

def pg_act()
    global.lv_set_pos(pg_ball, pg_bx, pg_by)
    global.lv_set_pos(pg_pad1, pg_P1X, pg_p1)
    global.lv_set_pos(pg_pad2, pg_P2X, pg_p2)
    var tm1 = global.berry_itoa(pg_s1)
    var tm2 = global.berry_itoa(pg_s2)
    global.lv_label_set_text(pg_m1, tm1)
    global.lv_label_set_text(pg_m2, tm2)
end

def pg_nueva_pelota(derecha)
    pg_bx = (pg_CW - pg_BW) / 2
    pg_by = 150
    if derecha == 1 pg_bdx = 3 else pg_bdx = -3 end
    pg_bdy = 2
end

def pg_mover(delta)
    if pg_fin == 1 return end
    pg_p1 = pg_p1 + delta
    if pg_p1 < 2 pg_p1 = 2 end
    if pg_p1 > pg_CH - pg_PH - 2 pg_p1 = pg_CH - pg_PH - 2 end
    pg_act()
end

def pg_paso()
    if pg_fin == 1 return end
    pg_bx = pg_bx + pg_bdx
    pg_by = pg_by + pg_bdy

    # paredes arriba/abajo
    if pg_by < 2
        pg_by = 2
        pg_bdy = -pg_bdy
    end
    if pg_by > pg_CH - pg_BW - 2
        pg_by = pg_CH - pg_BW - 2
        pg_bdy = -pg_bdy
    end

    # pala izquierda (blanca)
    if pg_bdx < 0 && pg_bx >= pg_P1X - pg_BW && pg_bx <= pg_P1X + pg_PW &&
       pg_by + pg_BW >= pg_p1 && pg_by <= pg_p1 + pg_PH
        pg_bdx = -pg_bdx
        pg_bx = pg_P1X + pg_PW + 1
        var centro = pg_p1 + pg_PH / 2
        pg_bdy = (pg_by + pg_BW / 2 - centro) / 4
        if pg_bdy == 0 pg_bdy = 1 end
    end

    # pala derecha (verde)
    if pg_bdx > 0 && pg_bx >= pg_P2X - pg_BW && pg_bx <= pg_P2X + pg_PW &&
       pg_by + pg_BW >= pg_p2 && pg_by <= pg_p2 + pg_PH
        pg_bdx = -pg_bdx
        pg_bx = pg_P2X - 1
        var centro = pg_p2 + pg_PH / 2
        pg_bdy = (pg_by + pg_BW / 2 - centro) / 4
        if pg_bdy == 0 pg_bdy = -1 end
    end

    # puntos: se pasa la pala
    if pg_bx < -pg_BW
        pg_s2 = pg_s2 + 1
        pg_nueva_pelota(1)
    end
    if pg_bx > pg_CW
        pg_s1 = pg_s1 + 1
        pg_nueva_pelota(0)
    end

    # primera a 11
    if pg_s1 >= pg_WIN || pg_s2 >= pg_WIN
        pg_fin = 1
        if pg_s1 >= pg_WIN
            global.lv_label_set_text(pg_msg, "GANASTE")
        else
            global.lv_label_set_text(pg_msg, "CPU GANA")
        end
        global.lv_label_set_color(pg_msg, pg_C_ACC2, global.LV_PART_MAIN)
    end

    # IA: sigue el centro de la pelota con zona muerta de 4 px
    var objetivo = pg_by + pg_BW / 2
    if pg_p2 + pg_PH / 2 < objetivo - 4
        pg_p2 = pg_p2 + 3
    elif pg_p2 + pg_PH / 2 > objetivo + 4
        pg_p2 = pg_p2 - 3
    end
    if pg_p2 < 2 pg_p2 = 2 end
    if pg_p2 > pg_CH - pg_PH - 2 pg_p2 = pg_CH - pg_PH - 2 end

    pg_act()
end

def pg_boton(p, x, y, w, h, simbolo, acc)
    var b = global.lv_btn_create(p)
    uiutil.limpio(b)
    global.lv_set_pos(b, x, y)
    global.lv_set_size(b, w, h)
    global.lv_set_radius(b, 12, global.LV_PART_MAIN)
    global.lv_set_bg_color(b, pg_C_BTN_BG, global.LV_PART_MAIN)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(b, pg_C_BTN_BD, global.LV_PART_MAIN)
    var l = pg_centro(b, 0, 0, w, global.berry_symbol(simbolo),
                      global.LV_FONT_MONTSERRAT_18, pg_C_TEXT)
    pg_reg(b, acc)
    pg_reg(l, acc)
end

pg_pong.setup = def (root)
    pg_H = []
    pg_A = []
    pg_p1 = 90
    pg_p2 = 150
    pg_s1 = 0
    pg_s2 = 0
    pg_fin = 0
    pg_nueva_pelota(1)
    pg_ultimo = global.berry_millis()

    # degradado radial: centro claro, borde oscuro (aproximado por bandas)
    uiutil.caja(root, 0, 0, 320, 480, pg_C_BG_TOP)
    uiutil.caja(root, 0, 240, 320, 240, pg_C_BG_BOT)

    # barra 34 px: "Pong" | "Primero a 11"
    var bar = uiutil.caja(root, 0, 0, 320, 34, pg_C_BG_BOT)
    global.lv_set_bg_opa(bar, 128, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, pg_C_BAR_BD, global.LV_PART_MAIN)
    uiutil.lbl(bar, 10, 0, "Pong", global.LV_FONT_MONTSERRAT_14, pg_C_TEXT)
    uiutil.lbl(bar, 208, 2, "Primero a 11", global.LV_FONT_UNSCII_8, pg_C_MUTED)

    # marcador: separador azul con opacidad (aproximado con tono mas tenue)
    pg_m1 = uiutil.lbl(root, 110, 38, "0", global.LV_FONT_MONTSERRAT_26, pg_C_TEXT)
    uiutil.lbl(root, 152, 44, ":", global.LV_FONT_MONTSERRAT_18, pg_C_ACC)
    pg_m2 = uiutil.lbl(root, 172, 38, "0", global.LV_FONT_MONTSERRAT_26, pg_C_TEXT)
    uiutil.lbl(root, 120, 82, "TU", global.LV_FONT_UNSCII_8, pg_C_MUTED)
    uiutil.lbl(root, 190, 82, "CPU", global.LV_FONT_UNSCII_8, pg_C_MUTED)

    # cancha con borde y fondo translucido
    var court = uiutil.caja(root, pg_PX, pg_PY, pg_CW, pg_CH, pg_C_COURT_BG)
    global.lv_set_radius(court, 14, global.LV_PART_MAIN)
    global.lv_set_border_width(court, 2, global.LV_PART_MAIN)
    global.lv_set_border_color(court, pg_C_COURT_BD, global.LV_PART_MAIN)

    # red discontinua: 8 px de linea, 8 px de hueco
    var y = 10
    while y < pg_CH - 10
        var seg = uiutil.caja(court, pg_CW / 2 - 1, y, 2, 8, pg_C_NET)
        global.lv_set_bg_opa(seg, 153, global.LV_PART_MAIN)
        y = y + 16
    end

    # palas y pelota
    pg_pad1 = uiutil.caja(court, pg_P1X, pg_p1, pg_PW, pg_PH, pg_C_TEXT)
    global.lv_set_radius(pg_pad1, 4, global.LV_PART_MAIN)
    pg_pad2 = uiutil.caja(court, pg_P2X, pg_p2, pg_PW, pg_PH, pg_C_ACC2)
    global.lv_set_radius(pg_pad2, 4, global.LV_PART_MAIN)
    pg_ball = uiutil.caja(court, pg_bx, pg_by, pg_BW, pg_BW, 0xffffff)
    global.lv_set_radius(pg_ball, 6, global.LV_PART_MAIN)
    pg_msg = uiutil.lbl(court, 60, pg_CH / 2 - 12, "",
                        global.LV_FONT_MONTSERRAT_18, pg_C_ACC2)

    # controles: dos botones con los símbolos reales de LVGL
    var ctr = uiutil.caja(root, 14, 416, 292, 64, 0x000000)
    global.lv_set_bg_opa(ctr, 0, global.LV_PART_MAIN)
    pg_boton(ctr, 0, 8, 141, 48, "up", "up")
    pg_boton(ctr, 151, 8, 141, 48, "down", "down")

    pg_act()
end

pg_pong.tick = def (h)
    if h == 0
        var ahora = global.berry_millis()
        if ahora - pg_ultimo < 25 return end
        pg_ultimo = ahora
        pg_paso()
        return
    end
    var acc = pg_accion(h)
    if acc == "up"
        pg_mover(-10)
    elif acc == "down"
        pg_mover(10)
    end
end

pg_pong.destroy = def ()
    pg_p1 = 90
    pg_p2 = 150
    pg_s1 = 0
    pg_s2 = 0
    pg_fin = 0
    pg_bdx = 3
    pg_bdy = 2
    pg_H = []
    pg_A = []
    pg_ball = 0
    pg_pad1 = 0
    pg_pad2 = 0
    pg_m1 = 0
    pg_m2 = 0
    pg_msg = 0
end

return pg_pong
