# FlappyBird.be — replica de app_flappy-bird.c: cielo, nubes, tuberias,
# pajaro, suelo y HUD. Un toque salta y reinicia; tick(0) mueve el mundo.
import global
import uiutil

FlappyBird = module("FlappyBird")

var flappybird_SKY1 = 0x38bdf8
var flappybird_SKY3 = 0xbae6fd
var flappybird_VERDE_SKY = 0x86efac
var flappybird_VERDE = 0x4ade80
var flappybird_PIPE1 = 0x16a34a
var flappybird_PIPE2 = 0x4ade80
var flappybird_PIPE_BD = 0x166534
var flappybird_CAP1 = 0x15803d
var flappybird_CAP2 = 0x4ade80
var flappybird_BIRD = 0xfacc15
var flappybird_BIRD_BD = 0xa16207
var flappybird_BEAK = 0xfb923c
var flappybird_EYE = 0x111111
var flappybird_WING = 0xfde68a
var flappybird_GROUND1 = 0xd97706
var flappybird_GROUND2 = 0x92400e
var flappybird_GRASS1 = 0x65a30d
var flappybird_GRASS2 = 0x84cc16
var flappybird_BLANCO = 0xffffff

var flappybird_SUELO_Y = 410
var flappybird_HUECO = 120
var flappybird_PIPE_W = 52
var flappybird_CAP_W = 60
var flappybird_CAP_H = 22
var flappybird_BIRD_X = 90
var flappybird_BIRD_W = 34
var flappybird_BIRD_H = 26
var flappybird_V_FLAP = 260
var flappybird_V_GRAV = 1000
var flappybird_VY_MAX = 420
var flappybird_VELO_PIPE = 105

var flappybird_y = 180
var flappybird_y_q = 720
var flappybird_vel = 0
var flappybird_tx = [170, 260]
var flappybird_tx_q = [680, 1040]
var flappybird_htop = [70, 120]
var flappybird_pasado = [0, 0]
var flappybird_pts = 0
var flappybird_best = 27
var flappybird_vivo = 0
var flappybird_ultimo = 0
var flappybird_semilla = 11
var flappybird_bird = 0
var flappybird_up = []
var flappybird_dn = []
var flappybird_capu = []
var flappybird_capd = []
var flappybird_score_l = 0
var flappybird_best_l = 0
var flappybird_mensaje = 0
var flappybird_hbtn = []

def flappybird_nuevo_tubo(i, x)
    flappybird_tx[i] = x
    flappybird_tx_q[i] = x * 4
    flappybird_semilla = (flappybird_semilla * 37 + 13) % 1000003
    flappybird_htop[i] = 70 + flappybird_semilla % 100
    flappybird_pasado[i] = 0
end

def flappybird_actualizar()
    global.lv_set_pos(flappybird_bird, flappybird_BIRD_X, flappybird_y)
    var i = 0
    while i < 2
        var ydn = flappybird_htop[i] + flappybird_HUECO
        var hdn = flappybird_SUELO_Y - ydn
        global.lv_set_pos(flappybird_up[i], flappybird_tx[i], 0)
        global.lv_set_size(flappybird_up[i], flappybird_PIPE_W, flappybird_htop[i])
        global.lv_set_pos(flappybird_capu[i], flappybird_tx[i] - 4, flappybird_htop[i] - flappybird_CAP_H + 2)
        global.lv_set_pos(flappybird_dn[i], flappybird_tx[i], ydn)
        global.lv_set_size(flappybird_dn[i], flappybird_PIPE_W, hdn)
        global.lv_set_pos(flappybird_capd[i], flappybird_tx[i] - 4, ydn - 2)
        i = i + 1
    end
    global.lv_label_set_text(flappybird_score_l, global.berry_itoa(flappybird_pts))
    global.lv_label_set_text(flappybird_best_l, global.berry_itoa(flappybird_best))
end

def flappybird_terminar()
    flappybird_vivo = 0
    global.lv_label_set_text(flappybird_mensaje, "FIN - TOCA PARA REINICIAR")
end

def flappybird_tocar()
    if flappybird_vivo == 0
        flappybird_vivo = 1
        flappybird_y = 180
        flappybird_y_q = 720
        flappybird_vel = 0
        flappybird_ultimo = global.berry_millis()
        flappybird_pts = 0
        flappybird_nuevo_tubo(0, 170)
        flappybird_nuevo_tubo(1, 260)
        global.lv_label_set_text(flappybird_mensaje, "TOCA PARA VOLAR")
    end
    flappybird_vel = -flappybird_V_FLAP
end

