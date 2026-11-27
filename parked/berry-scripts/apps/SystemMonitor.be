# SystemMonitor.be — réplica de ui/app_system-monitor.c.
# Rejilla 2x2 de anillos, tarjeta de recursos y procesos activos.
# Los datos de red, batería y hora salen de los natives reales; CPU/RAM y la
# tabla de procesos se aproximan (Berry no expone esos símbolos del kernel).
import global
import uiutil

systemmonitor = module("SystemMonitor")

var systemmonitor_C_TOP   = 0x121B2F
var systemmonitor_C_BOT   = 0x0B1220
var systemmonitor_C_CARD  = 0x192335
var systemmonitor_C_CARD_BD = 0x202B3A
var systemmonitor_C_TEXT  = 0xEAF2FF
var systemmonitor_C_MUTED = 0x9FB3D1
var systemmonitor_C_BLUE  = 0x4DA3FF
var systemmonitor_C_PURPLE= 0xA78BFA
var systemmonitor_C_ORANGE= 0xFB923C
var systemmonitor_C_GREEN = 0x34D399
var systemmonitor_C_INNER = 0x131F34
var systemmonitor_C_TRACK = 0x2B3546
var systemmonitor_C_LINE  = 0x202B3A
var systemmonitor_C_OK    = 0x6EE7B7

var systemmonitor_H = []
var systemmonitor_A = []
var systemmonitor_ringv = []
var systemmonitor_sub = []
var systemmonitor_mval = []
var systemmonitor_fill = []
var systemmonitor_arcos = []
var systemmonitor_pName = []
var systemmonitor_pCpu = []
var systemmonitor_pRam = []
var systemmonitor_procIds = []
var systemmonitor_procPct = []
var procPag, procPags, procN, procPagina
var cpu, cpu0, cpu1, sram, psram, bat, net, rssi, enlace
var tickn, pausa, sramKB
var systemmonitor_ip = "sin red"
var systemmonitor_last = 0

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

# sin/cos enteros (Bhaskara), para el arco de los anillos.
def isin(deg)
    var signo = 1
    deg = deg % 360
    if deg < 0 deg = deg + 360 end
    if deg > 180
        deg = deg - 180
        signo = -1
    end
    if deg > 90 deg = 180 - deg end
    var num = 4 * deg * (180 - deg) * 1000
    var den = 40500 - deg * (180 - deg)
    return signo * (num / den)
end

def icos(deg)
    return isin(deg + 90)
end

def registrar(h, accion)
    systemmonitor_H.push(h)
    systemmonitor_A.push(accion)
end

def txt(p, x, y, t, fuente, color, ancho)
    var o = uiutil.lbl(p, x, y, t, fuente, color)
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

