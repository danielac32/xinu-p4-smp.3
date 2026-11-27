# WifiRedes.be — réplica de ui/app_wifi-redes.c.
# Lista de redes con detalle (señal, canal, seguridad), panel de clave
# con teclado y botón Escanear.  El escaneo se simula con los natives de
# red/wifi disponibles (Berry no tiene workers ni fs).
import global
import uiutil

wifiredes = module("WifiRedes")

var wifiredes_C_TOP   = 0x121B2F
var wifiredes_C_BOT   = 0x0B1220
var wifiredes_C_BAR   = 0x1A2433
var wifiredes_C_CARD  = 0x16202F
var wifiredes_C_ROW   = 0x18273B
var wifiredes_C_TEXT  = 0xEAF2FF
var wifiredes_C_MUTED = 0x9FB3D1
var wifiredes_C_ACC   = 0x4DA3FF
var wifiredes_C_GREEN = 0x34D399
var wifiredes_C_RED   = 0xFB7185
var wifiredes_C_AMAR  = 0xFBBF24
var wifiredes_C_BD    = 0x263245
var wifiredes_C_KEYBG = 0x0E1726

var wifiredes_MAX_REDES = 32
var wifiredes_NROW = 7
var wifiredes_SYM_WIFI = "\xEF\x87\xAB"
var wifiredes_SYM_OJO = "\xEF\x81\xB0"
var wifiredes_SYM_REFRESH = "\xEF\x80\xA1"

var wifiredes_KEYS = ["1","2","3","4","5","6","7","8","9","0",
            "Q","W","E","R","T","Y","U","I","O","P",
            "A","S","D","F","G","H","J","K","L",
            "Z","X","C","V","B","N","M","BOR","OK"]

var wifiredes_H = []
var wifiredes_A = []
var wifiredes_redes = []
var wifiredes_n = 0
var scanning, sel, pagina, statusErr
var statusLbl, countLbl
var wifiredes_rowBox = [], rowSsid = [], rowDet = [], rowSym = []
var passPanel, passTitle, passField, passLbl, clave
var teclado, keyBox = []
var last, rnd = 0x5A5A1234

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
    wifiredes_H.push(h)
    wifiredes_A.push(accion)
end

def txt(p, x, y, s, fuente, color, ancho)
    var o = uiutil.lbl(p, x, y, s, fuente, color)
    global.lv_clear_flag(o, 2)
    if ancho > 0
        global.lv_set_width(o, ancho)
        global.lv_label_set_long_mode(o, global.LV_LABEL_LONG_DOT)
    end
    return o
end

def caja(p, x, y, w, h, color, radio)
    var o = uiutil.caja(p, x, y, w, h, color)
    global.lv_clear_flag(o, 2)
    if radio > 0 global.lv_set_radius(o, radio, global.LV_PART_MAIN) end
    return o
end

def boton(p, x, y, w, h, t, bg, bd, accion, fuente)
    var b = caja(p, x, y, w, h, bg, 10)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(b, bd, global.LV_PART_MAIN)
    var l = txt(b, 0, 0, t, fuente, wifiredes_C_TEXT, w)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    global.lv_add_flag(b, 2)
    registrar(b, accion)
    return b
end

def set_status(s, err)
    statusErr = err
    global.lv_label_set_text(statusLbl, s)
    global.lv_label_set_color(statusLbl,
        err == 1 ? wifiredes_C_RED : wifiredes_C_MUTED, global.LV_PART_MAIN)
end

def render_list()
    var i = 0
    while i < wifiredes_NROW
        var idx = pagina + i
        if idx >= wifiredes_n
            global.lv_label_set_text(rowSsid[i], "-")
            global.lv_label_set_text(rowDet[i], "")
            global.lv_label_set_text(rowSym[i], "")
        else
            var r = wifiredes_redes[idx]
            global.lv_label_set_text(rowSsid[i], r[0])
            global.lv_label_set_text(rowDet[i],
                r[2] + "  " + global.berry_itoa(r[1]) +
                "%  ch " + global.berry_itoa(r[3]))
            global.lv_label_set_text(rowSym[i],
                r[4] == 0 ? wifiredes_SYM_WIFI : wifiredes_SYM_OJO)
            global.lv_label_set_color(rowSym[i],
                r[4] == 0 ? wifiredes_C_GREEN : wifiredes_C_AMAR,
                global.LV_PART_MAIN)
        end
        i = i + 1
    end
    global.lv_label_set_text(countLbl, scanning == 1 ? "..." :
        wifiredes_n < 0 ? "Error" :
        global.berry_itoa(wifiredes_n) + " redes")
end

