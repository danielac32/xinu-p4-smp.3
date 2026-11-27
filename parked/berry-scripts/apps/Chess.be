# Chess.be — replica de app_chess.c: paneles, tablero 8x8 y cuatro botones.
# Las piezas se muestran con letras (las fuentes no traen los glyphs del canvas C).
import global
import string
import uiutil

Chess = module("Chess")

var ch_C_BG1 = 0x121b2f
var ch_C_BG2 = 0x0b1220
var ch_C_BAR_BD = 0x2a3444
var ch_C_TEXTO = 0xeaf2ff
var ch_C_MUTED = 0x9fb3d1
var ch_C_VERDE = 0x6ee7b7
var ch_C_CLARO = 0xe8dcc5
var ch_C_OSCURO = 0x779556
var ch_C_SEL = 0xfacc15
var ch_C_HINT = 0x223018
var ch_C_BLANCA = 0xf8fafc
var ch_C_NEGRA = 0x1e293b
var ch_C_PANEL = 0x1a2539
var ch_C_BTN = 0x202b3d
var ch_C_BTN_BD = 0x2a3649

var ch_CELL = 36
var ch_t = []
var ch_undo_t = []
var ch_sel = 52
var ch_turno = 0
var ch_pausa = 0
var ch_rendido = 0
var ch_fin = 0
var ch_pistas = 0
var ch_reloj_cpu = 582
var ch_reloj_blanco = 497
var ch_ultimo = 0
var ch_casillas = []
var ch_piezas = []
var ch_hints = []
var ch_estado_l = 0
var ch_timer_cpu = 0
var ch_timer_blanco = 0
var ch_botones_l = []
var ch_hbtn = []
var ch_hacc = []

def ch_inicializar()
    var i = 0
    while i < 64
        ch_t[i] = " "
        ch_undo_t[i] = " "
        i = i + 1
    end
    var letras = ["r", "n", "b", "q", "k", "b", "n", "r"]
    var blancas = ["R", "N", "B", "Q", "K", "B", "N", "R"]
    var c = 0
    while c < 8
        ch_t[8 + c] = "p"
        ch_t[48 + c] = "P"
        c = c + 1
    end
    i = 0
    while i < 8
        ch_t[i] = letras[i]
        ch_t[56 + i] = blancas[i]
        i = i + 1
    end
    ch_t[36] = "p"
    ch_t[28] = "P"
    ch_t[12] = " "
    ch_t[52] = " "
    i = 0
    while i < 64
        ch_undo_t[i] = ch_t[i]
        i = i + 1
    end
end

def ch_color_pieza(p)
    if p >= "A" && p <= "Z" return 1 end
    if p >= "a" && p <= "z" return -1 end
    return 0
end

def ch_libre(sr, sc, dr, dc)
    var sr2 = dr > sr ? 1 : (dr < sr ? -1 : 0)
    var sc2 = dc > sc ? 1 : (dc < sc ? -1 : 0)
    var r = sr + sr2
    var c = sc + sc2
    while r != dr || c != dc
        if ch_t[r * 8 + c] != " " return 0 end
        r = r + sr2
        c = c + sc2
    end
    return 1
end