def card(p, x, y, w, h)
    var o = caja(p, x, y, w, h, systemmonitor_C_CARD, 12)
    global.lv_set_border_width(o, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(o, systemmonitor_C_CARD_BD, global.LV_PART_MAIN)
    return o
end

def clamp(v, maxv)
    if v < 0 v = 0 end
    if v > maxv v = maxv end
    return v
end

def medir_cpu()
    tickn = tickn + 1
    cpu = 8 + (tickn * 7) % 23
    cpu0 = 5 + (tickn * 3) % 17
    cpu1 = 4 + (tickn * 5) % 19
end

def medir_mem()
    sram = 31 + (tickn * 3) % 19
    psram = 13 + (tickn * 5) % 17
    sramKB = 512 - sram * 5
end

def medir_bat()
    bat = global.berry_power_percent()
end

def medir_red()
    enlace = global.berry_net_connected()
    systemmonitor_ip = global.berry_net_ip()
    if enlace != 1
        systemmonitor_ip = "sin red"
    end
    rssi = global.berry_wifi_quality()
    if enlace == 1
        net = rssi < 0 ? 0 : rssi
    else
        net = 0
    end
end

def pintar_procs()
    var k = 0
    var idx
    while k < 4
        idx = procPagina * 4 + k
        if idx >= procN
            global.lv_label_set_text(systemmonitor_pName[k], "-")
            global.lv_label_set_text(systemmonitor_pCpu[k], "-")
            global.lv_label_set_text(systemmonitor_pRam[k], "-")
        else
            global.lv_label_set_text(systemmonitor_pName[k],
                                     systemmonitor_procIds[idx])
            global.lv_label_set_text(systemmonitor_pCpu[k],
                global.berry_itoa(systemmonitor_procPct[idx]) + "%")
            global.lv_label_set_text(systemmonitor_pRam[k], "-")
        end
        k = k + 1
    end
    global.lv_label_set_text(procPag,
        global.berry_itoa(procPagina + 1) + "/" + global.berry_itoa(procPags))
end

def medir_procs()
    var nombres = ["lvglui", "netRecv", "launcher", "xsh", "httpd",
                   "netboot", "shell", "idle"]
    var n = 0
    var i, j, t
    systemmonitor_procIds = []
    systemmonitor_procPct = []
    i = 0
    while i < 8
        systemmonitor_procIds.push(nombres[i])
        systemmonitor_procPct.push(clamp(2 + (tickn * 3 + i * 11) % 40, 99))
        i = i + 1
    end
    n = 8
    i = 0
    while i < n
        j = i + 1
        while j < n
            if systemmonitor_procPct[j] > systemmonitor_procPct[i]
                t = systemmonitor_procPct[i]
                systemmonitor_procPct[i] = systemmonitor_procPct[j]
                systemmonitor_procPct[j] = t
                t = systemmonitor_procIds[i]
                systemmonitor_procIds[i] = systemmonitor_procIds[j]
                systemmonitor_procIds[j] = t
            end
            j = j + 1
        end
        i = i + 1
    end
    procN = n
    procPags = (n + 3) / 4
    if procPags < 1 procPags = 1 end
    if procPagina >= procPags procPagina = procPags - 1 end
    pintar_procs()
end

# El C dibuja un arco de 6 px de ancho con lv_canvas_draw_arc; aquí se
# approxima con 40 puntos de 3x3 sobre el radio 25, desde 180° en adelante.
def pintar_arco(i, pct)
    var n = pct * 40 / 100
    var k = 0
    while k < 40
        var a = (180 + k * 9) % 360
        var x = 77 + 25 * icos(a) / 1000 - 1
        var y = 52 + 25 * isin(a) / 1000 - 1
        global.lv_set_pos(systemmonitor_arcos[i][k], x, y)
        if k < n
            global.lv_clear_flag(systemmonitor_arcos[i][k],
                                 global.LV_FLAG_HIDDEN)
        else
            global.lv_add_flag(systemmonitor_arcos[i][k],
                               global.LV_FLAG_HIDDEN)
        end
        k = k + 1
    end
end

def refrescar()
    var vals = [cpu, sram, cpu1, bat]
    var res = [cpu, sram, psram, net]
    var col = [systemmonitor_C_BLUE, systemmonitor_C_PURPLE,
               systemmonitor_C_ORANGE, systemmonitor_C_GREEN]
    var i = 0
    while i < 4
        if vals[i] < 0
            global.lv_label_set_text(systemmonitor_ringv[i], "--")
        else
            global.lv_label_set_text(systemmonitor_ringv[i],
                                     global.berry_itoa(vals[i]) + "%")
        end
        pintar_arco(i, vals[i] < 0 ? 0 : vals[i])
        global.lv_set_width(systemmonitor_fill[i],
                            (280 * clamp(res[i], 100)) / 100)
        i = i + 1
    end
    global.lv_label_set_text(systemmonitor_sub[0],
        "C0 " + global.berry_itoa(cpu0) + "% C1 " + global.berry_itoa(cpu1) + "%")
    global.lv_label_set_text(systemmonitor_sub[1],
        global.berry_itoa(sramKB) + " KB libres")
    global.lv_label_set_text(systemmonitor_sub[2],
        "Nucleo 1 - " + global.berry_itoa(cpu1) + "%")
    if bat < 0
        global.lv_label_set_text(systemmonitor_sub[3], "PMIC sin datos")
    else
        global.lv_label_set_text(systemmonitor_sub[3],
            global.berry_itoa(bat) + "% - Bateria")
    end
    global.lv_label_set_text(systemmonitor_mval[0],
        "C0:" + global.berry_itoa(cpu0) + " C1:" + global.berry_itoa(cpu1) + "%")
    global.lv_label_set_text(systemmonitor_mval[1],
        global.berry_itoa(sram) + "% usada")
    global.lv_label_set_text(systemmonitor_mval[2],
        global.berry_itoa(psram) + "% usada")
    global.lv_label_set_text(systemmonitor_mval[3], systemmonitor_ip)
    medir_procs()
end

systemmonitor.setup = def (root)
    systemmonitor_H = []
    systemmonitor_A = []
    fondo(root, systemmonitor_C_TOP, systemmonitor_C_BOT)

    var bar = caja(root, 0, 0, 320, 34, systemmonitor_C_BOT, 0)
    global.lv_set_bg_opa(bar, 128, global.LV_PART_MAIN)
    txt(bar, 10, 0, "Monitor del sistema",
        global.LV_FONT_MONTSERRAT_14, systemmonitor_C_TEXT, 0)

    # rejilla 2x2 de anillos
    var tit = ["CPU", "SRAM", "CPU 1", "BATERIA"]
    var subIni = ["--", "--", "--", "--"]
    var col = [systemmonitor_C_BLUE, systemmonitor_C_PURPLE,
               systemmonitor_C_ORANGE, systemmonitor_C_GREEN]
    systemmonitor_ringv = []
    systemmonitor_sub = []
    systemmonitor_arcos = []
    var i = 0
    while i < 4
        var x = 10 + (i % 2) * 154
        var y = 42 + (i / 2) * 102
        var c = card(root, x, y, 146, 94)
        txt(c, 10, 6, tit[i], global.LV_FONT_UNSCII_8,
            systemmonitor_C_MUTED, 0)
        # pista y centro del anillo (canvas 64x64 en 45,20)
        var out = caja(c, 49, 24, 56, 56, systemmonitor_C_TRACK, 999)
        var inn = caja(c, 55, 30, 44, 44, systemmonitor_C_INNER, 999)
        var puntos = []
        var k = 0
        while k < 40
            var a = (180 + k * 9) % 360
            var px = 77 + 25 * icos(a) / 1000 - 1
            var py = 52 + 25 * isin(a) / 1000 - 1
            var d = caja(c, px, py, 3, 3, col[i], 999)
            global.lv_add_flag(d, global.LV_FLAG_HIDDEN)
            puntos.push(d)
            k = k + 1
        end
        systemmonitor_arcos.push(puntos)
        systemmonitor_ringv.push(txt(c, 56, 38, "--",
            global.LV_FONT_MONTSERRAT_14, systemmonitor_C_TEXT, 0))
        systemmonitor_sub.push(txt(c, 10, 78, subIni[i],
            global.LV_FONT_UNSCII_8, systemmonitor_C_MUTED, 0))
        i = i + 1
    end

    # estado de recursos
    var c = card(root, 10, 246, 300, 118)
    txt(c, 10, 4, "Estado de recursos", global.LV_FONT_UNSCII_8,
        systemmonitor_C_MUTED, 0)
    var rname = ["CPU", "SRAM", "PSRAM", "Wi-Fi"]
    var rcol = [systemmonitor_C_BLUE, systemmonitor_C_PURPLE,
                systemmonitor_C_GREEN, systemmonitor_C_ORANGE]
    systemmonitor_mval = []
    systemmonitor_fill = []
    i = 0
    while i < 4
        txt(c, 10, 22 + i * 24, rname[i], global.LV_FONT_UNSCII_8,
            systemmonitor_C_TEXT, 0)
        systemmonitor_mval.push(txt(c, i == 3 ? 100 : 170, 22 + i * 24, "-",
            global.LV_FONT_UNSCII_8, systemmonitor_C_MUTED,
            i == 3 ? 200 : 120))
        var track = caja(c, 10, 36 + i * 24, 280, 7,
                         systemmonitor_C_TRACK, 999)
        var f = caja(track, 0, 0, 0, 7, rcol[i], 999)
        systemmonitor_fill.push(f)
        i = i + 1
    end

    # procesos activos: 4 filas fijas + indicador pagina/total
    c = card(root, 10, 372, 300, 98)
    txt(c, 10, 4, "Procesos activos", global.LV_FONT_UNSCII_8,
        systemmonitor_C_MUTED, 0)
    procPag = txt(c, 250, 4, "1/1", global.LV_FONT_UNSCII_8,
                  systemmonitor_C_MUTED, 0)
    txt(c, 10, 20, "Proceso", global.LV_FONT_UNSCII_8,
        systemmonitor_C_MUTED, 0)
    txt(c, 170, 20, "CPU", global.LV_FONT_UNSCII_8,
        systemmonitor_C_MUTED, 0)
    txt(c, 224, 20, "RAM", global.LV_FONT_UNSCII_8,
        systemmonitor_C_MUTED, 0)
    var box = uiutil.caja(root, 10, 404, 280, 60, systemmonitor_C_CARD)
    global.lv_set_bg_opa(box, 0, global.LV_PART_MAIN)
    global.lv_clear_flag(box, 2)
    global.lv_add_flag(box, 2)
    registrar(box, 100)
    systemmonitor_pName = []
    systemmonitor_pCpu = []
    systemmonitor_pRam = []
    i = 0
    while i < 4
        var y = i * 14
        systemmonitor_pName.push(txt(box, 0, y, "-",
            global.LV_FONT_UNSCII_8, systemmonitor_C_TEXT, 0))
        systemmonitor_pCpu.push(txt(box, 170, y, "-",
            global.LV_FONT_UNSCII_8, systemmonitor_C_OK, 0))
        systemmonitor_pRam.push(txt(box, 224, y, "-",
            global.LV_FONT_UNSCII_8, systemmonitor_C_MUTED, 0))
        if i < 3
            var ln = uiutil.caja(box, 0, y + 12, 280, 1,
                                 systemmonitor_C_LINE)
            global.lv_clear_flag(ln, 2)
        end
        i = i + 1
    end

    tickn = 0
    pausa = 0
    procPagina = 0
    systemmonitor_last = global.berry_millis()
    medir_cpu()
    medir_mem()
    medir_bat()
    medir_red()
    refrescar()
end

systemmonitor.tick = def (h)
    if h != 0
        var i = 0
        var accion = -1
        while i < size(systemmonitor_H)
            if h == systemmonitor_H[i]
                accion = systemmonitor_A[i]
                break
            end
            i = i + 1
        end
        if accion == 100
            var x = global.lv_event_point_x()
            if x < 160
                if procPagina > 0 procPagina = procPagina - 1 end
            else
                if procPagina < procPags - 1 procPagina = procPagina + 1 end
            end
            pintar_procs()
        else
            pausa = pausa == 0 ? 1 : 0
        end
        return
    end
    var ahora = global.berry_millis()
    if ahora - systemmonitor_last < 1000 return end
    systemmonitor_last = ahora
    if pausa == 1 return end
    medir_cpu()
    medir_mem()
    medir_bat()
    medir_red()
    refrescar()
end

systemmonitor.destroy = def ()
    systemmonitor_H = []
    systemmonitor_A = []
    systemmonitor_ringv = []
    systemmonitor_sub = []
    systemmonitor_mval = []
    systemmonitor_fill = []
    systemmonitor_arcos = []
    systemmonitor_pName = []
    systemmonitor_pCpu = []
    systemmonitor_pRam = []
    systemmonitor_procIds = []
    systemmonitor_procPct = []
    procPagina = 0
    tickn = 0
    pausa = 0
    systemmonitor_last = 0
end

return systemmonitor