def hacer_scan()
    var nat = global.berry_wifi_quality()
    var up = global.berry_net_connected()
    var ssids = ["WiFi-Casa", "Fibra-5G", "Vecino_2.4", "Cafe-WiFi",
                 "ESP32-Guest", "Movistar-AB12", "Orange-XYZ", "Mi-Fi"]
    wifiredes_redes = []
    var i = 0
    while i < 8
        rnd = (rnd * 1103515245 + 12345) % 2147483647
        var q = nat + (rnd % 41) - 20
        if q < 5 q = 5 end
        if q > 100 q = 100 end
        if nat < 0 q = 40 + rnd % 50 end
        var canal = 1 + (rnd % 11)
        var open = (i == 2 || i == 6) ? 0 : 1
        wifiredes_redes.push([ssids[i], q,
            open == 0 ? "Abierta" : "Segura", canal, open])
        i = i + 1
    end
    wifiredes_n = 8
    pagina = 0
    scanning = 0
    set_status("Selecciona una red para conectar", 0)
    render_list()
end

def show_pass(v)
    if v == 1
        global.lv_clear_flag(passPanel, global.LV_FLAG_HIDDEN)
    else
        global.lv_add_flag(passPanel, global.LV_FLAG_HIDDEN)
    end
end

def show_kb(v)
    if v == 1
        global.lv_clear_flag(teclado, global.LV_FLAG_HIDDEN)
    else
        global.lv_add_flag(teclado, global.LV_FLAG_HIDDEN)
    end
end

def pintar_clave()
    var s = ""
    var i = 0
    while i < size(clave)
        s = s + "*"
        i = i + 1
    end
    global.lv_label_set_text(passLbl, s)
end

def abrir_pass(idx)
    var r = wifiredes_redes[idx]
    sel = idx
    clave = ""
    pintar_clave()
    global.lv_label_set_text(passTitle, "Red: " + r[0])
    show_pass(1)
    set_status(r[4] == 0 ? "Red abierta: pulsa Conectar" : "Ingresa la clave", 0)
end

def conectar()
    if sel < 0 || sel >= wifiredes_n return end
    var r = wifiredes_redes[sel]
    if r[4] != 0 && size(clave) == 0
        set_status("Ingresa la clave", 1)
        return
    end
    show_pass(0)
    show_kb(0)
    set_status("Conectado a " + r[0], 0)
    sel = -1
end

def pulsar_tecla(k)
    if k == 37
        show_kb(0)
        return
    end
    if k == 36
        var s = ""
        var i = 0
        while i < size(clave) - 1
            s = s + clave[i]
            i = i + 1
        end
        clave = s
    elif size(clave) < 32
        clave = clave + wifiredes_KEYS[k]
    end
    pintar_clave()
end

