# App2048.be — replica de app_2048.c: tablero 4x4, marcadores y D-pad.
import global
import uiutil

App2048 = module("App2048")

var app2048_t = []
var app2048_ant = []
var app2048_cel = []
var app2048_etiq = []
var app2048_hbtn = []
var app2048_hacc = []
var app2048_pts_l = 0
var app2048_best_l = 0
var app2048_msg = 0
var app2048_pts = 8640
var app2048_best = 12480
var app2048_ant_pts = 0
var app2048_hay_ant = 0
var app2048_semilla = 7

def app2048_tres(n)
    if n < 10 return "00" + global.berry_itoa(n) end
    if n < 100 return "0" + global.berry_itoa(n) end
    return global.berry_itoa(n)
end

def app2048_numero(n)
    if n >= 1000
        return global.berry_itoa(n / 1000) + "," + app2048_tres(n % 1000)
    end
    return global.berry_itoa(n)
end

def app2048_color(v)
    if v == 2 return 0x334155 end
    if v == 4 return 0x475569 end
    if v == 8 return 0xfb923c end
    if v == 16 return 0xf97316 end
    if v == 32 return 0xef4444 end
    if v == 64 return 0xdc2626 end
    if v == 128 return 0xfacc15 end
    if v == 256 return 0xeab308 end
    if v == 512 return 0x84cc16 end
    if v == 1024 return 0x22c55e end
    return 0x4da3ff
end

def app2048_color_texto(v)
    if v == 2 return 0xe2e8f0 end
    if v >= 128 && v <= 512 return 0x3b2f00 end
    if v == 1024 || v >= 2048 return 0x0b1220 end
    return 0xffffff
end

def app2048_pintar()
    var i = 0
    while i < 16
        var v = app2048_t[i]
        global.lv_set_bg_color(app2048_cel[i], v == 0 ? 0x222e45 : app2048_color(v), global.LV_PART_MAIN)
        if v == 0
            global.lv_label_set_text(app2048_etiq[i], "")
        else
            global.lv_label_set_text(app2048_etiq[i], global.berry_itoa(v))
            global.lv_label_set_font(app2048_etiq[i], v >= 128 ? global.LV_FONT_MONTSERRAT_14 : global.LV_FONT_MONTSERRAT_18)
            global.lv_label_set_color(app2048_etiq[i], app2048_color_texto(v), global.LV_PART_MAIN)
        end
        i = i + 1
    end
    global.lv_label_set_text(app2048_pts_l, app2048_numero(app2048_pts))
    global.lv_label_set_text(app2048_best_l, app2048_numero(app2048_best))
end

def app2048_nuevo_tile()
    var libres = []
    var i = 0
    while i < 16
        if app2048_t[i] == 0 libres.push(i) end
        i = i + 1
    end
    if size(libres) == 0 return end
    app2048_semilla = (app2048_semilla * 37 + 13) % 1000003
    var k = libres[app2048_semilla % size(libres)]
    app2048_t[k] = app2048_semilla % 10 == 0 ? 4 : 2
end

def app2048_comprimir(v)
    var tmp = []
    var i = 0
    while i < 4
        if v[i] != 0 tmp.push(v[i]) end
        i = i + 1
    end
    var pts = 0
    i = 0
    while i + 1 < size(tmp)
        if tmp[i] == tmp[i + 1]
            tmp[i] = tmp[i] * 2
            pts = pts + tmp[i]
            tmp.remove(i + 1)
        end
        i = i + 1
    end
    i = 0
    while i < 4
        v[i] = i < size(tmp) ? tmp[i] : 0
        i = i + 1
    end
    return pts
end

