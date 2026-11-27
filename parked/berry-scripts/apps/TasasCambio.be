# TasasCambio.be — réplica de ui/app_tasas-cambio.c.
# Diseño de tasas-cambio-maqueta.html: cuatro tarjetas de tasas y
# calculadora de conversión.  LVGL en Berry no expone textarea/keyboard,
# así que el campo se edita con un teclado numérico propio.
import global
import uiutil

tasascambio = module("TasasCambio")

var tasascambio_COL_FONDO = 0x0B0E11
var tasascambio_COL_CARD  = 0x1E2329
var tasascambio_COL_INNER = 0x141920
var tasascambio_COL_TEXTO = 0xEAECEF
var tasascambio_COL_MUTED = 0x848E9C
var tasascambio_COL_YELL  = 0xF0B90B
var tasascambio_COL_GREEN = 0x0ECB81
var tasascambio_COL_RED   = 0xF6465D
var tasascambio_COL_LINE  = 0x2B3139

var tasascambio_N_WID = 4
var tasascambio_CUR_NOM = ["USD", "EUR", "USDT", "PAR"]
var tasascambio_RATE_TAG = ["BCV", "BCV", "PAR", "USDT"]
var tasascambio_RATE_SUB = ["Dolar Oficial", "Euro Oficial",
                            "Paralelo", "Best Buy"]
var tasascambio_RATE_PAIR = ["USD / VES", "EUR / VES",
                             "USD / VES", "USDT / VES"]
var tasascambio_KEYS = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "0",
            ".", "BOR", "OK"]

var tasascambio_H = []
var tasascambio_A = []
var lEstado, lIn, lInputCur, lResLbl, lRes, lRate, lMonto
var tasascambio_precio = []
var tasascambio_sel = []
var tasascambio_dir = []
# centésimas de VES: 918.7662 -> 91877, etc.
var tasascambio_valores = [91877, 100907, 109795, 110126]
var cur, dirAct
var tasascambio_montoTxt = "1"
var panel, teclas = []
var tickn, last, pending, pendingAt, lastRefresh, rnd = 0x2468ACE

def registrar(h, accion)
    tasascambio_H.push(h)
    tasascambio_A.push(accion)
end

def txt(p, x, y, s, fuente, color, ancho)
    var o = uiutil.lbl(p, x, y, s, fuente, color)
    global.lv_clear_flag(o, 2)
    if ancho > 0 global.lv_set_width(o, ancho) end
    return o
end

