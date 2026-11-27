# CalcGraficadora.be — replica de app_calculadora-graficadora.c.
# El canvas de la vista C se sustituye por un pool fijo de puntos.
import global
import string
import uiutil

CalcGraficadora = module("CalcGraficadora")

var cg_BG1 = 0x121b2f
var cg_BG2 = 0x0b1220
var cg_BAR_BD = 0x2a3444
var cg_TEXTO = 0xeaf2ff
var cg_MUTED = 0x9fb3d1
var cg_GRAF = 0x08101d
var cg_GRAF_BD = 0x2a3444
var cg_REJILLA = 0x182231
var cg_EJE = 0x5a6676
var cg_BTN = 0x202b3d
var cg_BTN_BD = 0x2a3649
var cg_KEYBG = 0x0e1726

var cg_GW = 280
var cg_GH = 230
var cg_GX = 20
var cg_GY = 100
var cg_COLORS = [0x4da3ff, 0x34d399, 0xfb7185, 0xfbbF24,
                 0xa78bfa, 0x38bdf8, 0xf472b6, 0x4ade80]

var cg_eqs = []
var cg_neq = 0
var cg_edit_idx = -1
var cg_xr = 10
var cg_yr = 5
var cg_nueva = ""
var cv_graf = 0
var cg_rx_l = 0
var cg_panel = 0
var cg_expr_l = 0
var cg_puntos = []
var cg_filas = []
var cg_botones_fila = []
var cg_hbtn = []
var cg_hacc = []

def cg_seno(x)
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

def cg_coseno(x)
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

def cg_raiz(x)
    if x <= 0 return 0.0 end
    var g = x
    var i = 0
    while i < 20
        g = (g + x / g) / 2.0
        i = i + 1
    end
    return g
end

def cg_token(tk, xv)
    if tk == "x" || tk == "X" return xv end
    if tk == "pi" return 3.14159265 end
    if tk == "e" return 2.71828183 end
    var p = string.split(tk, "x")
    if size(p) > 1 && size(p[0]) > 0
        var n = real(p[0])
        if n != nil return n * xv end
    end
    var v = real(tk)
    if v == nil return 0.0 end
    return v
end

def cg_tokens(e)
    var s = string.replace(e, "(", " ( ")
    s = string.replace(s, ")", " ) ")
    s = string.replace(s, "+", " + ")
    s = string.replace(s, "-", " - ")
    s = string.replace(s, "*", " * ")
    s = string.replace(s, "/", " / ")
    s = string.replace(s, "^", " ^ ")
    return string.split(s, " ")
end

def cg_aplicar(vals, ops, cual)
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

def cg_eval(e, xv)
    var tk = cg_tokens(e)
    var vals = []
    var ops = []
    var i = 0
    while i < size(tk)
        var t = tk[i]
        if t == "+" || t == "-" || t == "*" || t == "/" || t == "^"
            ops.push(t)
        elif t == "(" || t == ")"
            # los parentesis solo agrupan, la precedencia los respeta
        elif t == "sin" || t == "cos" || t == "tan" || t == "sqrt" || t == "abs"
            var a = 0.0
            if i + 2 < size(tk) a = cg_token(tk[i + 2], xv) end
            if t == "sin"
                vals.push(cg_seno(a))
            elif t == "cos"
                vals.push(cg_coseno(a))
            elif t == "tan"
                var c = cg_coseno(a)
                vals.push(c == 0 ? 0.0 : cg_seno(a) / c)
            elif t == "sqrt"
                vals.push(cg_raiz(a))
            else
                vals.push(a < 0 ? -a : a)
            end
            i = i + 2
        else
            vals.push(cg_token(t, xv))
        end
        i = i + 1
    end
    if size(vals) == 0 return 0.0 end
    cg_aplicar(vals, ops, "^")
    cg_aplicar(vals, ops, "*")
    cg_aplicar(vals, ops, "/")
    cg_aplicar(vals, ops, "+")
    cg_aplicar(vals, ops, "-")
    if size(vals) == 0 return 0.0 end
    return vals[0]
end

def cg_repintar()
    global.lv_label_set_text(cg_rx_l, "X:[-" + global.berry_itoa(cg_xr) + "," +
                             global.berry_itoa(cg_xr) + "] Y:[-" +
                             global.berry_itoa(cg_yr) + "," + global.berry_itoa(cg_yr) + "]")
    var i = 0
    while i < size(cg_puntos)
        global.lv_add_flag(cg_puntos[i], global.LV_FLAG_HIDDEN)
        i = i + 1
    end
    i = 0
    while i < 8
        global.lv_add_flag(cg_filas[i], global.LV_FLAG_HIDDEN)
        i = i + 1
    end
    var np = 0
    i = 0
    while i < cg_neq
        global.lv_clear_flag(cg_filas[i * 3], global.LV_FLAG_HIDDEN)
        global.lv_label_set_text(cg_filas[i * 3 + 1], cg_eqs[i])
        global.lv_set_bg_color(cg_filas[i * 3 + 2], cg_COLORS[i % 8], global.LV_PART_MAIN)
        var j = 0
        while j < 24 && np < size(cg_puntos)
            var x = -cg_xr + 2.0 * cg_xr * j / 23.0
            var y = cg_eval(cg_eqs[i], x)
            var py = (cg_yr - y) * cg_GH / (2.0 * cg_yr)
            if py < -2 py = -2 end
            if py > cg_GH + 2 py = cg_GH + 2 end
            global.lv_set_pos(cg_puntos[np], j * 12, py)
            global.lv_set_bg_color(cg_puntos[np], cg_COLORS[i % 8], global.LV_PART_MAIN)
            global.lv_clear_flag(cg_puntos[np], global.LV_FLAG_HIDDEN)
            np = np + 1
            j = j + 1
        end
        i = i + 1
    end