def app2048_mover(dir)
    var i = 0
    while i < 16
        app2048_ant[i] = app2048_t[i]
        i = i + 1
    end
    app2048_ant_pts = app2048_pts
    app2048_hay_ant = 1
    var pts = 0
    i = 0
    while i < 4
        var v = []
        var j = 0
        while j < 4
            if dir < 2
                v.push(app2048_t[j * 4 + i])
            else
                v.push(app2048_t[i * 4 + j])
            end
            j = j + 1
        end
        pts = pts + app2048_comprimir(v)
        if dir == 1 || dir == 3
            var inv = []
            j = 3
            while j >= 0
                inv.push(v[j])
                j = j - 1
            end
            v = inv
        end
        j = 0
        while j < 4
            if dir < 2
                app2048_t[j * 4 + i] = v[j]
            else
                app2048_t[i * 4 + j] = v[j]
            end
            j = j + 1
        end
        i = i + 1
    end
    i = 0
    var igual = 1
    while i < 16
        if app2048_t[i] != app2048_ant[i] igual = 0 end
        i = i + 1
    end
    if igual == 1
        app2048_hay_ant = 0
        return
    end
    app2048_pts = app2048_pts + pts
    if app2048_pts > app2048_best app2048_best = app2048_pts end
    app2048_nuevo_tile()
    if app2048_pts >= 2048
        global.lv_label_set_text(app2048_msg, "2048! Sigue sumando fichas")
    end
    app2048_pintar()
end