def rect(p, x, y, w, h, color)
    var o = uiutil.caja(p, x, y, w, h, color)
    global.lv_clear_flag(o, 2)
    global.lv_set_border_width(o, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(o, tasascambio_COL_LINE, global.LV_PART_MAIN)
    global.lv_set_radius(o, 10, global.LV_PART_MAIN)
    return o
end

# Formato es-VE: 1.009,07 — todo en enteros (centésimas).
def fmt(cents)
    var s = global.berry_itoa(cents / 100)
    var r = ""
    var i = 0
    var len = size(s)
    while i < len
        if i > 0 && (len - i) % 3 == 0 r = r + "." end
        r = r + s[i]
        i = i + 1
    end
    var f = cents % 100
    var fs = f < 10 ? "0" + global.berry_itoa(f) : global.berry_itoa(f)
    return r + "," + fs
end

# Cuatro decimales para el sentido inverso (Bs -> Divisa).
def fmt4(v)
    var s = global.berry_itoa(v / 10000)
    var r = ""
    var i = 0
    var len = size(s)
    while i < len
        if i > 0 && (len - i) % 3 == 0 r = r + "." end
        r = r + s[i]
        i = i + 1
    end
    var f = v % 10000
    var fs = ""
    if f < 1000 fs = fs + "0" end
    if f < 100 fs = fs + "0" end
    if f < 10 fs = fs + "0" end
    fs = fs + global.berry_itoa(f)
    return r + "," + fs
end

def monto_cent()
    var i = 0
    var ent = 0
    var frac = 0
    var mult = 10
    var enFrac = 0
    while i < size(tasascambio_montoTxt)
        var ch = tasascambio_montoTxt[i]
        if ch == "."
            enFrac = 1
        elif ch >= "0" && ch <= "9"
            var d = int(ch)
            if enFrac == 0
                ent = ent * 10 + d
            else
                if mult <= 100 frac = frac + d * (100 / mult) end
                mult = mult * 10
            end
        end
        i = i + 1
    end
    return ent * 100 + frac
end

def set_dir(d)
    dirAct = d
    var i = 0
    while i < 2
        global.lv_set_bg_color(tasascambio_dir[i],
            i == d ? 0x1C3A31 : tasascambio_COL_INNER, global.LV_PART_MAIN)
        i = i + 1
    end
end

def calcular()
    var amount = monto_cent()
    var rate = tasascambio_valores[cur]
    var sym = cur == 3 ? "USD" : tasascambio_CUR_NOM[cur]
    global.lv_label_set_text(lInputCur, dirAct == 0 ? sym : "VES")
    global.lv_label_set_text(lMonto, tasascambio_montoTxt)
    if dirAct == 0
        var res = amount * rate / 100
        global.lv_label_set_text(lIn, "Monto en " +
            (cur == 3 ? "USD Paralelo" : sym))
        global.lv_label_set_text(lResLbl, "Resultado en Bolivares (VES)")
        global.lv_label_set_text(lRes, "Bs " + fmt(res))
    else
        var res4 = rate > 0 ? amount * 10000 / rate : 0
        global.lv_label_set_text(lIn, "Monto en Bolivares")
        global.lv_label_set_text(lResLbl, "Resultado en " + sym)
        global.lv_label_set_text(lRes, fmt4(res4) + " " + sym)
    end
    global.lv_label_set_text(lRate, "1 " +
        (cur == 3 ? "USD (Paralelo)" : sym) + " = " + fmt(rate) + " VES")
end

def actualizar_precios()
    var i = 0
    while i < tasascambio_N_WID
        global.lv_label_set_text(tasascambio_precio[i],
                                 fmt(tasascambio_valores[i]))
        i = i + 1
    end
end

def show_panel(v)
    if v == 1
        global.lv_clear_flag(panel, global.LV_FLAG_HIDDEN)
    else
        global.lv_add_flag(panel, global.LV_FLAG_HIDDEN)
    end
end

def borrar_monto()
    var s = ""
    var i = 0
    while i < size(tasascambio_montoTxt) - 1
        s = s + tasascambio_montoTxt[i]
        i = i + 1
    end
    tasascambio_montoTxt = size(s) > 0 ? s : "0"
end

def tecla(k)
    if k == 12
        show_panel(0)
        return
    end
    if k == 11
        borrar_monto()
    elif k == 10
        if size(tasascambio_montoTxt) < 16
            var i = 0
            var tiene = 0
            while i < size(tasascambio_montoTxt)
                if tasascambio_montoTxt[i] == "." tiene = 1 end
                i = i + 1
            end
            if tiene == 0 tasascambio_montoTxt = tasascambio_montoTxt + "." end
        end
    elif size(tasascambio_montoTxt) < 16
        tasascambio_montoTxt = tasascambio_montoTxt + tasascambio_KEYS[k]
    end
    calcular()
end

tasascambio.setup = def (root)
    tasascambio_H = []
    tasascambio_A = []
    global.lv_set_bg_color(root, tasascambio_COL_FONDO, global.LV_PART_MAIN)

    txt(root, 10, 8, "Tasas VE", global.LV_FONT_MONTSERRAT_14,
        tasascambio_COL_YELL, 0)
    lEstado = txt(root, 196, 4, "", global.LV_FONT_UNSCII_8,
                  tasascambio_COL_MUTED, 110)

    # 4 tarjetas
    tasascambio_precio = []
    tasascambio_sel = []
    var i = 0
    while i < tasascambio_N_WID
        var x = 6 + (i % 2) * 156
        var y = 32 + (i / 2) * 54
        var tagcol = i == 0 ? tasascambio_COL_YELL :
                     i == 2 ? tasascambio_COL_RED : tasascambio_COL_GREEN
        rect(root, x, y, 152, 50, tasascambio_COL_CARD)
        txt(root, x + 5, y + 3, tasascambio_RATE_PAIR[i],
            global.LV_FONT_UNSCII_8, tasascambio_COL_MUTED, 0)
        txt(root, x + 100, y + 3, tasascambio_RATE_TAG[i],
            global.LV_FONT_UNSCII_8, tagcol, 0)
        tasascambio_precio.push(txt(root, x + 5, y + 16,
            fmt(tasascambio_valores[i]), global.LV_FONT_MONTSERRAT_14,
            tasascambio_COL_TEXTO, 0))
        txt(root, x + 5, y + 35, tasascambio_RATE_SUB[i],
            global.LV_FONT_UNSCII_8, tasascambio_COL_MUTED, 0)
        i = i + 1
    end

    # calculadora
    txt(root, 8, 146, "Calculadora de conversion",
        global.LV_FONT_MONTSERRAT_14, tasascambio_COL_TEXTO, 0)
    txt(root, 214, 150, "VES <> Divisa", global.LV_FONT_UNSCII_8,
        tasascambio_COL_MUTED, 0)
    tasascambio_dir = []
    tasascambio_dir.push(rect(root, 6, 168, 152, 26, tasascambio_COL_INNER))
    tasascambio_dir.push(rect(root, 162, 168, 152, 26, tasascambio_COL_INNER))
    global.lv_add_flag(tasascambio_dir[0], 2)
    global.lv_add_flag(tasascambio_dir[1], 2)
    registrar(tasascambio_dir[0], 4)
    registrar(tasascambio_dir[1], 5)
    txt(root, 18, 173, "Divisa -> Bs", global.LV_FONT_UNSCII_8,
        tasascambio_COL_MUTED, 0)
    txt(root, 174, 173, "Bs -> Divisa", global.LV_FONT_UNSCII_8,
        tasascambio_COL_MUTED, 0)
    set_dir(0)

    i = 0
    while i < tasascambio_N_WID
        var x = 6 + i * 78
        var b = rect(root, x, 200, 72, 24, tasascambio_COL_INNER)
        global.lv_add_flag(b, 2)
        registrar(b, i)
        tasascambio_sel.push(b)
        txt(root, x + 24, 205, tasascambio_CUR_NOM[i],
            global.LV_FONT_UNSCII_8, tasascambio_COL_MUTED, 0)
        i = i + 1
    end
    global.lv_set_bg_color(tasascambio_sel[0], 0x3A3320, global.LV_PART_MAIN)

    lIn = txt(root, 8, 232, "Monto en USD", global.LV_FONT_UNSCII_8,
              tasascambio_COL_MUTED, 0)
    rect(root, 6, 248, 250, 38, tasascambio_COL_INNER)
    var campo = uiutil.caja(root, 14, 251, 172, 32, tasascambio_COL_INNER)
    global.lv_clear_flag(campo, 2)
    global.lv_add_flag(campo, 2)
    registrar(campo, 50)
    lMonto = txt(campo, 0, 0, tasascambio_montoTxt,
                 global.LV_FONT_MONTSERRAT_14, tasascambio_COL_TEXTO, 172)
    global.lv_set_align(lMonto, global.LV_ALIGN_CENTER)
    lInputCur = txt(root, 192, 258, "USD", global.LV_FONT_MONTSERRAT_14,
                    tasascambio_COL_YELL, 0)
    var sw = rect(root, 260, 248, 54, 38, tasascambio_COL_CARD)
    global.lv_add_flag(sw, 2)
    registrar(sw, 6)
    txt(root, 272, 258, "<->", global.LV_FONT_UNSCII_8,
        tasascambio_COL_YELL, 0)

    rect(root, 6, 298, 308, 132, tasascambio_COL_INNER)
    lResLbl = txt(root, 14, 305, "Resultado en Bolivares (VES)",
                  global.LV_FONT_UNSCII_8, tasascambio_COL_MUTED, 0)
    lRes = txt(root, 14, 324, "Bs 918,77", global.LV_FONT_MONTSERRAT_18,
               tasascambio_COL_GREEN, 290)
    lRate = txt(root, 14, 380, "1 USD = 918,77 VES",
                global.LV_FONT_UNSCII_8, tasascambio_COL_MUTED, 290)

    # teclado numérico propio: El C usa lv_keyboard de 320x170 abajo.
    panel = uiutil.caja(root, 0, 310, 320, 170, tasascambio_COL_FONDO)
    global.lv_clear_flag(panel, 2)
    global.lv_add_flag(panel, global.LV_FLAG_HIDDEN)
    teclas = []
    i = 0
    while i < size(tasascambio_KEYS)
        var col = i % 4
        var row = i / 4
        var b = rect(panel, 8 + col * 78, 6 + row * 40, 72, 36,
                     tasascambio_COL_CARD)
        global.lv_add_flag(b, 2)
        registrar(b, 100 + i)
        teclas.push(b)
        txt(panel, 8 + col * 78, 14 + row * 40, tasascambio_KEYS[i],
            global.LV_FONT_MONTSERRAT_14, tasascambio_COL_TEXTO, 0)
        i = i + 1
    end

    cur = 0
    dirAct = 0
    tasascambio_montoTxt = "1"
    tickn = 0
    pending = 0
    last = global.berry_millis()
    lastRefresh = last
    calcular()
end

tasascambio.tick = def (h)
    if h != 0
        var i = 0
        var accion = -1
        while i < size(tasascambio_H)
            if h == tasascambio_H[i]
                accion = tasascambio_A[i]
                break
            end
            i = i + 1
        end
        if accion < 0 return end
        if accion <= 3
            cur = accion
            i = 0
            while i < tasascambio_N_WID
                global.lv_set_bg_color(tasascambio_sel[i],
                    i == cur ? 0x3A3320 : tasascambio_COL_INNER,
                    global.LV_PART_MAIN)
                i = i + 1
            end
            calcular()
        elif accion == 4 || accion == 5
            set_dir(accion - 4)
            calcular()
        elif accion == 6
            set_dir(dirAct == 0 ? 1 : 0)
            calcular()
        elif accion == 50
            show_panel(1)
        elif accion >= 100
            tecla(accion - 100)
        end
        return
    end
    var ahora = global.berry_millis()
    if ahora - last < 1000 return end
    last = ahora
    tickn = tickn + 1
    if pending == 1 && ahora - pendingAt >= 1000
        var i = 0
        while i < tasascambio_N_WID
            rnd = (rnd * 1103515245 + 12345) % 2147483647
            var delta = (rnd % 21) - 10
            tasascambio_valores[i] = tasascambio_valores[i] + delta
            i = i + 1
        end
        actualizar_precios()
        global.lv_label_set_text(lEstado, "")
        pending = 0
        calcular()
    end
    if ahora - lastRefresh >= 15000 && pending == 0
        lastRefresh = ahora
        pendingAt = ahora
        pending = 1
        global.lv_label_set_text(lEstado, "Actualizando...")
    end
end

tasascambio.destroy = def ()
    tasascambio_H = []
    tasascambio_A = []
    tasascambio_precio = []
    tasascambio_sel = []
    tasascambio_dir = []
    teclas = []
    cur = 0
    dirAct = 0
    tasascambio_montoTxt = "1"
    tickn = 0
    pending = 0
    last = 0
end

return tasascambio
