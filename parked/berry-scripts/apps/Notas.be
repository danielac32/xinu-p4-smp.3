# Notas.be — réplica de ui/app_notas.c (320x480).
# Lista de notas, editor con título/cuerpo, botones Guardar/Borrar/Cerrar y
# teclado en pantalla. La persistencia SD se simula en variables del módulo.
import global
import uiutil

nt_notas = module("Notas")

var nt_BG_TOP  = 0x121b2f
var nt_BG_BOT  = 0x0b1220
var nt_TEXTO   = 0xeaf2ff
var nt_MUTED   = 0x9fb3d1
var nt_OCULT   = 0x6b7f99
var nt_CARD    = 0x141f30
var nt_CARD_BD = 0x202c3e
var nt_VERDE   = 0x34d399
var nt_ROJO    = 0xfb7185
var nt_AZUL    = 0x4da3ff

# notas simuladas (el C guarda "titulo|cuerpo|fecha|pin" en /notas/notas.txt)
var nt_tit = ["Ideas para el proyecto", "Compra", "Recordatorio"]
var nt_cuerpo = ["Reunir ejemplos de UI y shader", "Pan, leche y cafe", "Llamar a Marc"]
var nt_fecha = ["Hoy - 09:15", "Ayer - 18:40", "17 Nov - 12:05"]
var nt_pin = [0, 0, 0]
var nt_usado = [1, 1, 1]

var nt_total = 3
var nt_editIdx = -1
var nt_campo = 0
var nt_edTit = ""
var nt_edCuerpo = ""
var nt_editor = 0
var nt_edTitLbl = 0
var nt_edCuerpoLbl = 0
var nt_edEstado = 0
var nt_titField = 0
var nt_cueField = 0
var nt_countLbl = 0
var nt_listBox = 0

var nt_HG = []
var nt_AG = []
var nt_HR = []
var nt_AR = []
var nt_rowH = []

def nt_regG(o, acc)
    if o > 0
        nt_HG.push(o)
        nt_AG.push(acc)
    end
end

def nt_regR(o, acc)
    if o > 0
        nt_HR.push(o)
        nt_AR.push(acc)
    end
end

def nt_accion(listaH, listaA, h)
    var i = 0
    while i < size(listaH)
        if h == listaH[i] return listaA[i] end
        i = i + 1
    end
    return ""
end

def nt_centro(p, x, y, w, texto, font, color)
    var l = uiutil.lbl(p, x, y, texto, font, color)
    global.lv_set_width(l, w)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    return l
end

def nt_campo_texto()
    if nt_campo == 1 return nt_edCuerpo end
    return nt_edTit
end

def nt_poner_campo(t)
    if nt_campo == 1
        nt_edCuerpo = t
        global.lv_label_set_text(nt_edCuerpoLbl, t)
    else
        nt_edTit = t
        global.lv_label_set_text(nt_edTitLbl, t)
    end
end

def nt_pintar_campos()
    global.lv_label_set_text(nt_edTitLbl, nt_edTit)
    global.lv_label_set_text(nt_edCuerpoLbl, nt_edCuerpo)
    var ct = nt_CARD_BD
    var cc = nt_CARD_BD
    if nt_campo == 0 ct = nt_AZUL else cc = nt_AZUL end
    global.lv_set_border_color(nt_titField, ct, global.LV_PART_MAIN)
    global.lv_set_border_color(nt_cueField, cc, global.LV_PART_MAIN)
end

def nt_actualizar()
    global.lv_label_set_text(nt_countLbl, global.berry_itoa(nt_total) + " notas")
    # se liberan los handles de las filas anteriores antes de reconstruir
    # se borran primero las etiquetas hijas y después la fila padre
    var k = 0
    while k < size(nt_rowH)
        global.lv_obj_delete(nt_rowH[k])
        k = k + 1
    end
    nt_rowH = []
    nt_HR = []
    nt_AR = []
    var i = 0
    var fila = 0
    while i < size(nt_usado) && fila < 6
        if nt_usado[i] == 1
            var row = uiutil.caja(nt_listBox, 0, fila * 58, 296, 52, nt_CARD)
            global.lv_set_radius(row, 10, global.LV_PART_MAIN)
            global.lv_set_border_width(row, 1, global.LV_PART_MAIN)
            global.lv_set_border_color(row, 0x202b3a, global.LV_PART_MAIN)
            var l1 = uiutil.lbl(row, 8, 4, nt_tit[i],
                                global.LV_FONT_MONTSERRAT_14, nt_TEXTO)
            var l2 = uiutil.lbl(row, 8, 22, nt_cuerpo[i],
                                global.LV_FONT_UNSCII_8, nt_MUTED)
            global.lv_set_width(l2, 270)
            global.lv_label_set_long_mode(l2, global.LV_LABEL_LONG_DOT)
            var l3 = uiutil.lbl(row, 8, 38, nt_fecha[i],
                                global.LV_FONT_UNSCII_8, nt_OCULT)
            nt_rowH.push(l1)
            nt_rowH.push(l2)
            nt_rowH.push(l3)
            nt_rowH.push(row)
            nt_regR(row, "n" + global.berry_itoa(i))
            fila = fila + 1
        end
        i = i + 1
    end
