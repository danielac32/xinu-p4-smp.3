# CalcCientifica.be — replica de app_calculadora-cientifica.c.
import global
import string
import uiutil

CalcCientifica = module("CalcCientifica")

var cc_BG1 = 0x121b2f
var cc_BG2 = 0x0b1220
var cc_BAR_BD = 0x2a3444
var cc_TEXTO = 0xeaf2ff
var cc_MUTED = 0x9fb3d1
var cc_VERDE = 0x6ee7b7

var cc_expr = "sin(30) + sqrt(144) * 2"
var cc_res = "0"
var cc_deg = 1
var cc_segundo = 0
var cc_listo = 0
var cc_expr_l = 0
var cc_res_l = 0
var cc_modo_l = 0
var cc_deg_l = 0
var cc_hbtn = []
var cc_hval = []
var cc_valores = []

def cc_rad(x)
    return x * 3.14159265 / 180.0
end

def cc_seno(x)
    var r = x
    var term = x
    var i = 1
    while i < 9
        term = term * (-x * x) / ((2 * i) * (2 * i + 1))
        r = r + term
        i = i + 1
    end
    return r
end

def cc_coseno(x)
    var r = 1.0
    var term = 1.0
    var i = 1
    while i < 9
        term = term * (-x * x) / ((2 * i - 1) * (2 * i))
        r = r + term
        i = i + 1
    end
    return r
end

def cc_raiz(x)
    if x <= 0 return 0.0 end
    var g = x
    var i = 0
    while i < 24
        g = (g + x / g) / 2.0
        i = i + 1
    end
    return g
end

def cc_atan(x)
    if x > 1.0 return 1.57079633 - cc_atan(1.0 / x) end
    if x < -1.0 return -1.57079633 - cc_atan(1.0 / x) end
    var r = x
    var term = x
    var x2 = x * x
    var i = 1
    while i < 21
        term = term * (-x2)
        r = r + term / (2 * i + 1)
        i = i + 1
    end
    return r
end

def cc_ln(x)
    if x <= 0 return 0.0 end
    var t = (x - 1.0) / (x + 1.0)
    var r = t
    var term = t
    var t2 = t * t
    var i = 1
    while i < 21
        term = term * t2
        r = r + term / (2 * i + 1)
        i = i + 1
    end
    return 2.0 * r
end

def cc_asin(x)
    if x >= 1.0 return 1.57079633 end
    if x <= -1.0 return -1.57079633 end
    return cc_atan(x / cc_raiz(1.0 - x * x))
end

def cc_acos(x)
    return 1.57079633 - cc_asin(x)
end

def cc_factorial(x)
    if x < 0 || x > 20 return 0 end
    var r = 1
    var i = 2
    while i <= int(x)
        r = r * i
        i = i + 1
    end
    return r * 1.0
end

def cc_fmt(v)
    if v != v return "Error" end
    if v > 1.0e30 || v < -1.0e30 return "Error" end
    var neg = 0
    if v < 0
        neg = 1
        v = -v
    end
    if v == 0 return "0" end
    var e = 0
    while v >= 10.0 && e < 38
        v = v / 10.0
        e = e + 1
    end
    while v < 1.0 && e > -38
        v = v * 10.0
        e = e - 1
    end
    var esc = int(v * 100000.0 + 0.5)
    if esc >= 1000000
        esc = 100000
        e = e + 1
    end
    var dig = []
    dig.resize(6)
    var x = esc
    var i = 5
    while i >= 0
        dig[i] = x % 10
        x = x / 10
        i = i - 1
    end
    var last = 5
    while last > 0 && dig[last] == 0 last = last - 1 end
    var s = ""
    if neg == 1 s = "-" end
    if e >= 6 || e <= -5
        s = s + global.berry_itoa(dig[0])
        if last >= 1
            s = s + "."
            i = 1
            while i <= last
                s = s + global.berry_itoa(dig[i])
                i = i + 1
            end
        end
        s = s + "e"
        if e < 0
            s = s + "-"
        else
            s = s + "+"
        end
        s = s + global.berry_itoa(e < 0 ? -e : e)
    elif e >= 0
        var enteros = e + 1
        i = 0
        while i < enteros
            s = s + global.berry_itoa(dig[i])
            i = i + 1
        end
        if enteros < 6 && last >= enteros
            s = s + "."
            i = enteros
            while i <= last
                s = s + global.berry_itoa(dig[i])
                i = i + 1
            end
        end
    else
        s = s + "0."
        i = 0
        while i < -e - 1
            s = s + "0"
            i = i + 1
        end
        i = 0
        while i <= last
            s = s + global.berry_itoa(dig[i])
            i = i + 1
        end
    end
    return s