FlappyBird.setup = def (root)
    flappybird_hbtn.resize(0)
    flappybird_up.resize(2)
    flappybird_dn.resize(2)
    flappybird_capu.resize(2)
    flappybird_capd.resize(2)

    uiutil.fondo(root, flappybird_SKY1)
    uiutil.caja(root, 0, 96, 320, 96, 0x4aaee0)
    uiutil.caja(root, 0, 192, 320, 96, 0x5dbfe8)
    uiutil.caja(root, 0, 288, 320, 61, flappybird_VERDE_SKY)
    uiutil.caja(root, 0, 349, 320, 61, flappybird_VERDE)

    flappybird_score_l = uiutil.lbl(root, 12, 4, "0", global.LV_FONT_MONTSERRAT_26, flappybird_BLANCO)
    uiutil.lbl(root, 250, 6, "MEJOR", global.LV_FONT_UNSCII_8, flappybird_BLANCO)
    flappybird_best_l = uiutil.lbl(root, 272, 20, "27", global.LV_FONT_MONTSERRAT_14, flappybird_BLANCO)

    var n1 = uiutil.caja(root, 20, 50, 70, 22, flappybird_BLANCO)
    global.lv_set_radius(n1, 999, global.LV_PART_MAIN)
    global.lv_set_bg_opa(n1, 204, global.LV_PART_MAIN)
    var n1c = uiutil.caja(root, 30, 36, 34, 34, flappybird_BLANCO)
    global.lv_set_radius(n1c, 999, global.LV_PART_MAIN)
    global.lv_set_bg_opa(n1c, 204, global.LV_PART_MAIN)
    var n2 = uiutil.caja(root, 230, 90, 60, 18, flappybird_BLANCO)
    global.lv_set_radius(n2, 999, global.LV_PART_MAIN)
    global.lv_set_bg_opa(n2, 204, global.LV_PART_MAIN)
    var n2c = uiutil.caja(root, 262, 78, 28, 28, flappybird_BLANCO)
    global.lv_set_radius(n2c, 999, global.LV_PART_MAIN)
    global.lv_set_bg_opa(n2c, 204, global.LV_PART_MAIN)

    var i = 0
    while i < 2
        flappybird_up[i] = uiutil.caja(root, flappybird_tx[i], 0, flappybird_PIPE_W, flappybird_htop[i], flappybird_PIPE1)
        global.lv_set_border_color(flappybird_up[i], flappybird_PIPE_BD, global.LV_PART_MAIN)
        global.lv_set_border_width(flappybird_up[i], 2, global.LV_PART_MAIN)
        global.lv_set_radius(flappybird_up[i], 4, global.LV_PART_MAIN)

        flappybird_dn[i] = uiutil.caja(root, flappybird_tx[i], flappybird_htop[i] + flappybird_HUECO,
                                       flappybird_PIPE_W, 200, flappybird_PIPE1)
        global.lv_set_border_color(flappybird_dn[i], flappybird_PIPE_BD, global.LV_PART_MAIN)
        global.lv_set_border_width(flappybird_dn[i], 2, global.LV_PART_MAIN)
        global.lv_set_radius(flappybird_dn[i], 4, global.LV_PART_MAIN)

        flappybird_capu[i] = uiutil.caja(root, flappybird_tx[i] - 4, flappybird_htop[i] - flappybird_CAP_H + 2,
                                         flappybird_CAP_W, flappybird_CAP_H, flappybird_CAP1)
        global.lv_set_border_color(flappybird_capu[i], flappybird_PIPE_BD, global.LV_PART_MAIN)
        global.lv_set_border_width(flappybird_capu[i], 2, global.LV_PART_MAIN)
        global.lv_set_radius(flappybird_capu[i], 5, global.LV_PART_MAIN)

        flappybird_capd[i] = uiutil.caja(root, flappybird_tx[i] - 4,
                                         flappybird_htop[i] + flappybird_HUECO - 2,
                                         flappybird_CAP_W, flappybird_CAP_H, flappybird_CAP1)
        global.lv_set_border_color(flappybird_capd[i], flappybird_PIPE_BD, global.LV_PART_MAIN)
        global.lv_set_border_width(flappybird_capd[i], 2, global.LV_PART_MAIN)
        global.lv_set_radius(flappybird_capd[i], 5, global.LV_PART_MAIN)
        i = i + 1
    end

    flappybird_bird = uiutil.caja(root, flappybird_BIRD_X, flappybird_y,
                                  flappybird_BIRD_W, flappybird_BIRD_H, flappybird_BIRD)
    global.lv_set_radius(flappybird_bird, 12, global.LV_PART_MAIN)
    global.lv_set_border_color(flappybird_bird, flappybird_BIRD_BD, global.LV_PART_MAIN)
    global.lv_set_border_width(flappybird_bird, 2, global.LV_PART_MAIN)
    var pico = uiutil.caja(flappybird_bird, flappybird_BIRD_W - 8, 10, 10, 8, flappybird_BEAK)
    global.lv_set_radius(pico, 4, global.LV_PART_MAIN)
    global.lv_set_border_color(pico, flappybird_BIRD_BD, global.LV_PART_MAIN)
    global.lv_set_border_width(pico, 2, global.LV_PART_MAIN)
    var ojo = uiutil.caja(flappybird_bird, flappybird_BIRD_W - 13, 5, 6, 6, flappybird_EYE)
    global.lv_set_radius(ojo, 3, global.LV_PART_MAIN)
    var ala = uiutil.caja(flappybird_bird, 6, 12, 14, 10, flappybird_WING)
    global.lv_set_radius(ala, 5, global.LV_PART_MAIN)
    global.lv_set_border_color(ala, flappybird_BIRD_BD, global.LV_PART_MAIN)
    global.lv_set_border_width(ala, 1, global.LV_PART_MAIN)

    var suelo = uiutil.caja(root, 0, flappybird_SUELO_Y, 320, 70, flappybird_GROUND1)
    var x = 0
    while x < 320
        var g1 = uiutil.caja(suelo, x, -14, 18, 14, flappybird_GRASS1)
        var g2 = uiutil.caja(suelo, x + 18, -14, 18, 14, flappybird_GRASS2)
        x = x + 36
    end
    uiutil.caja(suelo, 0, 0, 320, 4, flappybird_GRASS1)
    uiutil.caja(suelo, 0, 60, 320, 10, flappybird_GROUND2)

    flappybird_mensaje = uiutil.lbl(root, 62, 362, "TOCA PARA VOLAR",
                                    global.LV_FONT_MONTSERRAT_14, flappybird_BLANCO)
    uiutil.lbl(root, 78, 380, "Evita las tuberias", global.LV_FONT_UNSCII_8, flappybird_BLANCO)

    # La vista C salta al tocar en cualquier punto; una capa transparente
    # sobre todo recoge el toque sin cambiar lo que se ve.
    var toque = uiutil.caja(root, 0, 0, 320, 480, 0x000000)
    global.lv_set_bg_opa(toque, 0, global.LV_PART_MAIN)
    flappybird_hbtn.push(toque)

    flappybird_y = 180
    flappybird_y_q = 720
    flappybird_vel = 0
    flappybird_pts = 0
    flappybird_best = 27
    flappybird_vivo = 0
    flappybird_semilla = 11
    flappybird_ultimo = global.berry_millis()
    flappybird_nuevo_tubo(0, 170)
    flappybird_nuevo_tubo(1, 260)
    flappybird_actualizar()
    return root
