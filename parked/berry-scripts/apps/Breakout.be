# Breakout.be — replica de app_breakout.c: HUD, campo, ladrillos, pelota y paleta.
import global
import uiutil

Breakout = module("Breakout")

var breakout_BG1 = 0x121b2f
var breakout_BG2 = 0x0b1220
var breakout_CARD_BG = 0x1a2433
var breakout_CARD_BD = 0x202b3a
var breakout_TEXTO = 0xeaf2ff
var breakout_MUTED = 0x9fb3d1
var breakout_VERDE = 0x6ee7b7
var breakout_GAME_BG = 0x08101d
var breakout_GAME_BD = 0x202b3a
var breakout_PAD1 = 0x4da3ff
var breakout_BLANCO = 0xffffff

var breakout_FIELD_W = 300
var breakout_FIELD_H = 348
var breakout_BW = 31
var breakout_BH = 14
var breakout_BGAP = 4
var breakout_BX0 = 12
var breakout_BY0 = 10
var breakout_PAD_W = 70
var breakout_PAD_H = 10
var breakout_PAD_Y = 322
var breakout_BALL_S = 10

var breakout_FILA_COL = [0xfb7185, 0xfb923c, 0xfacc15, 0x4ade80, 0x22d3ee, 0xa78bfa]
var breakout_PATRON = [
    [1, 1, 1, 1, 1, 1, 1, 1],
    [1, 1, 1, 1, 1, 1, 1, 1],
    [1, 1, 0, 1, 1, 0, 1, 1],
    [1, 0, 0, 1, 1, 0, 0, 1],
    [1, 1, 0, 0, 0, 0, 1, 1],
    [1, 0, 0, 0, 0, 0, 0, 1]
]

var breakout_bx = 145
var breakout_by = 250
var breakout_bdx = 2
var breakout_bdy = -2
var breakout_pal_x = 110
var breakout_pts = 0
var breakout_rec = 8120
var breakout_bloques = 0
var breakout_vidas = 3
var breakout_fin = 0
var breakout_ladrillos = []
var breakout_ball = 0
var breakout_pad = 0
var breakout_pts_l = 0
var breakout_rec_l = 0
var breakout_blo_l = 0
var breakout_vidas_l = 0
var breakout_msg = 0
var breakout_hbtn = []
var breakout_hacc = []

def breakout_hud()
    global.lv_label_set_text(breakout_pts_l, global.berry_itoa(breakout_pts))
    global.lv_label_set_text(breakout_rec_l, global.berry_itoa(breakout_rec))
    global.lv_label_set_text(breakout_blo_l, global.berry_itoa(breakout_bloques))
    global.lv_label_set_text(breakout_vidas_l, global.berry_itoa(breakout_vidas))
end

def breakout_nueva_pelota()
    breakout_bx = 145
    breakout_by = 250
    breakout_bdx = 2
    breakout_bdy = -2
end

def breakout_quedan()
    var n = 0
    var i = 0
    while i < 48
        var r = i / 8
        var c = i % 8
        if breakout_PATRON[r][c] == 1
            n = n + 1
        end
        i = i + 1
    end
    return n
end

def breakout_pintar()
    global.lv_set_pos(breakout_ball, breakout_bx, breakout_by)
    global.lv_set_pos(breakout_pad, breakout_pal_x, breakout_PAD_Y)
end