def app2048_boton(p, x, y, w, h, txt, fuente, bg, bd, fg, radio, acc)
    var b = global.lv_btn_create(p)
    global.lv_remove_style_all(b)
    global.lv_clear_flag(b, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(b, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_set_pos(b, x, y)
    global.lv_set_size(b, w, h)
    global.lv_set_pad_all(b, 0, global.LV_PART_MAIN)
    global.lv_set_radius(b, radio, global.LV_PART_MAIN)
    global.lv_set_bg_color(b, bg, global.LV_PART_MAIN)
    global.lv_set_bg_opa(b, 255, global.LV_PART_MAIN)
    global.lv_set_border_color(b, bd, global.LV_PART_MAIN)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    var l = global.lv_label_create(b)
    global.lv_remove_style_all(l)
    global.lv_clear_flag(l, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(l, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_label_set_font(l, fuente)
    global.lv_label_set_color(l, fg, global.LV_PART_MAIN)
    global.lv_label_set_text(l, txt)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    app2048_hbtn.push(b)
    app2048_hacc.push(acc)
    app2048_hbtn.push(l)
    app2048_hacc.push(acc)
    return b
end

App2048.setup = def (root)
    app2048_hbtn.resize(0)
    app2048_hacc.resize(0)
    app2048_t.resize(16)
    app2048_ant.resize(16)
    app2048_cel.resize(16)
    app2048_etiq.resize(16)

    uiutil.fondo(root, 0x121b2f)
    uiutil.caja(root, 0, 160, 320, 160, 0x101827)
    uiutil.caja(root, 0, 320, 320, 160, 0x0b1220)

    var bar = uiutil.caja(root, 0, 0, 320, 34, 0x0b1220)
    uiutil.caja(root, 0, 33, 320, 1, 0x2a3444)
    uiutil.lbl(bar, 10, 8, "2048", global.LV_FONT_MONTSERRAT_14, 0xeaf2ff)
    uiutil.lbl(bar, 202, 10, "Desliza para combinar", global.LV_FONT_UNSCII_8, 0x9fb3d1)

    uiutil.lbl(root, 14, 42, "2048", global.LV_FONT_MONTSERRAT_26, 0xfacc15)
    uiutil.lbl(root, 14, 78, "Une fichas iguales", global.LV_FONT_UNSCII_8, 0x9fb3d1)

    var pts = uiutil.caja(root, 158, 44, 72, 40, 0x1e293b)
    global.lv_set_radius(pts, 10, global.LV_PART_MAIN)
    global.lv_set_border_color(pts, 0x2b3548, global.LV_PART_MAIN)
    global.lv_set_border_width(pts, 1, global.LV_PART_MAIN)
    uiutil.lbl(pts, 8, 4, "PUNTOS", global.LV_FONT_UNSCII_8, 0x9fb3d1)
    var best = uiutil.caja(root, 238, 44, 72, 40, 0x1e293b)
    global.lv_set_radius(best, 10, global.LV_PART_MAIN)
    global.lv_set_border_color(best, 0x2b3548, global.LV_PART_MAIN)
    global.lv_set_border_width(best, 1, global.LV_PART_MAIN)
    uiutil.lbl(best, 8, 4, "MEJOR", global.LV_FONT_UNSCII_8, 0x9fb3d1)

    app2048_pts_l = uiutil.lbl(root, 166, 64, "", global.LV_FONT_MONTSERRAT_14, 0xeaf2ff)
    app2048_best_l = uiutil.lbl(root, 246, 64, "", global.LV_FONT_MONTSERRAT_14, 0xeaf2ff)
    app2048_msg = uiutil.lbl(root, 14, 98, "Sigue asi! Estas a una combinacion del 2048",
                             global.LV_FONT_MONTSERRAT_14, 0x9fb3d1)

    var board = uiutil.caja(root, 14, 118, 292, 292, 0x1b2740)
    global.lv_set_radius(board, 14, global.LV_PART_MAIN)
    var i = 0
    while i < 16
        var q = uiutil.caja(board, 8 + (i % 4) * 71, 8 + (i / 4) * 71, 63, 63, 0x222e45)
        global.lv_set_radius(q, 10, global.LV_PART_MAIN)
        var l = global.lv_label_create(q)
        global.lv_remove_style_all(l)
        global.lv_clear_flag(l, global.LV_FLAG_SCROLLABLE)
        global.lv_add_flag(l, global.LV_FLAG_EVENT_BUBBLE)
        global.lv_label_set_font(l, global.LV_FONT_MONTSERRAT_18)
        global.lv_label_set_text(l, "")
        global.lv_set_align(l, global.LV_ALIGN_CENTER)
        app2048_cel[i] = q
        app2048_etiq[i] = l
        i = i + 1
    end

    var dpos = [100, 134, 168, 202]
    var dtxt = ["<", "^", "v", ">"]
    i = 0
    while i < 4
        app2048_boton(root, dpos[i], 414, 30, 22, dtxt[i], global.LV_FONT_UNSCII_8,
                      0x202b3d, 0x2a3649, 0xeaf2ff, 12, i)
        i = i + 1
    end
    app2048_boton(root, 14, 440, 142, 36, "Nueva partida", global.LV_FONT_MONTSERRAT_14,
                  0x3a3218, 0x6b5c22, 0xfde68a, 12, 4)
    app2048_boton(root, 164, 440, 142, 36, "Deshacer", global.LV_FONT_MONTSERRAT_14,
                  0x202b3d, 0x2a3649, 0xeaf2ff, 12, 5)

    app2048_t = [2, 0, 4, 8, 0, 16, 32, 4, 2, 64, 128, 16, 4, 256, 512, 1024]
    app2048_pts = 8640
    app2048_best = 12480
    app2048_hay_ant = 0
    app2048_pintar()
    return root
end

App2048.tick = def (h)
    if h == 0 return end
    var i = 0
    while i < size(app2048_hbtn)
        if h == app2048_hbtn[i]
            var acc = app2048_hacc[i]
            if acc < 4
                app2048_mover(acc)
            elif acc == 4
                var j = 0
                while j < 16
                    app2048_t[j] = 0
                    j = j + 1
                end
                app2048_pts = 0
                app2048_hay_ant = 0
                global.lv_label_set_text(app2048_msg, "Sigue asi! Estas a una combinacion del 2048")
                app2048_nuevo_tile()
                app2048_nuevo_tile()
                app2048_pintar()
            elif app2048_hay_ant == 1
                j = 0
                while j < 16
                    app2048_t[j] = app2048_ant[j]
                    j = j + 1
                end
                app2048_pts = app2048_ant_pts
                app2048_hay_ant = 0
                app2048_pintar()
            end
            return
        end
        i = i + 1
    end
end

App2048.destroy = def ()
    app2048_pts = 8640
    app2048_best = 12480
    app2048_hay_ant = 0
    app2048_semilla = 7
end

return App2048