end

FlappyBird.tick = def (h)
    if h != 0
        var i = 0
        while i < size(flappybird_hbtn)
            if h == flappybird_hbtn[i]
                flappybird_tocar()
                return
            end
            i = i + 1
        end
        return
    end

    var ahora = global.berry_millis()
    var dt = ahora - flappybird_ultimo
    flappybird_ultimo = ahora
    if dt > 40 dt = 40 end
    if flappybird_vivo == 0 || dt <= 0 return end

    flappybird_vel = flappybird_vel + flappybird_V_GRAV * dt / 1000
    if flappybird_vel > flappybird_VY_MAX flappybird_vel = flappybird_VY_MAX end
    flappybird_y_q = flappybird_y_q + flappybird_vel * dt * 4 / 1000
    flappybird_y = int(flappybird_y_q / 4.0)
    if flappybird_y < 0
        flappybird_y = 0
        flappybird_y_q = 0
        flappybird_vel = 0
    end

    if flappybird_y + flappybird_BIRD_H >= flappybird_SUELO_Y
        flappybird_terminar()
        flappybird_actualizar()
        return
    end

    var i = 0
    while i < 2
        flappybird_tx_q[i] = flappybird_tx_q[i] - flappybird_VELO_PIPE * dt * 4 / 1000
        flappybird_tx[i] = int(flappybird_tx_q[i] / 4.0)
        if flappybird_pasado[i] == 0 && flappybird_tx[i] + flappybird_PIPE_W < flappybird_BIRD_X
            flappybird_pasado[i] = 1
            flappybird_pts = flappybird_pts + 1
            if flappybird_pts > flappybird_best flappybird_best = flappybird_pts end
        end
        if flappybird_tx[i] < -flappybird_CAP_W
            flappybird_nuevo_tubo(i, 340)
        end
        if flappybird_tx[i] < flappybird_BIRD_X + flappybird_BIRD_W &&
           flappybird_tx[i] + flappybird_PIPE_W > flappybird_BIRD_X
            if flappybird_y < flappybird_htop[i] ||
               flappybird_y + flappybird_BIRD_H > flappybird_htop[i] + flappybird_HUECO
                flappybird_terminar()
            end
        end
        i = i + 1
    end
    flappybird_actualizar()
end

FlappyBird.destroy = def ()
    flappybird_y = 180
    flappybird_y_q = 720
    flappybird_vel = 0
    flappybird_tx = [170, 260]
    flappybird_tx_q = [680, 1040]
    flappybird_htop = [70, 120]
    flappybird_pasado = [0, 0]
    flappybird_pts = 0
    flappybird_best = 27
    flappybird_vivo = 0
    flappybird_ultimo = 0
    flappybird_semilla = 11
end

return FlappyBird