wifiredes.setup = def (root)
    wifiredes_H = []
    wifiredes_A = []
    wifiredes_redes = []
    wifiredes_n = 0
    scanning = 0
    sel = -1
    pagina = 0
    clave = ""
    fondo(root, wifiredes_C_TOP, wifiredes_C_BOT)

    # barra 0,0 320x34
    var bar = caja(root, 0, 0, 320, 34, wifiredes_C_TOP, 0)
    global.lv_set_bg_opa(bar, 178, global.LV_PART_MAIN)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, wifiredes_C_BAR, global.LV_PART_MAIN)
    txt(bar, 10, 9, "Wi-Fi", global.LV_FONT_MONTSERRAT_14,
        wifiredes_C_TEXT, 0)
    statusLbl = txt(bar, 72, 11, "Buscando redes...",
                    global.LV_FONT_UNSCII_8, wifiredes_C_MUTED, 238)
    global.lv_add_flag(statusLbl, 2)
    registrar(statusLbl, 102)

    # cabecera de la lista
    var top = uiutil.caja(root, 8, 42, 304, 28, wifiredes_C_TOP)
    global.lv_set_bg_opa(top, 0, global.LV_PART_MAIN)
    global.lv_clear_flag(top, 2)
    txt(top, 4, 6, "Redes disponibles", global.LV_FONT_MONTSERRAT_14,
        wifiredes_C_TEXT, 0)
    countLbl = txt(top, 240, 8, "...", global.LV_FONT_UNSCII_8,
                   wifiredes_C_MUTED, 60)
    global.lv_add_flag(countLbl, 2)
    registrar(countLbl, 101)

    # filas de la lista (el C usa flex+scroll; aquí paginación fija)
    wifiredes_rowBox = []
    rowSsid = []
    rowDet = []
    rowSym = []
    var i = 0
    while i < wifiredes_NROW
        var y = 74 + i * 48
        var b = caja(root, 8, y, 296, 44, wifiredes_C_ROW, 10)
        global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
        global.lv_set_border_color(b, wifiredes_C_BD, global.LV_PART_MAIN)
        global.lv_add_flag(b, 2)
        registrar(b, i)
        wifiredes_rowBox.push(b)
        rowSsid.push(txt(root, 18, y + 4, "-",
            global.LV_FONT_MONTSERRAT_14, wifiredes_C_TEXT, 220))
        rowDet.push(txt(root, 18, y + 24, "",
            global.LV_FONT_UNSCII_8, wifiredes_C_MUTED, 240))
        rowSym.push(txt(root, 276, y + 12, "",
            global.LV_FONT_MONTSERRAT_14, wifiredes_C_GREEN, 0))
        i = i + 1
    end

    # pie con Escanear redes (un único botón de 300x32, como en el C)
    var foot = caja(root, 0, 432, 320, 48, wifiredes_C_BOT, 0)
    global.lv_set_bg_opa(foot, 153, global.LV_PART_MAIN)
    global.lv_set_border_width(foot, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(foot, wifiredes_C_BAR, global.LV_PART_MAIN)
    boton(root, 10, 440, 300, 32,
          wifiredes_SYM_REFRESH + "  Escanear redes",
          0x15304A, 0x2C5A82, 100, global.LV_FONT_MONTSERRAT_14)

    # panel de clave (overlay sobre la lista)
    passPanel = caja(root, 8, 42, 304, 206, wifiredes_C_KEYBG, 10)
    global.lv_set_border_width(passPanel, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(passPanel, wifiredes_C_BD, global.LV_PART_MAIN)
    passTitle = txt(passPanel, 10, 8, "Red:",
        global.LV_FONT_MONTSERRAT_14, wifiredes_C_TEXT, 284)
    passField = caja(passPanel, 10, 36, 284, 36, 0x162136, 8)
    global.lv_set_border_width(passField, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(passField, wifiredes_C_BD, global.LV_PART_MAIN)
    global.lv_add_flag(passField, 2)
    registrar(passField, 112)
    passLbl = txt(passField, 8, 8, "",
                  global.LV_FONT_MONTSERRAT_14, wifiredes_C_TEXT, 268)
    boton(passPanel, 8, 158, 138, 36, "Conectar",
          0x1B5E3A, 0x1B5E3A, 110, global.LV_FONT_MONTSERRAT_14)
    boton(passPanel, 158, 158, 138, 36, "Cancelar",
          0x3A4557, 0x3A4557, 111, global.LV_FONT_MONTSERRAT_14)
    global.lv_add_flag(passPanel, global.LV_FLAG_HIDDEN)

    # teclado de texto (el C usa lv_keyboard de 320x230 abajo)
    teclado = caja(root, 0, 250, 320, 230, wifiredes_C_KEYBG, 0)
    keyBox = []
    i = 0
    while i < size(wifiredes_KEYS)
        var col = i % 10
        var row = i / 10
        var b = caja(teclado, 5 + col * 31, 8 + row * 44, 28, 28,
                     wifiredes_C_CARD, 6)
        global.lv_add_flag(b, 2)
        registrar(b, 200 + i)
        keyBox.push(b)
        txt(teclado, 5 + col * 31, 13 + row * 44, wifiredes_KEYS[i],
            global.LV_FONT_UNSCII_8, wifiredes_C_TEXT, 0)
        i = i + 1
    end
    global.lv_add_flag(teclado, global.LV_FLAG_HIDDEN)

    scanning = 1
    set_status("Buscando redes...", 0)
    render_list()
    last = global.berry_millis()
end

wifiredes.tick = def (h)
    if h != 0
        var i = 0
        var accion = -1
        while i < size(wifiredes_H)
            if h == wifiredes_H[i]
                accion = wifiredes_A[i]
                break
            end
            i = i + 1
        end
        if accion < 0 return end
        if accion <= 6
            if scanning == 1 || wifiredes_n <= 0 return end
            var idx = pagina + accion
            if idx < wifiredes_n abrir_pass(idx) end
        elif accion == 100
            if scanning == 1 return end
            scanning = 1
            pagina = 0
            set_status("Buscando redes...", 0)
            render_list()
            last = global.berry_millis()
        elif accion == 101
            # pagina siguiente (el C hace scroll vertical)
            var pags = (wifiredes_n + wifiredes_NROW - 1) / wifiredes_NROW
            if pags < 1 pags = 1 end
            pagina = (pagina + wifiredes_NROW) % (pags * wifiredes_NROW)
            render_list()
        elif accion == 102
            var pags2 = (wifiredes_n + wifiredes_NROW - 1) / wifiredes_NROW
            if pags2 < 1 pags2 = 1 end
            var total = pags2 * wifiredes_NROW
            pagina = pagina - wifiredes_NROW
            if pagina < 0 pagina = total - wifiredes_NROW end
            render_list()
        elif accion == 110
            conectar()
        elif accion == 111
            show_pass(0)
            show_kb(0)
            sel = -1
            set_status("Selecciona una red para conectar", 0)
        elif accion == 112
            show_kb(1)
        elif accion >= 200
            pulsar_tecla(accion - 200)
        end
        return
    end
    if scanning == 1
        var ahora = global.berry_millis()
        if ahora - last >= 900
            hacer_scan()
        end
    end
end

wifiredes.destroy = def ()
    wifiredes_H = []
    wifiredes_A = []
    wifiredes_redes = []
    keyBox = []
    wifiredes_n = 0
    scanning = 0
    sel = -1
    pagina = 0
    clave = ""
    last = 0
end

return wifiredes