end

def cg_abrir_panel(idx)
    cg_edit_idx = idx
    cg_nueva = idx >= 0 ? cg_eqs[idx] : ""
    global.lv_label_set_text(cg_expr_l, cg_nueva == "" ? "..." : cg_nueva)
    global.lv_clear_flag(cg_panel, global.LV_FLAG_HIDDEN)
end

def cg_aceptar()
    if size(cg_nueva) == 0 return end
    if cg_edit_idx >= 0
        cg_eqs[cg_edit_idx] = cg_nueva
    else
        if cg_neq >= 8 return end
        cg_eqs[cg_neq] = cg_nueva
        cg_neq = cg_neq + 1
    end
    global.lv_add_flag(cg_panel, global.LV_FLAG_HIDDEN)
    cg_repintar()
end

def cg_reg(h, acc)
    cg_hbtn.push(h)
    cg_hacc.push(acc)
end

def cg_boton(p, x, y, w, h, txt, fuente, bg, radio, acc)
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
    var l = global.lv_label_create(b)
    global.lv_remove_style_all(l)
    global.lv_clear_flag(l, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(l, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_label_set_font(l, fuente)
    global.lv_label_set_color(l, cg_TEXTO, global.LV_PART_MAIN)
    global.lv_label_set_text(l, txt)
    if fuente == global.LV_FONT_UNSCII_8
        global.lv_set_pos(l, 0, 4)
    else
        global.lv_set_align(l, global.LV_ALIGN_CENTER)
    end
    cg_hbtn.push(b)
    cg_hacc.push(acc)
    cg_hbtn.push(l)
    cg_hacc.push(acc)
    return b
end

CalcGraficadora.setup = def (root)
    cg_hbtn.resize(0)
    cg_hacc.resize(0)
    cg_eqs.resize(8)
    cg_puntos.resize(240)
    cg_filas.resize(24)
    cg_botones_fila.resize(8)

    uiutil.fondo(root, cg_BG1)
    uiutil.caja(root, 0, 160, 320, 160, 0x101827)
    uiutil.caja(root, 0, 320, 320, 160, cg_BG2)

    var bar = uiutil.caja(root, 0, 0, 320, 34, cg_BG2)
    uiutil.caja(root, 0, 33, 320, 1, cg_BAR_BD)
    uiutil.lbl(bar, 10, 10, "Graficadora", global.LV_FONT_MONTSERRAT_14, cg_TEXTO)
    uiutil.lbl(bar, 250, 10, "y=f(x)", global.LV_FONT_UNSCII_8, cg_MUTED)

    cv_graf = uiutil.caja(root, cg_GX, cg_GY, cg_GW, cg_GH, cg_GRAF)
    var k = 24
    while k < cg_GW
        uiutil.caja(cv_graf, k, 0, 1, cg_GH, cg_REJILLA)
        k = k + 24
    end
    k = 24
    while k < cg_GH
        uiutil.caja(cv_graf, 0, k, cg_GW, 1, cg_REJILLA)
        k = k + 24
    end
    uiutil.caja(cv_graf, 0, cg_GH / 2, cg_GW, 2, cg_EJE)
    uiutil.caja(cv_graf, cg_GW / 2, 0, 2, cg_GH, cg_EJE)

    var i = 0
    while i < 240
        var p = uiutil.caja(cv_graf, 0, 0, 2, 2, cg_COLORS[0])
        global.lv_add_flag(p, global.LV_FLAG_HIDDEN)
        cg_puntos[i] = p
        i = i + 1
    end

    cg_rx_l = uiutil.lbl(root, 10, cg_GY + cg_GH + 4, "", global.LV_FONT_UNSCII_8, cg_MUTED)

    var ctl = ["+", "-", "Agregar"]
    i = 0
    while i < 3
        cg_boton(root, 10 + i * 104, 432, 98, 36, ctl[i], global.LV_FONT_MONTSERRAT_14, cg_BTN, 10, i)
        i = i + 1
    end

    cg_panel = uiutil.caja(root, 8, 90, 304, 160, cg_KEYBG)
    global.lv_set_border_color(cg_panel, cg_BAR_BD, global.LV_PART_MAIN)
    global.lv_set_border_width(cg_panel, 1, global.LV_PART_MAIN)
    global.lv_set_radius(cg_panel, 10, global.LV_PART_MAIN)
    uiutil.lbl(cg_panel, 10, 6, "Ecuacion y=f(x):", global.LV_FONT_MONTSERRAT_14, cg_TEXTO)
    var ta = uiutil.caja(cg_panel, 10, 26, 284, 34, 0x162136)
    global.lv_set_border_color(ta, cg_BAR_BD, global.LV_PART_MAIN)
    global.lv_set_border_width(ta, 1, global.LV_PART_MAIN)
    global.lv_set_radius(ta, 8, global.LV_PART_MAIN)
    cg_expr_l = uiutil.lbl(ta, 8, 6, "...", global.LV_FONT_MONTSERRAT_14, cg_TEXTO)

    var syms = ["^", "*", "/", "(", ")", "sin", "cos", "tan", "sqrt", "abs"]
    i = 0
    while i < 10
        cg_boton(cg_panel, 4 + (i % 5) * 58, 64 + (i / 5) * 26, 54, 22,
                 syms[i], global.LV_FONT_UNSCII_8, 0x2a3a52, 4, 3 + i)
        i = i + 1
    end
    cg_boton(cg_panel, 8, 116, 138, 30, "OK", global.LV_FONT_MONTSERRAT_14, 0x1b5e3a, 8, 13)
    global.lv_set_pos(cg_hbtn[size(cg_hbtn) - 1], 0, 7)
    cg_boton(cg_panel, 156, 116, 138, 30, "Cancelar", global.LV_FONT_MONTSERRAT_14, 0x3a4557, 8, 14)
    global.lv_set_pos(cg_hbtn[size(cg_hbtn) - 1], 0, 7)

    i = 0
    while i < 8
        var f = uiutil.caja(root, 10, 40 + i * 26, 296, 26, 0x141f30)
        global.lv_set_radius(f, 6, global.LV_PART_MAIN)
        global.lv_set_border_color(f, 0x202b3a, global.LV_PART_MAIN)
        global.lv_set_border_width(f, 1, global.LV_PART_MAIN)
        global.lv_add_flag(f, global.LV_FLAG_HIDDEN)
        cg_filas[i * 3] = f
        cg_filas[i * 3 + 1] = uiutil.lbl(f, 22, 6, "", global.LV_FONT_UNSCII_8, cg_TEXTO)
        var dot = uiutil.caja(f, 6, 8, 10, 10, cg_COLORS[i])
        global.lv_set_radius(dot, 5, global.LV_PART_MAIN)
        cg_filas[i * 3 + 2] = dot
        cg_botones_fila[i] = cg_boton(f, 260, 3, 30, 20, "X", global.LV_FONT_UNSCII_8, 0x3a4557, 4, 20 + i)
        cg_reg(f, 30 + i)
        i = i + 1
    end

    global.lv_add_flag(cg_panel, global.LV_FLAG_HIDDEN)
    cg_repintar()
    return cv_graf
end

CalcGraficadora.tick = def (h)
    if h == 0 return end
    var i = 0
    while i < size(cg_hbtn)
        if h == cg_hbtn[i]
            var acc = cg_hacc[i]
            if acc == 0
                if cg_xr > 2 cg_xr = cg_xr / 2 end
                if cg_yr > 1 cg_yr = cg_yr / 2 end
                cg_repintar()
            elif acc == 1
                if cg_xr < 100 cg_xr = cg_xr * 2 end
                if cg_yr < 50 cg_yr = cg_yr * 2 end
                cg_repintar()
            elif acc == 2
                if cg_neq < 8 cg_abrir_panel(-1) end
            elif acc >= 3 && acc <= 12
                var tok = ["^", "*", "/", "(", ")", "sin", "cos", "tan", "sqrt", "abs"][acc - 3]
                if size(cg_nueva) + size(tok) < 60
                    cg_nueva = cg_nueva + tok + " "
                end
                global.lv_label_set_text(cg_expr_l, cg_nueva)
            elif acc == 13
                cg_aceptar()
            elif acc == 14
                global.lv_add_flag(cg_panel, global.LV_FLAG_HIDDEN)
            elif acc >= 20 && acc < 28
                var k = acc - 20
                if k < cg_neq
                    var j = k
                    while j < cg_neq - 1
                        cg_eqs[j] = cg_eqs[j + 1]
                        j = j + 1
                    end
                    cg_neq = cg_neq - 1
                end
                cg_repintar()
            elif acc >= 30 && acc < 38
                cg_abrir_panel(acc - 30)
            end
            return
        end
        i = i + 1
    end
end

CalcGraficadora.destroy = def ()
    cg_neq = 0
    cg_edit_idx = -1
    cg_xr = 10
    cg_yr = 5
    cg_nueva = ""
end

return CalcGraficadora
