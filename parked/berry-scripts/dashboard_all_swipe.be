# dashboard.be — réplica del dashboard de ui/ escrita en Berry.
import global
import uiutil
import App2048 as m0
import Breakout as m1
import CalcCientifica as m2
import CalcGraficadora as m3
import Camara as m4
import Chess as m5
import Clima as m6
import FlappyBird as m7
import GestorArchivos as m8
import GrabadoraVoz as m9
import Notas as m10
import Photos as m11
import Pong as m12
import ReproductorMusica as m13
import Seguridad as m14
import Settings as m15
import SistemaSolar as m16
import Snake as m17
import Supernova as m18
import SystemMonitor as m19
import Tetris as m20
import Tictactoe as m21
import TasasCambio as m22
import WifiRedes as m23


# Paleta (RGB565), igual que ui/ui_dashboard.c.
var C_BG      = 0x0b1220
var C_BG2     = 0x121b2f
var C_TEXT    = 0xeaf2ff
var C_MUTED   = 0x9fb3d1
var C_ACCENT  = 0x4da3ff
var C_ACCENT2 = 0x6ee7b7
var C_CARD    = 0x1a2740
var C_RED     = 0xef4444
var ICON_COL = [0x475569,0x2563eb,0x059669,0xd97706,0xdb2777,0x7c3aed,0x0891b2,0xdc2626,0x65a30d,0x4f46e5]

var NOMBRES = [
    "2048", "breakout", "calculadora-cientifica", "calculadora-graficadora",
    "camara", "chess", "clima", "flappy-bird", "gestor-archivos",
    "grabadora-voz", "notas", "photos", "pong", "reproductor-musica",
    "seguridad", "settings", "sistema-solar", "snake", "supernova",
    "system-monitor", "tetris", "tictactoe", "tasas-cambio", "wifi-redes"
]
var ICONOS = [
    "ok", "refresh", "edit", "edit", "image", "settings", "wifi", "play",
    "file", "audio", "edit", "image", "play", "audio", "bell", "settings",
    "refresh", "loop", "power", "list", "play", "ok", "list", "wifi"
]
var NAPPS = size(NOMBRES)
var N_PAGINAS = 3

var scr
var pages = [0, 0, 0]
var dots = [0, 0, 0]
var dotHalos = [0, 0, 0]
var appBtns = [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]
var paginaActual = 0
var drawer, overlay, tirador
var bannerHora, bannerFecha, bannerUptime
var wifiPillLbl, wifiState, wifiIpLbl
var wifiBars = [0, 0, 0, 0]
var bateriaPillLbl, bateriaDrawerLbl, bateriaBarFill
var appRoot = 0
var appActual = -1
var APPS = [m0,m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23]
var appRoots = [0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]
var x0, y0, x1, y1, tocando = 0
var appRoot = 0
var abierta = 0
var ultimoRssi, wifiQ