def ch_legal(sr, sc, dr, dc)
    if sr < 0 || sr > 7 || dr < 0 || dr > 7 || sc < 0 || sc > 7 || dc < 0 || dc > 7
        return 0
    end
    var p = ch_t[sr * 8 + sc]
    if p == " " || (sr == dr && sc == dc) return 0 end
    var dst = ch_t[dr * 8 + dc]
    var col = ch_color_pieza(p)
    if dst != " " && ch_color_pieza(dst) == col return 0 end
    var adr = dr > sr ? dr - sr : sr - dr
    var adc = dc > sc ? dc - sc : sc - dc
    var q = p
    # Berry no tiene sub(): se normaliza con una cadena de if.
    if p == "r" q = "R" end
    if p == "n" q = "N" end
    if p == "b" q = "B" end
    if p == "q" q = "Q" end
    if p == "k" q = "K" end
    if q == "P"
        var dir = col > 0 ? -1 : 1
        var casa = col > 0 ? 6 : 1
        if dc == sc && dst == " " && dr - sr == dir return 1 end
        if dc == sc && dst == " " && dr - sr == 2 * dir && sr == casa &&
           ch_t[(sr + dir) * 8 + sc] == " " return 1 end
        if adc == 1 && dr - sr == dir && dst != " " return 1 end
        return 0
    end
    if q == "N" return (adr == 2 && adc == 1) || (adr == 1 && adc == 2) end
    if q == "B"
        if adr != adc || adr == 0 return 0 end
        return ch_libre(sr, sc, dr, dc)
    end
    if q == "R"
        if adr != 0 && adc != 0 return 0 end
        return ch_libre(sr, sc, dr, dc)
    end
    if q == "Q"
        if adr != adc && adr != 0 && adc != 0 return 0 end
        return ch_libre(sr, sc, dr, dc)
    end
    return adr <= 1 && adc <= 1
end

def ch_mover_ficha(sr, sc, dr, dc)
    var cap = ch_t[dr * 8 + dc]
    var p = ch_t[sr * 8 + sc]
    ch_t[dr * 8 + dc] = p
    ch_t[sr * 8 + sc] = " "
    if p == "P" && dr == 0 ch_t[dr * 8 + dc] = "Q" end
    if p == "p" && dr == 7 ch_t[dr * 8 + dc] = "q" end
    if cap == "K" || cap == "k" ch_fin = 1 end
end

def ch_relojes()
    var mc = ch_reloj_cpu / 60
    var sc_ = ch_reloj_cpu % 60
    var mb = ch_reloj_blanco / 60
    var sb_ = ch_reloj_blanco % 60
    var a = mc < 10 ? "0" + global.berry_itoa(mc) : global.berry_itoa(mc)
    var b = sc_ < 10 ? "0" + global.berry_itoa(sc_) : global.berry_itoa(sc_)
    var c = mb < 10 ? "0" + global.berry_itoa(mb) : global.berry_itoa(mb)
    var d = sb_ < 10 ? "0" + global.berry_itoa(sb_) : global.berry_itoa(sb_)
    global.lv_label_set_text(ch_timer_cpu, a + ":" + b)
    global.lv_label_set_text(ch_timer_blanco, c + ":" + d)
end

def ch_dibujar()
    var i = 0
    while i < 64
        var r = i / 8
        var c = i % 8
        var sq = (r + c) & 1 ? ch_C_OSCURO : ch_C_CLARO
        global.lv_set_bg_color(ch_casillas[i], sq, global.LV_PART_MAIN)
        if i == ch_sel
            global.lv_set_border_width(ch_casillas[i], 3, global.LV_PART_MAIN)
            global.lv_set_border_color(ch_casillas[i], ch_C_SEL, global.LV_PART_MAIN)
        else
            global.lv_set_border_width(ch_casillas[i], 0, global.LV_PART_MAIN)
        end
        var p = ch_t[i]
        if p == " "
            global.lv_label_set_text(ch_piezas[i], "")
            global.lv_add_flag(ch_hints[i], global.LV_FLAG_HIDDEN)
        else
            var col = p >= "A" && p <= "Z" ? ch_C_BLANCA : ch_C_NEGRA
            global.lv_label_set_text(ch_piezas[i], p)
            global.lv_label_set_color(ch_piezas[i], col, global.LV_PART_MAIN)
            global.lv_add_flag(ch_hints[i], global.LV_FLAG_HIDDEN)
        end
        i = i + 1
    end
    if ch_pistas == 1 && ch_sel >= 0
        i = 0
        while i < 64
            if ch_legal(ch_sel / 8, ch_sel % 8, i / 8, i % 8)
                global.lv_clear_flag(ch_hints[i], global.LV_FLAG_HIDDEN)
            end
            i = i + 1
        end
    end