end

def cc_token(tk)
    if tk == "pi" return 3.14159265 end
    if tk == "e" return 2.71828183 end
    var partes = string.split(tk, "(")
    if size(partes) > 1
        var fn = partes[0]
        var dentro = string.split(partes[1], ")")[0]
        var x = real(dentro)
        if x == nil x = 0.0 end
        if fn == "sqrt" return cc_raiz(x) end
        if fn == "sin" return cc_seno(cc_deg ? cc_rad(x) : x) end
        if fn == "cos" return cc_coseno(cc_deg ? cc_rad(x) : x) end
        if fn == "tan"
            var c = cc_coseno(cc_deg ? cc_rad(x) : x)
            return c == 0 ? 0 : cc_seno(cc_deg ? cc_rad(x) : x) / c
        end
        if fn == "log" return cc_ln(x) / 2.30258509 end
        if fn == "ln" return cc_ln(x) end
        if fn == "asin" return cc_deg ? cc_asin(x) * 180.0 / 3.14159265 : cc_asin(x) end
        if fn == "acos" return cc_deg ? cc_acos(x) * 180.0 / 3.14159265 : cc_acos(x) end
        if fn == "atan" return cc_deg ? cc_atan(x) * 180.0 / 3.14159265 : cc_atan(x) end
        return x
    end
    var v = real(tk)
    if v == nil return 0.0 end
    return v
end

def cc_tokens(expr)
    var raw = string.split(expr, " ")
    var res = []
    var i = 0
    while i < size(raw)
        var t = raw[i]
        var partes = string.split(t, "(")
        if size(partes) > 1
            res.push(partes[0])
            res.push("(")
            var dentro = string.split(partes[1], ")")
            res.push(dentro[0])
            res.push(")")
        elif t != ")" && t != "("
            res.push(t)
        end
        i = i + 1
    end
    return res
end

def cc_aplicar(vals, ops, cual)
    var k = 0
    while k < size(ops) && size(vals) > 1
        if ops[k] == cual
            var a = vals[k]
            var b = vals[k + 1]
            var r = 0.0
            if cual == "^"
                r = 1.0
                var j = 0
                while j < b
                    r = r * a
                    j = j + 1
                end
            elif cual == "*"
                r = a * b
            elif cual == "/"
                r = b == 0 ? 0.0 : a / b
            elif cual == "-"
                r = a - b
            else
                r = a + b
            end
            vals[k] = r
            vals.remove(k + 1)
            ops.remove(k)
        else
            k = k + 1
        end
    end
end

def cc_calcular()
    var tk = cc_tokens(cc_expr)
    if size(tk) == 0
        cc_res = "Error"
        return
    end
    var vals = []
    var ops = []
    var i = 0
    var neg = 0
    while i < size(tk)
        var t = tk[i]
        if t == "+" || t == "*" || t == "/" || t == "^"
            ops.push(t)
        elif t == "-"
            if size(vals) == 0
                neg = 1 - neg
            else
                ops.push(t)
            end
        elif t == "(" || t == ")"
            # agrupan, la precedencia se aplica despues
        elif t == "!"
            if size(vals) > 0 vals[size(vals) - 1] = cc_factorial(vals[size(vals) - 1]) end
        elif t == "sin" || t == "cos" || t == "tan" || t == "sqrt" ||
             t == "log" || t == "ln" || t == "asin" || t == "acos" || t == "atan"
            var a = 0.0
            if i + 2 < size(tk) a = cc_token(tk[i + 2]) end
            var f = 0.0
            if t == "sin"
                f = cc_seno(cc_deg ? cc_rad(a) : a)
            elif t == "cos"
                f = cc_coseno(cc_deg ? cc_rad(a) : a)
            elif t == "tan"
                var c = cc_coseno(cc_deg ? cc_rad(a) : a)
                f = c == 0 ? 0.0 : cc_seno(cc_deg ? cc_rad(a) : a) / c
            elif t == "sqrt"
                f = cc_raiz(a)
            elif t == "log"
                f = cc_ln(a) / 2.30258509
            elif t == "ln"
                f = cc_ln(a)
            elif t == "asin"
                f = cc_deg ? cc_asin(a) * 180.0 / 3.14159265 : cc_asin(a)
            elif t == "acos"
                f = cc_deg ? cc_acos(a) * 180.0 / 3.14159265 : cc_acos(a)
            else
                f = cc_deg ? cc_atan(a) * 180.0 / 3.14159265 : cc_atan(a)
            end
            vals.push(f)
            i = i + 2
        else
            var v = cc_token(t)
            if neg == 1
                v = -v
                neg = 0
            end
            vals.push(v)
        end
        i = i + 1
    end
    if size(vals) == 0
        cc_res = "Error"
        return
    end
    cc_aplicar(vals, ops, "^")
    cc_aplicar(vals, ops, "*")
    cc_aplicar(vals, ops, "/")
    cc_aplicar(vals, ops, "+")
    cc_aplicar(vals, ops, "-")
    if size(ops) != 0
        cc_res = "Error"
    else
        cc_res = cc_fmt(vals[0])
    end
