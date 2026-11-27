# Seguridad.be — réplica de ui/app_seguridad.c (panel de 6 sensores PIR).
# El C lee un snapshot UDP real; aquí IP/conexión/calidad vienen de los
# natives berry_net_connected / berry_net_ip / berry_wifi_quality y el resto
# del snapshot (RSSI, ARM, CAL, zonas, contadores y alarmas) se simula.
# Textos y colores son los del C.
import global
import uiutil

sg_seg = module("Seguridad")

var sg_COL_FONDO  = 0x0b1220
var sg_COL_TEXTO  = 0xe5e7eb
var sg_COL_MUTED  = 0x94a3b8
var sg_COL_OK     = 0x22c55e
var sg_COL_OFF    = 0xef4444
var sg_COL_MOV    = 0xf97316
var sg_COL_REPOSO = 0x3b82f6
var sg_COL_CARD   = 0x16213a

var sg_NOMBRES = ["PIR 1", "PIR 2", "PIR 3", "PIR 4", "PIR 5", "PIR 6"]

var sg_armado = 0
var sg_calibrando = 1
var sg_zonas = [0, 0, 0, 0, 0, 0]
var sg_contadores = [0, 0, 0, 0, 0, 0]
var sg_alarmas = [0, 0, 0, 0, 0, 0]
var sg_rnd = 4242
var sg_ticks = 0
var sg_ultimo = 0
var sg_ultimoRx = 0
var sg_connLbl = 0
var sg_ipLbl = 0
var sg_modoLbl = 0
var sg_zonaLbl = []
var sg_estadoLbl = []
var sg_cntLbl = []
var sg_alarmaLbl = []

def sg_dos(n)
    if n < 10 return "0" + global.berry_itoa(n) end
    return global.berry_itoa(n)
end

# snapshot simulado: una zona cambia de estado y las alarmas siguen su cuenta
# regresiva de 3 minutos, igual que el sketch maestro.
def sg_simulado()
    sg_rnd = (sg_rnd * 1103515245 + 12345) % 2147483648
    var i = int((sg_rnd >> 17) % 6)
    if sg_zonas[i] == 0
        sg_zonas[i] = 1
        sg_contadores[i] = sg_contadores[i] + 1
        sg_alarmas[i] = 180
    else
        sg_zonas[i] = 0
    end
    var j = 0
    while j < 6
        if sg_alarmas[j] > 0 sg_alarmas[j] = sg_alarmas[j] - 1 end
        j = j + 1
    end
    sg_ticks = sg_ticks + 1
    if sg_ticks % 40 == 0
        if sg_armado == 1 sg_armado = 0 else sg_armado = 1 end
    end
    sg_ultimoRx = global.berry_millis()
end

def sg_pintar()
    var conectado = global.berry_net_connected()
    if conectado == 1
        global.lv_label_set_text(sg_connLbl, "CONEXION OK")
        global.lv_label_set_color(sg_connLbl, sg_COL_OK, global.LV_PART_MAIN)
        global.lv_label_set_text(sg_ipLbl, global.berry_net_ip())
    else
        global.lv_label_set_text(sg_connLbl, "SIN CONEXION")
        global.lv_label_set_color(sg_connLbl, sg_COL_OFF, global.LV_PART_MAIN)
        global.lv_label_set_text(sg_ipLbl, "buscando pir1...")
    end

    var ahora = global.berry_millis()
    var age = 0
    if sg_ultimoRx > 0 age = (ahora - sg_ultimoRx) / 1000 end
    # berry_wifi_quality da 0..100; se convierte a dBm simulados como RSSI
    var calidad = global.berry_wifi_quality()
    if calidad < 0 calidad = 0 end
    var rssi = -100 + calidad / 2
    global.lv_label_set_text(sg_modoLbl, "RSSI " + global.berry_itoa(rssi) +
        " ARM " + (sg_armado == 1 ? "SI" : "NO") +
        " CAL " + (sg_calibrando == 1 ? "SI" : "NO") +
        " RX " + global.berry_itoa(age) + "s SRV")

    var i = 0
    while i < 6
        global.lv_label_set_text(sg_zonaLbl[i], sg_NOMBRES[i])
        if sg_zonas[i] == 1
            global.lv_label_set_text(sg_estadoLbl[i], "MOVIMIENTO")
            global.lv_label_set_color(sg_estadoLbl[i], sg_COL_MOV, global.LV_PART_MAIN)
        else
            global.lv_label_set_text(sg_estadoLbl[i], "reposo")
            global.lv_label_set_color(sg_estadoLbl[i], sg_COL_REPOSO, global.LV_PART_MAIN)
        end
        global.lv_label_set_text(sg_cntLbl[i], "cnt=" + global.berry_itoa(sg_contadores[i]))
        if sg_alarmas[i] > 0
            global.lv_label_set_text(sg_alarmaLbl[i],
                global.berry_itoa(sg_alarmas[i] / 60) + ":" + sg_dos(sg_alarmas[i] % 60))
        else
            global.lv_label_set_text(sg_alarmaLbl[i], "-")
        end
        i = i + 1
    end