end

def nt_abrir_editor(idx, titulo)
    nt_editIdx = idx
    nt_campo = 0
    if idx >= 0 && idx < size(nt_usado) && nt_usado[idx] == 1
        nt_edTit = nt_tit[idx]
        nt_edCuerpo = nt_cuerpo[idx]
    else
        nt_edTit = ""
        nt_edCuerpo = ""
    end
    global.lv_label_set_text(nt_edEstado, titulo)
    nt_pintar_campos()
    global.lv_clear_flag(nt_editor, global.LV_FLAG_HIDDEN)
end

def nt_nueva_nota()
    var i = 0
    var libre = -1
    while i < size(nt_usado)
        if nt_usado[i] == 0 libre = i break end
        i = i + 1
    end
    if libre < 0 return end
    nt_abrir_editor(libre, "Nueva nota")
end

def nt_guardar_nota()
    if nt_editIdx < 0 return end
    while size(nt_usado) <= nt_editIdx
        nt_tit.push("")
        nt_cuerpo.push("")
        nt_fecha.push("Hoy")
        nt_pin.push(0)
        nt_usado.push(0)
    end
    var eraNuevo = 0
    if nt_usado[nt_editIdx] == 0 eraNuevo = 1 end
    nt_tit[nt_editIdx] = nt_edTit
    nt_cuerpo[nt_editIdx] = nt_edCuerpo
    if eraNuevo == 1
        nt_fecha[nt_editIdx] = "Hoy"
        nt_pin[nt_editIdx] = 0
        nt_usado[nt_editIdx] = 1
        nt_total = nt_total + 1
    end
    global.lv_add_flag(nt_editor, global.LV_FLAG_HIDDEN)
    nt_actualizar()
end

def nt_borrar_nota()
    if nt_editIdx >= 0 && nt_editIdx < size(nt_usado) && nt_usado[nt_editIdx] == 1
        nt_usado[nt_editIdx] = 0
        nt_total = nt_total - 1
    end
    global.lv_add_flag(nt_editor, global.LV_FLAG_HIDDEN)
    nt_actualizar()
end

def nt_tecla(acc)
    var t = nt_campo_texto()
    var maximo = 126
    if nt_campo == 0 maximo = 38 end
    var c = acc[1 ..]
    if acc == "kESP" c = " " end
    if size(t) < maximo nt_poner_campo(t + c) end
end

def nt_borrar_ultimo()
    var t = nt_campo_texto()
    var n = size(t)
    var salida = ""
    var i = 0
    while i < n - 1
        salida = salida + t[i]
        i = i + 1
    end
    nt_poner_campo(salida)
end