end

def cc_pos_texto(l, texto, ancho_car, y)
    var x = 306 - size(texto) * ancho_car
    if x < 14 x = 14 end
    global.lv_set_pos(l, x, y)
end

def cc_actualizar()
    global.lv_label_set_text(cc_expr_l, cc_expr)
    global.lv_label_set_text(cc_deg_l, cc_deg ? "DEG" : "RAD")
    global.lv_label_set_text(cc_modo_l, "")
    global.lv_label_set_text(cc_res_l, cc_listo ? cc_res : "0")
    cc_pos_texto(cc_expr_l, cc_expr, 8, 44)
    cc_pos_texto(cc_res_l, cc_listo ? cc_res : "0", 14, 68)
end

def cc_es_operador(k)
    return k == "+" || k == "-" || k == "*" || k == "/" || k == "^" || k == "%" || k == "!"
end

def cc_es_funcion(k)
    return size(k) > 1 && string.find(k, "(") > 0
end

def cc_anadir(txt)
    if cc_listo
        cc_listo = 0
        if cc_res != "Error"
            if cc_es_operador(txt)
                cc_expr = cc_res
            elif cc_es_funcion(txt)
                cc_expr = txt + cc_res + ")"
                cc_actualizar()
                return
            else
                cc_expr = ""
            end
        else
            cc_expr = ""
        end
    end
    if size(cc_expr) + size(txt) > 150 return end
    cc_expr = cc_expr + txt
    cc_actualizar()
end

def cc_tecla(k)
    if k == "AC"
        cc_expr = ""
        cc_res = "0"
        cc_listo = 0
        cc_actualizar()
        return
    end
    if k == "="
        cc_calcular()
        cc_listo = 1
        cc_actualizar()
        return
    end
    if k == "2nd"
        cc_segundo = cc_segundo == 0 ? 1 : 0
        if cc_listo cc_calcular() end
        cc_actualizar()
        return
    end
    if k == "deg"
        cc_deg = cc_deg == 0 ? 1 : 0
        if cc_listo cc_calcular() end
        cc_actualizar()
        return
    end
    if k == "1/x"
        if cc_listo && cc_res != "Error" cc_expr = cc_res end
        cc_listo = 0
        cc_expr = "1/(" + cc_expr + ")"
        cc_actualizar()
        return
    end
    if k == "sin" && cc_segundo == 1
        cc_anadir("asin(")
        return
    end
    if k == "cos" && cc_segundo == 1
        cc_anadir("acos(")
        return
    end
    if k == "tan" && cc_segundo == 1
        cc_anadir("atan(")
        return
    end
    cc_anadir(k)
end

