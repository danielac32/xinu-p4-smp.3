# Camara.be — replica de app_camara.c: visor, rejilla, pastillas y obturador.
import global
import uiutil

Camara = module("Camara")

var cam_C_NEGRO = 0x000000
var cam_C_CIELO = 0x4b5563
var cam_C_GRIS1 = 0x1f2937
var cam_C_GRIS2 = 0x334155
var cam_C_VERDE1 = 0x14532d
var cam_C_VERDE2 = 0x166534
var cam_C_SOL = 0xfde68a
var cam_C_EDIFICIO = 0x475569
var cam_C_REJILLA = 0x35404f
var cam_C_FOCO = 0xfacc15
var cam_C_PIL = 0x3a3a3a
var cam_C_TEXTO = 0xffffff
var cam_C_MUTED = 0xcbd5e1
var cam_C_NARAN = 0xfde68a
var cam_C_MINI1 = 0x60a5fa
var cam_C_MINI2 = 0x34d399
var cam_C_GRIS = 0x2a2a2a

var cam_modo = 1
var cam_zoom = 0
var cam_tm = 0
var cam_set_ = 0
var cam_front = 0
var cam_fotos = 0
var cam_flash_until = 0
var cam_modos = []
var cam_techo = []
var cam_pill_zoom = 0
var cam_pill_auto = 0
var cam_zoom_l = 0
var cam_tm_l = 0
var cam_set_l = 0
var cam_sol = 0
var cam_edificio = 0
var cam_flash = 0
var cam_hbtn = []
var cam_hacc = []

def cam_reg(h, acc)
    cam_hbtn.push(h)
    cam_hacc.push(acc)
end

def cam_foto()
    cam_fotos = cam_fotos + 1
    global.lv_clear_flag(cam_flash, global.LV_FLAG_HIDDEN)
    cam_flash_until = global.berry_millis() + 180
    global.lv_label_set_text(cam_pill_zoom, global.berry_itoa(cam_fotos + 11) + " MP - 4:3")
    global.lv_label_set_text(cam_pill_auto, "OK " + global.berry_itoa(cam_fotos))
end

def cam_elegir_modo(m)
    cam_modo = m
    var i = 0
    while i < 4
        global.lv_label_set_color(cam_modos[i], i == m ? cam_C_NARAN : cam_C_MUTED, global.LV_PART_MAIN)
        i = i + 1
    end
    var n = ["VIDEO", "FOTO", "RETR", "PRO"]
    global.lv_label_set_text(cam_pill_auto, n[m])
end

def cam_lado(op)
    if op == 0
        cam_zoom = (cam_zoom + 1) % 3
        var z = ["1x", "2x", "4x"]
        global.lv_label_set_text(cam_zoom_l, z[cam_zoom])
        global.lv_label_set_text(cam_pill_auto, z[cam_zoom])
    elif op == 1
        cam_tm = cam_tm == 0 ? 1 : 0
        global.lv_label_set_text(cam_tm_l, cam_tm == 1 ? "3s" : "TMR")
    else
        cam_set_ = cam_set_ == 0 ? 1 : 0
        global.lv_label_set_text(cam_set_l, cam_set_ == 1 ? "ON" : "SET")
    end
end

def cam_invertir()
    cam_front = cam_front == 0 ? 1 : 0
    var solx = cam_front == 1 ? 30 : 234
    var casax = cam_front == 1 ? 180 : 20
    global.lv_set_pos(cam_sol, solx, 70)
    global.lv_set_pos(cam_edificio, casax, 250)
    var i = 0
    while i < 10
        global.lv_set_pos(cam_techo[i], casax + 50 - (i + 1) * 3, 200 + i * 5)
        i = i + 1
    end
    global.lv_label_set_text(cam_pill_auto, cam_front == 1 ? "FRONT" : "BACK")
end

