# dashboard_banner.be — dashboard visual, SIN apps.
import global
import uiutil

var C_BG      = 0x0b1220
var C_BG2     = 0x121b2f
var C_TEXT    = 0xeaf2ff
var C_MUTED   = 0x9fb3d1
var C_ACCENT  = 0x4da3ff
var C_ACCENT2 = 0x6ee7b7
var C_CARD    = 0x1a2740

var NOMBRES = [
    "2048", "breakout", "calculadora", "graficadora", "camara", "chess",
    "clima", "flappy", "archivos", "grabadora", "notas", "photos",
    "pong", "musica", "seguridad", "settings", "solar", "snake",
    "supernova", "monitor", "tetris", "tictactoe", "tasas", "wifi"
]
var ICONOS = [
    "2", "B", "C", "G", "K", "Q", "W", "F", "A", "V", "N", "P",
    "O", "M", "S", "T", "R", "X", "U", "Y", "E", "J", "$", "W"
]

var scr
var pages = [0, 0, 0]
var dots = [0, 0, 0]
var dotHalos = [0, 0, 0]
var appBtns = [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]
var paginaActual = 0
var drawer, overlay, tirador
var x0, y0, x1, y1, tocando

def crearStatusbar(padre)
    var bar = uiutil.caja(padre, 0, 0, 320, 34, 0x1c2740)
    global.lv_set_border_color(bar, 0x1f2b3f, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    uiutil.lbl(bar, 10, 1, "--:-- --", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    uiutil.lbl(bar, 10, 18, "-- ---", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(bar, 92, 12, "UP", global.LV_FONT_UNSCII_8, 0x8fa3c8)
    var up = uiutil.lbl(bar, 112, 12, "0:00:00", global.LV_FONT_UNSCII_8, 0x8fa3c8)
    global.lv_set_width(up, 64)
    global.lv_set_align(up, global.LV_ALIGN_RIGHT_MID)
    var pill = uiutil.caja(bar, 180, 7, 64, 20, 0x20304a)
    global.lv_set_radius(pill, 999, global.LV_PART_MAIN)
    var wifi = uiutil.lbl(pill, 0, 0, "--", global.LV_FONT_MONTSERRAT_14, C_ACCENT2)
    global.lv_set_align(wifi, global.LV_ALIGN_CENTER)
    pill = uiutil.caja(bar, 248, 7, 64, 20, 0x20304a)
    global.lv_set_radius(pill, 999, global.LV_PART_MAIN)
    var bat = uiutil.lbl(pill, 0, 0, "0%", global.LV_FONT_MONTSERRAT_14, C_ACCENT2)
    global.lv_set_align(bat, global.LV_ALIGN_CENTER)
end

def crearPagina(padre, idx)
    var p = uiutil.caja(padre, 0, 34, 320, 416, C_BG)
    global.lv_set_bg_opa(p, 0, global.LV_PART_MAIN)
    pages[idx] = p
    var num = uiutil.lbl(p, 252, 4, "Pagina " + str(idx + 1), global.LV_FONT_UNSCII_8, C_MUTED)
    global.lv_set_width(num, 60)
    global.lv_set_align(num, global.LV_ALIGN_RIGHT_MID)

    var first = idx * 11
    var count = 24 - first
    if count > 11 count = 11 end
    var i = 0
    while i < count
        var g = first + i
        var btn = uiutil.boton(p, 7 + (g % 4) * 78, 24 + (g / 4) * 75,
                               72, 72, ICONOS[g], 0x09101e)
        global.lv_set_radius(btn, 12, global.LV_PART_MAIN)
        global.lv_set_border_color(btn, 0x1e2a40, global.LV_PART_MAIN)
        global.lv_set_border_width(btn, 1, global.LV_PART_MAIN)
        appBtns[g] = btn
        i = i + 1
    end
end

def crearDrawer(padre)
    overlay = uiutil.caja(padre, 0, 34, 320, 446, 0x02060e)
    global.lv_set_bg_opa(overlay, 160, global.LV_PART_MAIN)
    global.lv_add_flag(overlay, global.LV_FLAG_HIDDEN)
    drawer = uiutil.caja(padre, 0, 34, 272, 446, 0x132033)
    global.lv_add_flag(drawer, global.LV_FLAG_HIDDEN)
    uiutil.lbl(drawer, 0, 0, "Panel de widgets", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    uiutil.boton(drawer, 192, -4, 60, 22, "Cerrar", 0x20304a)
    tirador = uiutil.boton(padre, 0, 60, 18, 90, "W\nI\nD\nG\nE\nT\nS", 0x20304a)
end

def crearFooter(padre)
    var f = uiutil.caja(padre, 0, 450, 320, 30, 0x0a101c)
    var i = 0
    while i < 3
        dotHalos[i] = uiutil.caja(f, 0, 0, 26, 18, C_ACCENT)
        global.lv_set_radius(dotHalos[i], 999, global.LV_PART_MAIN)
        global.lv_set_bg_opa(dotHalos[i], i == 0 ? 70 : 0, global.LV_PART_MAIN)
        dots[i] = uiutil.boton(dotHalos[i], 0, 0, i == 0 ? 22 : 8, 8, "", i == 0 ? C_ACCENT : 0x384559)
        global.lv_set_align(dots[i], global.LV_ALIGN_CENTER)
        i = i + 1
    end
end

def mostrarPagina(n)
    if n < 0 n = 0 end
    if n >= 3 n = 2 end
    var i = 0
    while i < 3
        if i == n
            global.lv_clear_flag(pages[i], global.LV_FLAG_HIDDEN)
        else
            global.lv_add_flag(pages[i], global.LV_FLAG_HIDDEN)
        end
        global.lv_set_bg_opa(dotHalos[i], i == n ? 70 : 0, global.LV_PART_MAIN)
        global.lv_set_width(dots[i], i == n ? 22 : 8)
        global.lv_set_bg_color(dots[i], i == n ? C_ACCENT : 0x384559, global.LV_PART_MAIN)
        i = i + 1
    end
    paginaActual = n
end

def toggleDrawer(abrir)
    if abrir
        global.lv_clear_flag(overlay, global.LV_FLAG_HIDDEN)
        global.lv_clear_flag(drawer, global.LV_FLAG_HIDDEN)
    else
        global.lv_add_flag(overlay, global.LV_FLAG_HIDDEN)
        global.lv_add_flag(drawer, global.LV_FLAG_HIDDEN)
    end
end

scr = global.lv_screen()
uiutil.limpio(scr)
global.lv_set_size(scr, 320, 480)
global.lv_set_bg_color(scr, C_BG2, global.LV_PART_MAIN)
global.lv_set_bg_opa(scr, 255, global.LV_PART_MAIN)
crearStatusbar(scr)
var i = 0
while i < 3
    crearPagina(scr, i)
    i = i + 1
end
crearDrawer(scr)
crearFooter(scr)
mostrarPagina(0)
global.lv_scr_load(scr)
print("dashboard_banner listo\n")

while true
    while global.lv_poll_event() == 1
        var code = global.lv_event_code()
        var w = global.lv_event_widget()
        var x = global.lv_event_point_x()
        var y = global.lv_event_point_y()

        if code == global.LV_EVENT_PRESSED
            tocando = true; x0 = x; y0 = y; x1 = x; y1 = y
        elif code == global.LV_EVENT_PRESSING
            if tocando x1 = x; y1 = y end
        elif code == global.LV_EVENT_RELEASED
            var dx = x1 - x0
            var adx = dx < 0 ? -dx : dx
            if adx >= 50 mostrarPagina(paginaActual + (dx > 0 ? -1 : 1)) end
            tocando = false
        elif code == global.LV_EVENT_CLICKED
            if w == tirador || w == overlay
                toggleDrawer(w == tirador)
            else
                i = 0
                while i < 3
                    if w == dots[i] mostrarPagina(i) end
                    i = i + 1
                end
            end
        end
        global.lv_event_pop()
    end
    global.berry_sleep(20)
end