end

sg_seg.setup = def (root)
    sg_zonas = [0, 0, 0, 0, 0, 0]
    sg_contadores = [0, 0, 0, 0, 0, 0]
    sg_alarmas = [0, 0, 0, 0, 0, 0]
    sg_armado = 0
    sg_calibrando = 1
    sg_rnd = 4242
    sg_ticks = 0
    sg_zonaLbl = []
    sg_estadoLbl = []
    sg_cntLbl = []
    sg_alarmaLbl = []
    sg_ultimoRx = global.berry_millis()
    sg_ultimo = sg_ultimoRx

    uiutil.caja(root, 0, 0, 320, 416, sg_COL_FONDO)
    sg_connLbl = uiutil.lbl(root, 12, 8, "SIN CONEXION",
                            global.LV_FONT_MONTSERRAT_14, sg_COL_OFF)
    sg_ipLbl = uiutil.lbl(root, 12, 28, "buscando pir1...",
                          global.LV_FONT_UNSCII_8, sg_COL_MUTED)
    sg_modoLbl = uiutil.lbl(root, 12, 44, "RSSI 0  ARM NO  CAL SI",
                            global.LV_FONT_UNSCII_8, sg_COL_MUTED)
    uiutil.lbl(root, 12, 66, "SENSOR", global.LV_FONT_UNSCII_8, sg_COL_MUTED)
    uiutil.lbl(root, 100, 66, "ESTADO", global.LV_FONT_UNSCII_8, sg_COL_MUTED)
    uiutil.lbl(root, 232, 66, "CNT", global.LV_FONT_UNSCII_8, sg_COL_MUTED)

    var i = 0
    while i < 6
        var y = 84 + i * 52
        var card = uiutil.caja(root, 8, y, 304, 48, sg_COL_CARD)
        global.lv_set_radius(card, 8, global.LV_PART_MAIN)
        sg_zonaLbl.push(uiutil.lbl(root, 16, y + 8, sg_NOMBRES[i],
                                   global.LV_FONT_MONTSERRAT_14, sg_COL_TEXTO))
        sg_estadoLbl.push(uiutil.lbl(root, 100, y + 8, "reposo",
                                     global.LV_FONT_MONTSERRAT_14, sg_COL_REPOSO))
        sg_cntLbl.push(uiutil.lbl(root, 232, y + 6, "cnt=0",
                                  global.LV_FONT_UNSCII_8, sg_COL_TEXTO))
        sg_alarmaLbl.push(uiutil.lbl(root, 232, y + 24, "-",
                                     global.LV_FONT_UNSCII_8, sg_COL_MUTED))
        i = i + 1
    end

    # el C llama a tick() justo después de crear el timer
    sg_pintar()
end

sg_seg.tick = def (h)
    if h == 0
        var ahora = global.berry_millis()
        if ahora - sg_ultimo < 500 return end
        sg_ultimo = ahora
        sg_simulado()
        sg_pintar()
    end
end

sg_seg.destroy = def ()
    sg_armado = 0
    sg_calibrando = 1
    sg_zonas = [0, 0, 0, 0, 0, 0]
    sg_contadores = [0, 0, 0, 0, 0, 0]
    sg_alarmas = [0, 0, 0, 0, 0, 0]
    sg_zonaLbl = []
    sg_estadoLbl = []
    sg_cntLbl = []
    sg_alarmaLbl = []
end

return sg_seg