def crearStatusbar(padre)
    var bar = uiutil.caja(padre, 0, 0, 320, 34, 0x1c2740)
    global.lv_set_border_color(bar, 0x1f2b3f, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)

    bannerHora = uiutil.lbl(bar, 10, 1, "--:-- --", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    bannerFecha = uiutil.lbl(bar, 10, 18, "-- ---", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(bar, 92, 12, "UP", global.LV_FONT_UNSCII_8, 0x8fa3c8)
    bannerUptime = uiutil.lbl(bar, 112, 12, "0:00:00", global.LV_FONT_UNSCII_8, 0x8fa3c8)
    global.lv_set_width(bannerUptime, 64)
    global.lv_set_align(bannerUptime, global.LV_ALIGN_RIGHT_MID)

    var pill = uiutil.caja(bar, 180, 7, 64, 20, 0x20304a)
    global.lv_set_radius(pill, 999, global.LV_PART_MAIN)
    wifiPillLbl = uiutil.lbl(pill, 0, 0, global.berry_symbol("wifi") + " --", global.LV_FONT_MONTSERRAT_14, C_ACCENT2)
    global.lv_set_align(wifiPillLbl, global.LV_ALIGN_CENTER)

    pill = uiutil.caja(bar, 248, 7, 64, 20, 0x20304a)
    global.lv_set_radius(pill, 999, global.LV_PART_MAIN)
    bateriaPillLbl = uiutil.lbl(pill, 0, 0, global.berry_symbol("battery_full") + " 0%", global.LV_FONT_MONTSERRAT_14, C_ACCENT2)
    global.lv_set_align(bateriaPillLbl, global.LV_ALIGN_CENTER)
end

def crearPagina(padre, idx)
    var p = uiutil.caja(padre, 0, 34, 320, 416, C_BG)
    global.lv_set_bg_opa(p, 0, global.LV_PART_MAIN)
    pages[idx] = p

    uiutil.lbl(p, 8, 4, "", global.LV_FONT_UNSCII_8, C_MUTED)
    var num = uiutil.lbl(p, 252, 4, "Pagina " + global.berry_itoa(idx + 1), global.LV_FONT_UNSCII_8, C_MUTED)
    global.lv_set_width(num, 60)
    global.lv_set_align(num, global.LV_ALIGN_RIGHT_MID)

    var first = idx * 11
    var count = NAPPS - first
    if count > 11 count = 11 end
    var i = 0
    while i < count
        var g = first + i
        var col = i % 4
        var row = i / 4
        var x = 7 + col * 78
        var y = 24 + row * 75
        var btn = global.lv_btn_create(p)
        uiutil.limpio(btn)
        global.lv_set_pos(btn, x, y)
        global.lv_set_size(btn, 72, 72)
        global.lv_set_radius(btn, 12, global.LV_PART_MAIN)
        global.lv_set_bg_color(btn, 0x09101e, global.LV_PART_MAIN)
        global.lv_set_border_color(btn, 0x1e2a40, global.LV_PART_MAIN)
        global.lv_set_border_width(btn, 1, global.LV_PART_MAIN)
        global.lv_set_pad_all(btn, 4, global.LV_PART_MAIN)
        appBtns[g] = btn

        var icon = uiutil.caja(btn, 0, 0, 30, 30, ICON_COL[g % 10])
        global.lv_set_align(icon, global.LV_ALIGN_TOP_MID)
        global.lv_set_radius(icon, 9, global.LV_PART_MAIN)
        var sim = uiutil.lbl(icon, 0, 0, global.berry_symbol(ICONOS[g]), global.LV_FONT_MONTSERRAT_14, C_TEXT)
        global.lv_set_align(sim, global.LV_ALIGN_CENTER)

        var nombre = uiutil.lbl(btn, 0, 0, NOMBRES[g], global.LV_FONT_UNSCII_8, 0xd9e7ff)
        global.lv_set_width(nombre, 64)
        global.lv_set_align(nombre, global.LV_ALIGN_BOTTOM_MID)
        global.lv_label_set_long_mode(nombre, global.LV_LABEL_LONG_DOT)
        i = i + 1
    end
    uiutil.lbl(p, 8, 398, "", global.LV_FONT_UNSCII_8, 0x66748f)
end

def crearDrawer(padre)
    overlay = uiutil.caja(padre, 0, 34, 320, 446, 0x02060e)
    global.lv_set_bg_opa(overlay, 160, global.LV_PART_MAIN)
    global.lv_add_flag(overlay, global.LV_FLAG_HIDDEN)

    drawer = uiutil.caja(padre, 0, 34, 272, 446, 0x132033)
    global.lv_set_pad_all(drawer, 10, global.LV_PART_MAIN)
    global.lv_add_flag(drawer, global.LV_FLAG_HIDDEN)

    uiutil.lbl(drawer, 0, 0, "Panel de widgets", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    var cerrar = uiutil.boton(drawer, 192, -4, 60, 22, "Cerrar", 0x20304a)

    var wifi = uiutil.caja(drawer, 0, 30, 118, 80, C_CARD)
    uiutil.lbl(wifi, 0, 0, "Wi-Fi", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    wifiState = uiutil.lbl(wifi, 0, 20, "Sin enlace", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    wifiIpLbl = uiutil.lbl(wifi, 0, 40, "IP: sin red", global.LV_FONT_UNSCII_8, C_MUTED)
    var i = 0
    while i < 4
        var barra = uiutil.caja(wifi, i * 5, 62 - (4 + i * 3), 3, 4 + i * 3, 0x384559)
        wifiBars[i] = barra
        i = i + 1
    end

    var bateria = uiutil.caja(drawer, 134, 30, 118, 80, C_CARD)
    uiutil.lbl(bateria, 0, 0, "Bateria", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    bateriaDrawerLbl = uiutil.lbl(bateria, 0, 20, "0%", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    uiutil.lbl(bateria, 0, 40, "2 h 35 min restantes", global.LV_FONT_UNSCII_8, C_MUTED)
    bateriaBarFill = uiutil.barra(bateria, 0, 62, 102, C_ACCENT)

    var now = uiutil.caja(drawer, 0, 116, 252, 60, C_CARD)
    uiutil.caja(now, 4, 8, 42, 42, 0x60a5fa)
    uiutil.lbl(now, 50, 4, "Lofi Focus Mix", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    uiutil.lbl(now, 50, 24, "Reproductor - 01:23 / 03:02", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.barra(now, 50, 44, 190, C_ACCENT2)

    var rap = uiutil.caja(drawer, 0, 182, 252, 120, C_CARD)
    uiutil.lbl(rap, 0, 0, "Accesos rapidos", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    uiutil.lbl(rap, 186, 0, "Controles", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(rap, 0, 24, "Brillo 70 %", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(rap, 134, 24, "Volumen 45 %", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(rap, 0, 56, "Bluetooth Activo", global.LV_FONT_UNSCII_8, C_ACCENT2)
    uiutil.lbl(rap, 134, 56, "Modo avion Apagado", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(rap, 0, 88, "Linterna Apagada", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(rap, 134, 88, "Hotspot Apagado", global.LV_FONT_UNSCII_8, C_MUTED)

    var disp = uiutil.caja(drawer, 0, 308, 252, 108, C_CARD)
    uiutil.lbl(disp, 0, 0, "Dispositivo", global.LV_FONT_MONTSERRAT_14, C_TEXT)
    uiutil.lbl(disp, 186, 0, "ST7796", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(disp, 0, 24, "Pantalla 320x480", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(disp, 134, 24, "Orientacion Vertical", global.LV_FONT_UNSCII_8, C_MUTED)
    uiutil.lbl(disp, 0, 56, "RAM 38 %", global.LV_FONT_UNSCII_8, C_ACCENT2)
    uiutil.lbl(disp, 134, 56, "Almacen 12.4 GB libres", global.LV_FONT_UNSCII_8, C_MUTED)

    tirador = uiutil.boton(padre, 0, 60, 18, 90, "W\nI\nD\nG\nE\nT\nS", 0x20304a)
end

def crearFooter(padre)
    var f = uiutil.caja(padre, 0, 450, 320, 30, 0x0a101c)
    var i = 0
    while i < N_PAGINAS
        dotHalos[i] = uiutil.caja(f, 111 + i * 35, 6, 26, 18, C_ACCENT)
        global.lv_set_radius(dotHalos[i], 999, global.LV_PART_MAIN)
        global.lv_set_bg_opa(dotHalos[i], i == 0 ? 70 : 0, global.LV_PART_MAIN)
        dots[i] = uiutil.boton(dotHalos[i], 0, 0, i == 0 ? 22 : 8, 8, "", i == 0 ? C_ACCENT : 0x384559)
        global.lv_set_align(dots[i], global.LV_ALIGN_CENTER)
        i = i + 1
    end
end

def pintarWifi()
    var up = global.berry_net_connected()
    var ip = global.berry_net_ip()
    var i = 0
    if up == 1
        global.lv_label_set_text(wifiPillLbl, global.berry_symbol("wifi") + " OK")
        global.lv_label_set_color(wifiPillLbl, C_ACCENT2, global.LV_PART_MAIN)
        global.lv_label_set_text(wifiState, "Conectado")
        global.lv_label_set_text(wifiIpLbl, "IP: " + ip)
        var nivel = 0
        if wifiQ >= 75 nivel = 4
        elif wifiQ >= 50 nivel = 3
        elif wifiQ >= 25 nivel = 2
        elif wifiQ >= 0 nivel = 1
        end
        while i < 4
            global.lv_set_bg_color(wifiBars[i], i < nivel ? C_ACCENT2 : 0x384559, global.LV_PART_MAIN)
            i = i + 1
        end
    else
        global.lv_label_set_text(wifiPillLbl, global.berry_symbol("wifi") + " --")
        global.lv_label_set_color(wifiPillLbl, C_RED, global.LV_PART_MAIN)
        global.lv_label_set_text(wifiState, "Sin enlace")
        global.lv_label_set_text(wifiIpLbl, "IP: sin red")
        while i < 4
            global.lv_set_bg_color(wifiBars[i], 0x4a2028, global.LV_PART_MAIN)
            i = i + 1
        end
    end
end

def pintarBateria()
    var pct = global.berry_power_percent()
    var simbolo = global.berry_symbol("battery_empty")
    if pct >= 95 simbolo = global.berry_symbol("battery_full")
    elif pct >= 70 simbolo = global.berry_symbol("battery_3")
    elif pct >= 45 simbolo = global.berry_symbol("battery_2")
    elif pct >= 20 simbolo = global.berry_symbol("battery_1")
    end
    global.lv_label_set_text(bateriaPillLbl, simbolo + " " + global.berry_itoa(pct) + "%")
    global.lv_label_set_text(bateriaDrawerLbl, global.berry_itoa(pct) + "%")
    global.lv_set_width(bateriaBarFill, 102 * pct / 100)
end

def pintarReloj()
    global.lv_label_set_text(bannerHora, global.berry_time_text())
    global.lv_label_set_text(bannerFecha, global.berry_date_text())
    global.lv_label_set_text(bannerUptime, global.berry_uptime_text())
end

def mostrarPagina(n)
    if n < 0 n = 0 end
    if n >= N_PAGINAS n = N_PAGINAS - 1 end
    var i = 0
    while i < N_PAGINAS
        if i == n
            global.lv_clear_flag(pages[i], global.LV_FLAG_HIDDEN)
        else
            global.lv_add_flag(pages[i], global.LV_FLAG_HIDDEN)
        end
        global.lv_set_bg_opa(dotHalos[i], i == n ? 70 : 0, global.LV_PART_MAIN)
        global.lv_set_width(dots[i], i == n ? 22 : 8)
        global.lv_set_radius(dots[i], i == n ? 999 : 8, global.LV_PART_MAIN)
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

def abrirApp(idx)
    if idx < 0 || idx >= NAPPS return end
    if abierta == 1 return end
    if appRoots[idx] == 0
        var rootObj = global.lv_obj(nil)
        rootObj.set_size(320, 480)
        rootObj.set_bg_color(0x0b1220)
        rootObj.set_bg_opa(255)
        global.lv_load_screen(rootObj)
        appRoots[idx] = global.lv_handle(rootObj)
        APPS[idx].setup(appRoots[idx])
    else
        global.lv_clear_flag(appRoots[idx], global.LV_FLAG_HIDDEN)
        global.lv_scr_load(appRoots[idx])
    end
    appActual = idx
    abierta = 1
end

def cerrarApp()
    print("CERRAR entrando abierta=", global.berry_itoa(abierta), " app=", global.berry_itoa(appActual), "\n")
    if abierta == 0 || appActual < 0 return end
    APPS[appActual].destroy()
    global.lv_add_flag(appRoots[appActual], global.LV_FLAG_HIDDEN)
    global.lv_scr_load(scr)
    appActual = -1
    abierta = 0
    print("CERRAR listo\n")
end


def eventos()
    while global.lv_poll_event() == 1
        var code = global.lv_event_code()
        var w = global.lv_event_widget()
        var x = global.lv_event_point_x()
        var y = global.lv_event_point_y()
        print("EVT code=", global.berry_itoa(code), " x=", global.berry_itoa(x), " y=", global.berry_itoa(y), " toc=", global.berry_itoa(tocando), "\n")

        if code == global.LV_EVENT_TIMER
            if w == 1
                var ahora = global.berry_millis()
                if ahora - ultimoRssi >= 15000
                    wifiQ = global.berry_wifi_quality()
                    ultimoRssi = ahora
                end
                pintarWifi()
            elif w == 2
                pintarBateria()
            elif w == 3
                pintarReloj()
            end
        elif code == global.LV_EVENT_PRESSED
            tocando = true
            x0 = x; y0 = y; x1 = x; y1 = y
        elif code == global.LV_EVENT_PRESSING
            if tocando x1 = x; y1 = y end
        elif code == global.LV_EVENT_RELEASED
            x1 = x; y1 = y
            var dx = x1 - x0
            var dy = y0 - y1
            var adx = dx < 0 ? -dx : dx
            var ady = dy < 0 ? -dy : dy
            print("REL y0=", global.berry_itoa(y0), " dy=", global.berry_itoa(dy), " adx=", global.berry_itoa(adx), " ab=", global.berry_itoa(abierta), "\n")
            if abierta == 1
                if y0 >= 400 && dy > 60 && dy > adx cerrarApp() end
            elif adx >= 50 && adx > ady
                mostrarPagina(paginaActual + (dx > 0 ? -1 : 1))
            end
            tocando = false
        elif code == global.LV_EVENT_CLICKED
            if abierta == 1
                APPS[appActual].tick(w)
            elif w == tirador || w == overlay
                toggleDrawer(w == tirador)
            else
                var i = 0
                while i < NAPPS
                    if w == appBtns[i] abrirApp(i) end
                    i = i + 1
                end
                i = 0
                while i < N_PAGINAS
                    if w == dots[i] mostrarPagina(i) end
                    i = i + 1
                end
            end
        end
        global.lv_event_pop()
    end
end

# ---------------- arranque ----------------
scr = global.lv_screen()
uiutil.limpio(scr)
global.lv_set_size(scr, 320, 480)
global.lv_set_bg_color(scr, C_BG2, global.LV_PART_MAIN)
global.lv_set_bg_opa(scr, 255, global.LV_PART_MAIN)

crearStatusbar(scr)
var i = 0
while i < N_PAGINAS
    crearPagina(scr, i)
    i = i + 1
end
crearDrawer(scr)
crearFooter(scr)
mostrarPagina(0)
global.lv_scr_load(scr)
global.berry_start_time_sync()
global.berry_apply_screen_timeout()

# Igual que ui/ui_dashboard.c: los periodos los mantiene LVGL, no el bucle.
global.lv_timer_create(1, 1000)   # wifi_timer
global.lv_timer_create(2, 5000)   # bateria_timer
global.lv_timer_create(3, 1000)   # banner_reloj_tick

ultimoRssi = -15000
wifiQ = -1
pintarWifi()
pintarBateria()
pintarReloj()

print("Berry dashboard_all listo: 3 paginas, ", global.berry_itoa(NAPPS), " apps\n")

# Prueba de swipe de salida: abrir app, inyectar gesto arriba y despachar.
abrirApp(14)
print("SWIPE antes abierta=", global.berry_itoa(abierta), "\n")
global.berry_inject_event(global.LV_EVENT_PRESSED, 0, 10, 450)
global.berry_inject_event(global.LV_EVENT_PRESSING, 0, 10, 450)
global.berry_inject_event(global.LV_EVENT_RELEASED, 0, 10, 380)
eventos()
print("SWIPE despues abierta=", global.berry_itoa(abierta), "\n")

while true
    eventos()
    if abierta == 1 APPS[appActual].tick(0) end
    global.berry_sleep(20)
end