nt_notas.setup = def (root)
    nt_HG = []
    nt_AG = []
    nt_HR = []
    nt_AR = []
    nt_rowH = []
    nt_editIdx = -1
    nt_campo = 0
    while size(nt_usado) < 24
        nt_tit.push("")
        nt_cuerpo.push("")
        nt_fecha.push("Hoy")
        nt_pin.push(0)
        nt_usado.push(0)
    end

    uiutil.caja(root, 0, 0, 320, 480, nt_BG_TOP)
    uiutil.caja(root, 0, 240, 320, 240, nt_BG_BOT)

    # .bar
    var bar = uiutil.caja(root, 0, 0, 320, 34, nt_BG_TOP)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, 0x202b3a, global.LV_PART_MAIN)
    uiutil.lbl(bar, 10, 9, "Notas", global.LV_FONT_MONTSERRAT_14, nt_TEXTO)
    nt_countLbl = nt_centro(bar, 226, 12, 84,
                            global.berry_itoa(nt_total) + " notas",
                            global.LV_FONT_UNSCII_8, nt_MUTED)

    # lista (flex column con pad_row 6: 52 + 6 = 58)
    nt_listBox = uiutil.caja(root, 10, 44, 300, 380, 0x000000)
    global.lv_set_bg_opa(nt_listBox, 0, global.LV_PART_MAIN)

    # footer
    uiutil.caja(root, 0, 438, 320, 1, 0x202b3a)
    uiutil.lbl(root, 14, 450, "Notas", global.LV_FONT_UNSCII_8, nt_MUTED)
    var mas = uiutil.caja(root, 252, 442, 42, 42, 0xf59e0b)
    global.lv_set_radius(mas, 999, global.LV_PART_MAIN)
    nt_regG(mas, "nueva")
    nt_centro(mas, 0, 8, 42, "+", global.LV_FONT_MONTSERRAT_26, 0x1f2937)

    # editor (oculto)
    nt_editor = uiutil.caja(root, 0, 34, 320, 446, 0x0b1220)
    global.lv_set_border_width(nt_editor, 2, global.LV_PART_MAIN)
    global.lv_set_border_color(nt_editor, 0x2a3b55, global.LV_PART_MAIN)
    nt_edEstado = uiutil.lbl(nt_editor, 12, 10, "Nueva nota",
                             global.LV_FONT_MONTSERRAT_14, nt_TEXTO)
    nt_titField = uiutil.caja(nt_editor, 10, 36, 300, 34, 0x162136)
    global.lv_set_border_width(nt_titField, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(nt_titField, nt_CARD_BD, global.LV_PART_MAIN)
    global.lv_set_radius(nt_titField, 10, global.LV_PART_MAIN)
    nt_edTitLbl = uiutil.lbl(nt_titField, 8, 8, "",
                             global.LV_FONT_MONTSERRAT_14, nt_TEXTO)
    nt_cueField = uiutil.caja(nt_editor, 10, 78, 300, 104, 0x162136)
    global.lv_set_border_width(nt_cueField, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(nt_cueField, nt_CARD_BD, global.LV_PART_MAIN)
    global.lv_set_radius(nt_cueField, 10, global.LV_PART_MAIN)
    nt_edCuerpoLbl = uiutil.lbl(nt_cueField, 8, 8, "",
                                global.LV_FONT_UNSCII_8, nt_TEXTO)
    global.lv_set_width(nt_edCuerpoLbl, 280)
    global.lv_label_set_long_mode(nt_edCuerpoLbl, global.LV_LABEL_LONG_WRAP)

    # botones del editor
    var b1 = uiutil.caja(nt_editor, 12, 190, 92, 30, nt_VERDE)
    global.lv_set_radius(b1, 8, global.LV_PART_MAIN)
    nt_regG(b1, "guardar")
    nt_centro(b1, 0, 8, 92, "Guardar", global.LV_FONT_UNSCII_8, 0x1f2937)
    var b2 = uiutil.caja(nt_editor, 114, 190, 92, 30, nt_ROJO)
    global.lv_set_radius(b2, 8, global.LV_PART_MAIN)
    nt_regG(b2, "borrar")
    nt_centro(b2, 0, 8, 92, "Borrar", global.LV_FONT_UNSCII_8, 0x1f2937)
    var b3 = uiutil.caja(nt_editor, 216, 190, 92, 30, 0x35404f)
    global.lv_set_radius(b3, 8, global.LV_PART_MAIN)
    nt_regG(b3, "cerrar")
    nt_centro(b3, 0, 8, 92, "Cerrar", global.LV_FONT_UNSCII_8, nt_TEXTO)

    # teclado simulado (el C usa lv_keyboard alineado al fondo, 320x230)
    var filas = ["ABCDEFGHIJ", "KLMNOPQRS", "TUVWXYZ"]
    var f = 0
    while f < 3
        var s = filas[f]
        var i = 0
        while i < size(s)
            var k = uiutil.caja(nt_editor, 8 + i * 29, 224 + f * 36, 27, 30, 0x223049)
            global.lv_set_radius(k, 6, global.LV_PART_MAIN)
            nt_regG(k, "k" + s[i])
            nt_centro(k, 0, 7, 27, s[i], global.LV_FONT_UNSCII_8, nt_TEXTO)
            i = i + 1
        end
        f = f + 1
    end
    var extras = [["ESP", 8, 60], ["BORRAR", 74, 76],
                  ["TITULO", 156, 76], ["CUERPO", 238, 76]]
    var e = 0
    while e < size(extras)
        var ex = extras[e]
        var k = uiutil.caja(nt_editor, ex[1], 306, ex[2], 30, 0x2d3b52)
        global.lv_set_radius(k, 6, global.LV_PART_MAIN)
        nt_regG(k, ex[0])
        nt_centro(k, 0, 7, ex[2], ex[0], global.LV_FONT_UNSCII_8, nt_TEXTO)
        e = e + 1
    end

    global.lv_add_flag(nt_editor, global.LV_FLAG_HIDDEN)
    nt_actualizar()
end

nt_notas.tick = def (h)
    if h == 0 return end
    var acc = nt_accion(nt_HG, nt_AG, h)
    if acc == ""
        acc = nt_accion(nt_HR, nt_AR, h)
    end
    if acc == "nueva"
        nt_nueva_nota()
    elif acc == "guardar"
        nt_guardar_nota()
    elif acc == "borrar"
        nt_borrar_nota()
    elif acc == "cerrar"
        global.lv_add_flag(nt_editor, global.LV_FLAG_HIDDEN)
    elif acc == "ESP"
        nt_tecla("kESP")
    elif acc == "BORRAR"
        nt_borrar_ultimo()
    elif acc == "TITULO"
        nt_campo = 0
        nt_pintar_campos()
    elif acc == "CUERPO"
        nt_campo = 1
        nt_pintar_campos()
    elif acc != "" && acc[0] == "k"
        nt_tecla(acc)
    elif acc != "" && acc[0] == "n"
        var i = int(acc[1 ..])
        if i >= 0 && i < size(nt_usado) && nt_usado[i] == 1
            nt_abrir_editor(i, "Editar nota")
        end
    end
end

nt_notas.destroy = def ()
    nt_editIdx = -1
    nt_campo = 0
    nt_edTit = ""
    nt_edCuerpo = ""
    nt_HG = []
    nt_AG = []
    nt_HR = []
    nt_AR = []
    nt_rowH = []
end

return nt_notas