end

def ch_cpu_juega()
    var mr = -1
    var mc = -1
    var mdr = -1
    var mdc = -1
    var mejor = -1
    var valor = -1
    var nodos = 0
    var r = 0
    while r < 8 && nodos < 4096
        var c = 0
        while c < 8 && nodos < 4096
            var p = ch_t[r * 8 + c]
            if p >= "a" && p <= "z"
                var dr = 0
                while dr < 8 && nodos < 4096
                    var dc = 0
                    while dc < 8 && nodos < 4096
                        if ch_legal(r, c, dr, dc) == 1
                            nodos = nodos + 1
                            var cap = ch_t[dr * 8 + dc]
                            var v = cap == " " ? 0 : 3
                            v = v + (7 - dr) + (mc + r + c + dc) % 3
                            if v > valor
                                valor = v
                                mr = r
                                mc = c
                                mdr = dr
                                mdc = dc
                            end
                        end
                        dc = dc + 1
                    end
                    dr = dr + 1
                end
            end
            c = c + 1
        end
        r = r + 1
    end
    if mr >= 0
        ch_mover_ficha(mr, mc, mdr, mdc)
        if ch_reloj_cpu > 0 ch_reloj_cpu = ch_reloj_cpu - 1 end
    end
    if ch_fin == 1
        global.lv_label_set_text(ch_estado_l, "Ganaste")
    else
        var rey = 0
        r = 0
        while r < 8
            c = 0
            while c < 8
                if ch_t[r * 8 + c] == "K" rey = 1 end
                c = c + 1
            end
            r = r + 1
        end
        if rey == 0
            ch_fin = 1
            global.lv_label_set_text(ch_estado_l, "CPU gana")
        end
    end
    ch_relojes()
end

def ch_celda(i)
    if ch_pausa == 1 || ch_rendido == 1 || ch_fin == 1 || ch_turno != 0 return end
    var r = i / 8
    var c = i % 8
    if ch_sel < 0
        if ch_t[i] >= "A" && ch_t[i] <= "Z"
            ch_sel = i
            ch_dibujar()
        end
        return
    end
    if i == ch_sel
        ch_sel = -1
        ch_dibujar()
        return
    end
    if ch_legal(ch_sel / 8, ch_sel % 8, r, c) == 0
        ch_sel = ch_t[i] >= "A" && ch_t[i] <= "Z" ? i : -1
        ch_dibujar()
        return
    end
    var j = 0
    while j < 64
        ch_undo_t[j] = ch_t[j]
        j = j + 1
    end
    ch_mover_ficha(ch_sel / 8, ch_sel % 8, r, c)
    ch_sel = -1
    ch_turno = 1
    global.lv_label_set_text(ch_estado_l, "CPU piensa...")
    ch_dibujar()
    if ch_fin == 0 ch_cpu_juega() end
    ch_turno = 0
    if ch_fin == 0 global.lv_label_set_text(ch_estado_l, "Tu turno") end
    ch_dibujar()
end

def ch_accion(op)
    if op == 0
        var j = 0
        while j < 64
            ch_t[j] = ch_undo_t[j]
            j = j + 1
        end
        ch_fin = 0
        ch_rendido = 0
        ch_pausa = 0
        ch_turno = 0
        ch_sel = -1
        global.lv_label_set_text(ch_estado_l, "Tu turno")
    elif op == 1
        ch_pistas = ch_pistas == 0 ? 1 : 0
        global.lv_label_set_color(ch_botones_l[1],
                                  ch_pistas == 1 ? ch_C_SEL : ch_C_TEXTO,
                                  global.LV_PART_MAIN)
    elif op == 2
        ch_pausa = ch_pausa == 0 ? 1 : 0
        global.lv_label_set_text(ch_estado_l, ch_pausa == 1 ? "En pausa" : "Tu turno")
    else
        ch_rendido = 1
        ch_fin = 1
        global.lv_label_set_text(ch_estado_l, "Rendido")
    end
    ch_dibujar()