def breakout_zona(p, x, y, w, h, acc)
    var o = global.lv_obj_create(p)
    global.lv_remove_style_all(o)
    global.lv_clear_flag(o, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(o, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_set_pos(o, x, y)
    global.lv_set_size(o, w, h)
    global.lv_set_bg_color(o, breakout_GAME_BG, global.LV_PART_MAIN)
    global.lv_set_bg_opa(o, 0, global.LV_PART_MAIN)
    breakout_hbtn.push(o)
    breakout_hacc.push(acc)
    return o
end

Breakout.setup = def (root)
    breakout_hbtn.resize(0)
    breakout_hacc.resize(0)
    breakout_ladrillos.resize(48)

    uiutil.fondo(root, breakout_BG1)
    uiutil.caja(root, 0, 160, 320, 160, 0x101827)
    uiutil.caja(root, 0, 320, 320, 160, breakout_BG2)

    var bar = uiutil.caja(root, 0, 0, 320, 34, breakout_BG2)
    global.lv_set_bg_opa(bar, 128, global.LV_PART_MAIN)
    uiutil.caja(root, 0, 33, 320, 1, breakout_CARD_BD)
    uiutil.lbl(bar, 10, 0, "Breakout", global.LV_FONT_MONTSERRAT_14, breakout_TEXTO)
    uiutil.lbl(bar, 250, 2, "Nivel 3", global.LV_FONT_UNSCII_8, breakout_VERDE)

    var hudbox = uiutil.caja(root, 10, 38, 300, 44, breakout_BG1)
    global.lv_set_bg_opa(hudbox, 0, global.LV_PART_MAIN)
    var titulos = ["Puntuacion", "Record", "Bloques"]
    var i = 0
    while i < 3
        var card = uiutil.caja(hudbox, i * 102, 0, 94, 44, breakout_CARD_BG)
        global.lv_set_radius(card, 10, global.LV_PART_MAIN)
        global.lv_set_border_color(card, breakout_CARD_BD, global.LV_PART_MAIN)
        global.lv_set_border_width(card, 1, global.LV_PART_MAIN)
        uiutil.lbl(card, 0, 2, titulos[i], global.LV_FONT_UNSCII_8, breakout_MUTED)
        var val = uiutil.lbl(card, i == 1 ? 38 : 30, 18, "0",
                             global.LV_FONT_MONTSERRAT_14, breakout_TEXTO)
        if i == 0
            breakout_pts_l = val
        elif i == 1
            breakout_rec_l = val
        else
            breakout_blo_l = val
        end
        i = i + 1
    end

    var campo = uiutil.caja(root, 10, 88, breakout_FIELD_W, breakout_FIELD_H, breakout_GAME_BG)
    global.lv_set_radius(campo, 14, global.LV_PART_MAIN)
    global.lv_set_border_color(campo, breakout_GAME_BD, global.LV_PART_MAIN)
    global.lv_set_border_width(campo, 1, global.LV_PART_MAIN)
    breakout_vidas_l = uiutil.lbl(campo, breakout_FIELD_W - 46, 10, "3",
                                  global.LV_FONT_UNSCII_8, breakout_VERDE)

    i = 0
    while i < 48
        var r = i / 8
        var c = i % 8
        var b = uiutil.caja(campo, breakout_BX0 + c * (breakout_BW + breakout_BGAP),
                            breakout_BY0 + r * (breakout_BH + breakout_BGAP),
                            breakout_BW, breakout_BH, breakout_FILA_COL[r])
        global.lv_set_radius(b, 4, global.LV_PART_MAIN)
        if breakout_PATRON[r][c] == 0
            global.lv_add_flag(b, global.LV_FLAG_HIDDEN)
        end
        breakout_ladrillos[i] = b
        i = i + 1
    end

    breakout_ball = uiutil.caja(campo, breakout_bx, breakout_by, breakout_BALL_S, breakout_BALL_S, breakout_BLANCO)
    global.lv_set_radius(breakout_ball, 5, global.LV_PART_MAIN)
    breakout_pad = uiutil.caja(campo, breakout_pal_x, breakout_PAD_Y, breakout_PAD_W, breakout_PAD_H, breakout_PAD1)
    global.lv_set_radius(breakout_pad, 999, global.LV_PART_MAIN)
    breakout_msg = uiutil.lbl(campo, 88, breakout_FIELD_H / 2, "", global.LV_FONT_MONTSERRAT_18, breakout_VERDE)

    # El HTML mueve la paleta deslizando; el dashboard se queda los gestos,
    # asi que dos zonas transparentes (invisibles) hacen el mismo efecto.
    breakout_zona(campo, 0, 0, breakout_FIELD_W / 2, breakout_FIELD_H, 0)
    breakout_zona(campo, breakout_FIELD_W / 2, 0, breakout_FIELD_W / 2, breakout_FIELD_H, 1)

    var hint = uiutil.caja(root, 0, 446, 320, 34, breakout_BG2)
    global.lv_set_bg_opa(hint, 128, global.LV_PART_MAIN)
    uiutil.caja(root, 0, 446, 320, 1, breakout_CARD_BD)
    uiutil.lbl(hint, 36, 2, "Desliza para mover la paleta", global.LV_FONT_UNSCII_8, breakout_MUTED)

    breakout_pts = 0
    breakout_rec = 8120
    breakout_bloques = 0
    i = 0
    while i < 48
        breakout_bloques = breakout_bloques + breakout_PATRON[i / 8][i % 8]
        i = i + 1
    end
    breakout_vidas = 3
    breakout_fin = 0
    breakout_nueva_pelota()
    breakout_pal_x = 110
    breakout_hud()
    return campo
end

Breakout.tick = def (h)
    if h != 0
        var i = 0
        while i < size(breakout_hbtn)
            if h == breakout_hbtn[i]
                if breakout_hacc[i] == 0
                    breakout_pal_x = breakout_pal_x - 14
                    if breakout_pal_x < 0 breakout_pal_x = 0 end
                else
                    breakout_pal_x = breakout_pal_x + 14
                    if breakout_pal_x > breakout_FIELD_W - breakout_PAD_W
                        breakout_pal_x = breakout_FIELD_W - breakout_PAD_W
                    end
                end
                breakout_pintar()
                return
            end
            i = i + 1
        end
        return
    end
    if breakout_fin == 1 return end

    breakout_bx = breakout_bx + breakout_bdx
    breakout_by = breakout_by + breakout_bdy
    if breakout_bx < 0 || breakout_bx > breakout_FIELD_W - breakout_BALL_S
        breakout_bdx = -breakout_bdx
    end
    if breakout_by < 0 breakout_bdy = -breakout_bdy end

    if breakout_bdy > 0 && breakout_by + breakout_BALL_S >= breakout_PAD_Y &&
       breakout_by <= breakout_PAD_Y + breakout_PAD_H &&
       breakout_bx + breakout_BALL_S >= breakout_pal_x &&
       breakout_bx <= breakout_pal_x + breakout_PAD_W
        breakout_by = breakout_PAD_Y - breakout_BALL_S
        breakout_bdy = -breakout_bdy
    end

    var i = 0
    while i < 48
        var x = breakout_BX0 + (i % 8) * (breakout_BW + breakout_BGAP)
        var y = breakout_BY0 + (i / 8) * (breakout_BH + breakout_BGAP)
        if breakout_PATRON[i / 8][i % 8] == 1
            if breakout_bx + breakout_BALL_S >= x && breakout_bx <= x + breakout_BW &&
               breakout_by + breakout_BALL_S >= y && breakout_by <= y + breakout_BH
                global.lv_add_flag(breakout_ladrillos[i], global.LV_FLAG_HIDDEN)
                breakout_PATRON[i / 8][i % 8] = 0
                breakout_bdy = -breakout_bdy
                breakout_pts = breakout_pts + 10
                if breakout_pts > breakout_rec breakout_rec = breakout_pts end
                breakout_bloques = breakout_bloques - 1
                breakout_hud()
            end
        end
        i = i + 1
    end

    if breakout_quedan() == 0
        breakout_fin = 1
        global.lv_label_set_text(breakout_msg, "GANASTE!")
        global.lv_label_set_color(breakout_msg, breakout_VERDE, global.LV_PART_MAIN)
    end

    if breakout_by > breakout_FIELD_H
        breakout_vidas = breakout_vidas - 1
        if breakout_vidas <= 0
            breakout_fin = 1
            global.lv_label_set_text(breakout_msg, "GAME OVER")
            global.lv_label_set_color(breakout_msg, 0xfb7185, global.LV_PART_MAIN)
        else
            breakout_nueva_pelota()
        end
        breakout_hud()
    end
    breakout_pintar()
end

Breakout.destroy = def ()
    breakout_nueva_pelota()
    breakout_pal_x = 110
    breakout_pts = 0
    breakout_rec = 8120
    breakout_vidas = 3
    breakout_fin = 0
    var i = 0
    while i < 6
        var j = 0
        while j < 8
            breakout_PATRON[i][j] = 1
            j = j + 1
        end
        i = i + 1
    end
    i = 0
    breakout_bloques = 0
    while i < 48
        breakout_bloques = breakout_bloques + breakout_PATRON[i / 8][i % 8]
        i = i + 1
    end
end

return Breakout