def cc_boton(p, x, y, w, h, txt, bg, bd, fg, valor)
    var b = global.lv_obj_create(p)
    global.lv_remove_style_all(b)
    global.lv_clear_flag(b, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(b, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_set_pos(b, x, y)
    global.lv_set_size(b, w, h)
    global.lv_set_pad_all(b, 0, global.LV_PART_MAIN)
    global.lv_set_radius(b, 12, global.LV_PART_MAIN)
    global.lv_set_bg_color(b, bg, global.LV_PART_MAIN)
    global.lv_set_bg_opa(b, 255, global.LV_PART_MAIN)
    global.lv_set_border_color(b, bd, global.LV_PART_MAIN)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    var l = global.lv_label_create(b)
    global.lv_remove_style_all(l)
    global.lv_clear_flag(l, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(l, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_label_set_font(l, global.LV_FONT_MONTSERRAT_14)
    global.lv_label_set_color(l, fg, global.LV_PART_MAIN)
    global.lv_label_set_text(l, txt)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    cc_hbtn.push(b)
    cc_hval.push(valor)
    cc_hbtn.push(l)
    cc_hval.push(valor)
    return b
end

CalcCientifica.setup = def (root)
    cc_hbtn.resize(0)
    cc_hval.resize(0)
    cc_valores.resize(35)

    uiutil.fondo(root, cc_BG1)
    uiutil.caja(root, 0, 160, 320, 160, 0x101827)
    uiutil.caja(root, 0, 320, 320, 160, cc_BG2)

    var bar = uiutil.caja(root, 0, 0, 320, 34, cc_BG2)
    uiutil.caja(root, 0, 33, 320, 1, cc_BAR_BD)
    uiutil.lbl(bar, 10, 10, "Calculadora cientifica", global.LV_FONT_MONTSERRAT_14, cc_TEXTO)
    cc_deg_l = uiutil.lbl(bar, 286, 10, "DEG", global.LV_FONT_UNSCII_8, cc_MUTED)

    cc_expr_l = uiutil.lbl(root, 14, 44, "", global.LV_FONT_MONTSERRAT_14, cc_MUTED)
    global.lv_set_width(cc_expr_l, 292)
    cc_res_l = uiutil.lbl(root, 14, 68, "0", global.LV_FONT_MONTSERRAT_26, cc_TEXTO)
    global.lv_set_width(cc_res_l, 292)
    cc_modo_l = uiutil.lbl(root, 14, 112, "", global.LV_FONT_UNSCII_8, cc_VERDE)

    var txt = ["2nd", "deg", "sin", "cos", "tan",
               "x2", "sqrt", "xY", "log", "ln",
               "(", ")", "pi", "e", "AC",
               "7", "8", "9", "/", "%",
               "4", "5", "6", "*", "1/x",
               "1", "2", "3", "-", "!",
               "0", "0", ".", "+", "="]
    var val = ["2nd", "deg", "sin", "cos", "tan",
               "^2", "sqrt(", "^", "log(", "ln(",
               "(", ")", "pi", "e", "AC",
               "7", "8", "9", "/", "%",
               "4", "5", "6", "*", "1/x",
               "1", "2", "3", "-", "!",
               "0", "0", ".", "+", "="]
    var i = 0
    while i < 35
        if i == 31
            i = i + 1
        else
            var r = i / 5
            var c = i % 5
            var w = i == 30 ? 118 : 56
            var x = 8 + c * 62
            var bg = 0x202b3d
            var bd = 0x283446
            var fg = cc_TEXTO
            if r < 3
                bg = 0x1b2c43
                bd = 0x24374f
                fg = 0xc7d7f2
            end
            if val[i] == "/" || val[i] == "*" || val[i] == "-" || val[i] == "+"
                bg = 0x3a2c28
                bd = 0x5b3b2c
                fg = 0xfdbA74
            end
            if val[i] == "AC"
                bg = 0x3a242c
                bd = 0x5b3440
                fg = 0xfda4af
            end
            if val[i] == "="
                bg = 0x5584f0
                bd = 0x5584f0
                fg = 0xffffff
            end
            cc_valores[i] = val[i]
            cc_boton(root, x, 130 + r * 50, w, 44, txt[i], bg, bd, fg, i)
            i = i + 1
        end
    end
    cc_expr = "sin(30) + sqrt(144) * 2"
    cc_res = "0"
    cc_deg = 1
    cc_segundo = 0
    cc_listo = 0
    cc_actualizar()
    return root
end

CalcCientifica.tick = def (h)
    if h == 0 return end
    var i = 0
    while i < size(cc_hbtn)
        if h == cc_hbtn[i]
            cc_tecla(cc_valores[cc_hval[i]])
            return
        end
        i = i + 1
    end
end

CalcCientifica.destroy = def ()
    cc_expr = "sin(30) + sqrt(144) * 2"
    cc_res = "0"
    cc_deg = 1
    cc_segundo = 0
    cc_listo = 0
end

return CalcCientifica