end

def ch_reg(h, acc)
    ch_hbtn.push(h)
    ch_hacc.push(acc)
end

def ch_boton(p, x, y, w, h, txt, acc)
    var b = global.lv_btn_create(p)
    global.lv_remove_style_all(b)
    global.lv_clear_flag(b, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(b, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_set_pos(b, x, y)
    global.lv_set_size(b, w, h)
    global.lv_set_pad_all(b, 0, global.LV_PART_MAIN)
    global.lv_set_radius(b, 10, global.LV_PART_MAIN)
    global.lv_set_bg_color(b, ch_C_BTN, global.LV_PART_MAIN)
    global.lv_set_bg_opa(b, 255, global.LV_PART_MAIN)
    global.lv_set_border_color(b, ch_C_BTN_BD, global.LV_PART_MAIN)
    global.lv_set_border_width(b, 1, global.LV_PART_MAIN)
    var l = global.lv_label_create(b)
    global.lv_remove_style_all(l)
    global.lv_clear_flag(l, global.LV_FLAG_SCROLLABLE)
    global.lv_add_flag(l, global.LV_FLAG_EVENT_BUBBLE)
    global.lv_label_set_font(l, global.LV_FONT_UNSCII_8)
    global.lv_label_set_color(l, ch_C_TEXTO, global.LV_PART_MAIN)
    global.lv_label_set_text(l, txt)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    ch_botones_l.push(l)
    ch_reg(b, acc)
    ch_reg(l, acc)
    return b
end

Chess.setup = def (root)
    ch_hbtn.resize(0)
    ch_hacc.resize(0)
    ch_botones_l.resize(0)
    ch_t.resize(64)
    ch_undo_t.resize(64)
    ch_casillas.resize(64)
    ch_piezas.resize(64)
    ch_hints.resize(64)

    uiutil.fondo(root, ch_C_BG1)
    uiutil.caja(root, 0, 160, 320, 160, 0x101827)
    uiutil.caja(root, 0, 320, 320, 160, ch_C_BG2)

    var bar = uiutil.caja(root, 0, 0, 320, 34, ch_C_BG2)
    uiutil.caja(root, 0, 33, 320, 1, ch_C_BAR_BD)
    uiutil.lbl(bar, 10, 10, "Ajedrez", global.LV_FONT_MONTSERRAT_14, ch_C_TEXTO)
    uiutil.lbl(bar, 208, 10, "Clasica - vs CPU", global.LV_FONT_UNSCII_8, ch_C_MUTED)

    var pc = uiutil.caja(root, 4, 36, 312, 44, ch_C_PANEL)
    var av = uiutil.caja(pc, 6, 8, 28, 28, 0x64748b)
    global.lv_set_radius(av, 14, global.LV_PART_MAIN)
    uiutil.lbl(av, 9, 5, "k", global.LV_FONT_MONTSERRAT_18, ch_C_TEXTO)
    uiutil.lbl(pc, 42, 5, "CPU (Negras)", global.LV_FONT_MONTSERRAT_14, ch_C_TEXTO)
    uiutil.lbl(pc, 42, 25, "Nivel medio", global.LV_FONT_UNSCII_8, ch_C_MUTED)
    var tc = uiutil.caja(pc, 248, 8, 58, 26, 0x202b3d)
    global.lv_set_radius(tc, 8, global.LV_PART_MAIN)
    ch_timer_cpu = uiutil.lbl(tc, 8, 5, "", global.LV_FONT_MONTSERRAT_14, ch_C_TEXTO)

    var tab = uiutil.caja(root, 14, 82, 292, 292, 0x000000)
    global.lv_set_bg_opa(tab, 0, global.LV_PART_MAIN)
    global.lv_set_border_width(tab, 2, global.LV_PART_MAIN)
    global.lv_set_border_color(tab, 0x2a3444, global.LV_PART_MAIN)
    global.lv_set_radius(tab, 10, global.LV_PART_MAIN)

    var i = 0
    while i < 64
        var r = i / 8
        var c = i % 8
        var q = uiutil.caja(tab, 2 + c * ch_CELL, 2 + r * ch_CELL, ch_CELL, ch_CELL, ch_C_CLARO)
        ch_casillas[i] = q
        var l = uiutil.lbl(q, 0, 2, "", global.LV_FONT_MONTSERRAT_18, ch_C_BLANCA)
        global.lv_set_align(l, global.LV_ALIGN_CENTER)
        ch_piezas[i] = l
        var hint_ = uiutil.caja(q, 13, 13, 10, 10, ch_C_HINT)
        global.lv_set_radius(hint_, 5, global.LV_PART_MAIN)
        global.lv_set_bg_opa(hint_, 153, global.LV_PART_MAIN)
        global.lv_add_flag(hint_, global.LV_FLAG_HIDDEN)
        ch_hints[i] = hint_
        ch_reg(q, 100 + i)
        ch_reg(l, 100 + i)
        ch_reg(hint_, 100 + i)
        i = i + 1
    end

    var pb = uiutil.caja(root, 4, 380, 312, 44, ch_C_PANEL)
    var av2 = uiutil.caja(pb, 6, 8, 28, 28, 0xe2e8f0)
    global.lv_set_radius(av2, 14, global.LV_PART_MAIN)
    uiutil.lbl(av2, 9, 5, "K", global.LV_FONT_MONTSERRAT_18, 0x111111)
    uiutil.lbl(pb, 42, 5, "Tu (Blancas)", global.LV_FONT_MONTSERRAT_14, ch_C_TEXTO)
    ch_estado_l = uiutil.lbl(pb, 42, 25, "Tu turno", global.LV_FONT_UNSCII_8, ch_C_VERDE)
    var tb = uiutil.caja(pb, 248, 8, 58, 26, 0x1c3a32)
    global.lv_set_radius(tb, 8, global.LV_PART_MAIN)
    ch_timer_blanco = uiutil.lbl(tb, 8, 5, "", global.LV_FONT_MONTSERRAT_14, ch_C_VERDE)

    var acc = ["Deshacer", "Pistas", "Pausa", "Rendir"]
    i = 0
    while i < 4
        ch_boton(root, 10 + i * 77, 432, 70, 34, acc[i], i)
        i = i + 1
    end

    ch_inicializar()
    ch_sel = 52
    ch_turno = 0
    ch_pausa = 0
    ch_rendido = 0
    ch_fin = 0
    ch_pistas = 0
    ch_reloj_cpu = 582
    ch_reloj_blanco = 497
    ch_ultimo = global.berry_millis()
    ch_relojes()
    ch_dibujar()
    return tab
end

Chess.tick = def (h)
    if h == 0
        var ahora = global.berry_millis()
        if ahora - ch_ultimo < 1000 return end
        ch_ultimo = ahora
        if ch_pausa == 1 || ch_rendido == 1 || ch_fin == 1 return end
        if ch_turno == 0
            if ch_reloj_blanco > 0 ch_reloj_blanco = ch_reloj_blanco - 1 end
        else
            if ch_reloj_cpu > 0 ch_reloj_cpu = ch_reloj_cpu - 1 end
        end
        ch_relojes()
        return
    end
    var i = 0
    while i < size(ch_hbtn)
        if h == ch_hbtn[i]
            var acc = ch_hacc[i]
            if acc >= 100
                ch_celda(acc - 100)
            else
                ch_accion(acc)
            end
            return
        end
        i = i + 1
    end
end

Chess.destroy = def ()
    ch_inicializar()
    ch_sel = 52
    ch_turno = 0
    ch_pausa = 0
    ch_rendido = 0
    ch_fin = 0
    ch_pistas = 0
    ch_reloj_cpu = 582
    ch_reloj_blanco = 497
    ch_ultimo = 0
end

return Chess