Camara.setup = def (root)
    cam_hbtn.resize(0)
    cam_hacc.resize(0)
    cam_modos.resize(4)
    cam_techo.resize(10)

    uiutil.fondo(root, cam_C_NEGRO)
    var franjas = [cam_C_CIELO, cam_C_GRIS1, cam_C_GRIS2, cam_C_VERDE1, cam_C_VERDE2]
    var alturas = [100, 90, 60, 100, 130]
    var y = 0
    var i = 0
    while i < 5
        uiutil.caja(root, 0, y, 320, alturas[i], franjas[i])
        y = y + alturas[i]
        i = i + 1
    end

    var brillo = uiutil.caja(root, 190, 100, 90, 90, 0xffffff)
    global.lv_set_radius(brillo, 45, global.LV_PART_MAIN)
    global.lv_set_bg_opa(brillo, 26, global.LV_PART_MAIN)

    var halo = uiutil.caja(root, 222, 58, 60, 60, cam_C_SOL)
    global.lv_set_radius(halo, 30, global.LV_PART_MAIN)
    global.lv_set_bg_opa(halo, 51, global.LV_PART_MAIN)
    cam_sol = uiutil.caja(root, 234, 70, 36, 36, cam_C_SOL)
    global.lv_set_radius(cam_sol, 18, global.LV_PART_MAIN)

    cam_edificio = uiutil.caja(root, 20, 250, 120, 80, cam_C_EDIFICIO)
    global.lv_set_radius(cam_edificio, 8, global.LV_PART_MAIN)
    global.lv_set_bg_opa(cam_edificio, 178, global.LV_PART_MAIN)
    i = 0
    while i < 10
        cam_techo[i] = uiutil.caja(root, 20 + 50 - (i + 1) * 3, 200 + i * 5,
                                   (i + 1) * 6, 5, cam_C_EDIFICIO)
        global.lv_set_bg_opa(cam_techo[i], 178, global.LV_PART_MAIN)
        i = i + 1
    end

    i = 1
    while i < 3
        uiutil.caja(root, 106 * i, 44, 1, 326, cam_C_REJILLA)
        uiutil.caja(root, 0, 44 + 108 * i, 320, 1, cam_C_REJILLA)
        i = i + 1
    end
    var foco = uiutil.caja(root, 120, 170, 80, 80, cam_C_NEGRO)
    global.lv_set_bg_opa(foco, 0, global.LV_PART_MAIN)
    global.lv_set_radius(foco, 4, global.LV_PART_MAIN)
    global.lv_set_border_width(foco, 2, global.LV_PART_MAIN)
    global.lv_set_border_color(foco, cam_C_FOCO, global.LV_PART_MAIN)

    var top = uiutil.caja(root, 0, 0, 320, 44, cam_C_NEGRO)
    global.lv_set_bg_opa(top, 102, global.LV_PART_MAIN)
    var hdr = uiutil.caja(root, 10, 10, 44, 22, cam_C_PIL)
    global.lv_set_radius(hdr, 11, global.LV_PART_MAIN)
    global.lv_set_bg_opa(hdr, 178, global.LV_PART_MAIN)
    uiutil.lbl(hdr, 12, 5, "HDR", global.LV_FONT_UNSCII_8, cam_C_TEXTO)
    var res = uiutil.caja(root, 64, 10, 106, 22, cam_C_PIL)
    global.lv_set_radius(res, 11, global.LV_PART_MAIN)
    global.lv_set_bg_opa(res, 178, global.LV_PART_MAIN)
    cam_pill_zoom = uiutil.lbl(res, 8, 5, "12 MP - 4:3", global.LV_FONT_UNSCII_8, cam_C_TEXTO)
    var aut = uiutil.caja(root, 250, 10, 60, 22, cam_C_PIL)
    global.lv_set_radius(aut, 11, global.LV_PART_MAIN)
    global.lv_set_bg_opa(aut, 178, global.LV_PART_MAIN)
    cam_pill_auto = uiutil.lbl(aut, 9, 5, "AUTO", global.LV_FONT_UNSCII_8, cam_C_TEXTO)

    var lado_txt = ["1x", "TMR", "SET"]
    i = 0
    while i < 3
        var b = global.lv_btn_create(root)
        global.lv_remove_style_all(b)
        global.lv_clear_flag(b, global.LV_FLAG_SCROLLABLE)
        global.lv_add_flag(b, global.LV_FLAG_EVENT_BUBBLE)
        global.lv_set_pos(b, 282, 120 + i * 38)
        global.lv_set_size(b, 30, 30)
        global.lv_set_pad_all(b, 0, global.LV_PART_MAIN)
        global.lv_set_radius(b, 15, global.LV_PART_MAIN)
        global.lv_set_bg_color(b, cam_C_NEGRO, global.LV_PART_MAIN)
        global.lv_set_bg_opa(b, 102, global.LV_PART_MAIN)
        var l = global.lv_label_create(b)
        global.lv_remove_style_all(l)
        global.lv_clear_flag(l, global.LV_FLAG_SCROLLABLE)
        global.lv_add_flag(l, global.LV_FLAG_EVENT_BUBBLE)
        global.lv_label_set_font(l, global.LV_FONT_UNSCII_8)
        global.lv_label_set_color(l, cam_C_TEXTO, global.LV_PART_MAIN)
        global.lv_label_set_text(l, lado_txt[i])
        global.lv_set_align(l, global.LV_ALIGN_CENTER)
        cam_reg(b, i + 1)
        cam_reg(l, i + 1)
        if i == 0 cam_zoom_l = l end
        if i == 1 cam_tm_l = l end
        if i == 2 cam_set_l = l end
        i = i + 1
    end

    var b1 = uiutil.caja(root, 0, 370, 320, 40, cam_C_NEGRO)
    global.lv_set_bg_opa(b1, 102, global.LV_PART_MAIN)
    var b2 = uiutil.caja(root, 0, 410, 320, 40, cam_C_NEGRO)
    global.lv_set_bg_opa(b2, 178, global.LV_PART_MAIN)
    var b3 = uiutil.caja(root, 0, 450, 320, 30, cam_C_NEGRO)
    global.lv_set_bg_opa(b3, 204, global.LV_PART_MAIN)

    var nombres = ["VIDEO", "FOTO", "RETRATO", "PRO"]
    var mx = [20, 104, 186, 278]
    i = 0
    while i < 4
        cam_modos[i] = uiutil.lbl(root, mx[i], 378, nombres[i],
                                  i == cam_modo ? cam_C_NARAN : cam_C_MUTED,
                                  global.LV_FONT_UNSCII_8)
        var dot = uiutil.caja(root, mx[i] - 4, 372, 44, 20, cam_C_NEGRO)
        global.lv_set_bg_opa(dot, 0, global.LV_PART_MAIN)
        cam_reg(dot, 4 + i)
        i = i + 1
    end

    var mini = uiutil.caja(root, 14, 400, 42, 42, cam_C_MINI1)
    global.lv_set_radius(mini, 10, global.LV_PART_MAIN)
    global.lv_set_border_width(mini, 2, global.LV_PART_MAIN)
    global.lv_set_border_color(mini, 0xe8f0fa, global.LV_PART_MAIN)
    cam_reg(mini, 8)

    var sh = global.lv_btn_create(root)
    global.lv_remove_style_all(sh)
    global.lv_clear_flag(sh, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(sh, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_set_pos(sh, 128, 394)
    global.lv_set_size(sh, 64, 64)
    global.lv_set_pad_all(sh, 0, global.LV_PART_MAIN)
    global.lv_set_radius(sh, 32, global.LV_PART_MAIN)
    global.lv_set_bg_opa(sh, 0, global.LV_PART_MAIN)
    global.lv_set_border_width(sh, 4, global.LV_PART_MAIN)
    global.lv_set_border_color(sh, 0xffffff, global.LV_PART_MAIN)
    var shc = uiutil.caja(sh, 5, 5, 50, 50, 0xffffff)
    global.lv_set_radius(shc, 25, global.LV_PART_MAIN)
    cam_reg(sh, 0)
    cam_reg(shc, 0)

    var sw = global.lv_btn_create(root)
    global.lv_remove_style_all(sw)
    global.lv_clear_flag(sw, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(sw, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_set_pos(sw, 264, 400)
    global.lv_set_size(sw, 42, 42)
    global.lv_set_pad_all(sw, 0, global.LV_PART_MAIN)
    global.lv_set_radius(sw, 21, global.LV_PART_MAIN)
    global.lv_set_bg_color(sw, cam_C_GRIS, global.LV_PART_MAIN)
    global.lv_set_bg_opa(sw, 178, global.LV_PART_MAIN)
    var lsw = global.lv_label_create(sw)
    global.lv_remove_style_all(lsw)
    global.lv_clear_flag(lsw, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(lsw, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_label_set_font(lsw, global.LV_FONT_MONTSERRAT_18)
    global.lv_label_set_color(lsw, cam_C_TEXTO, global.LV_PART_MAIN)
    global.lv_label_set_text(lsw, global.berry_symbol("refresh"))
    global.lv_set_align(lsw, global.LV_ALIGN_CENTER)
    cam_reg(sw, 9)
    cam_reg(lsw, 9)

    cam_flash = uiutil.caja(root, 0, 0, 320, 480, 0xffffff)
    global.lv_set_bg_opa(cam_flash, 153, global.LV_PART_MAIN)
    global.lv_add_flag(cam_flash, global.LV_FLAG_HIDDEN)

    cam_modo = 1
    cam_zoom = 0
    cam_tm = 0
    cam_set_ = 0
    cam_front = 0
    cam_fotos = 0
    cam_flash_until = 0
    global.lv_label_set_text(cam_zoom_l, "1x")
    global.lv_label_set_text(cam_tm_l, "TMR")
    global.lv_label_set_text(cam_set_l, "SET")
    return sh
end

Camara.tick = def (h)
    if h == 0
        if cam_flash_until > 0 && global.berry_millis() >= cam_flash_until
            global.lv_add_flag(cam_flash, global.LV_FLAG_HIDDEN)
            cam_flash_until = 0
        end
        return
    end
    var i = 0
    while i < size(cam_hbtn)
        if h == cam_hbtn[i]
            var acc = cam_hacc[i]
            if acc == 0
                cam_foto()
            elif acc >= 1 && acc <= 3
                cam_lado(acc - 1)
            elif acc >= 4 && acc <= 7
                cam_elegir_modo(acc - 4)
            else
                cam_invertir()
            end
            return
        end
        i = i + 1
    end
end

Camara.destroy = def ()
    cam_modo = 1
    cam_zoom = 0
    cam_tm = 0
    cam_set_ = 0
    cam_front = 0
    cam_fotos = 0
    cam_flash_until = 0
end

return Camara
