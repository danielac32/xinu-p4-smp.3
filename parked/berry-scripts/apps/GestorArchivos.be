# GestorArchivos.be — réplica de ui/app_gestor-archivos.c (320x480).
# Lista tipo xsh_ls: barra Atras/Archivos/Eliminar, ruta, mensaje, cabecera
# y filas (nombre / detalle / tamaño) con selección y borrado por confirmación.
# La FAT real se sustituye por una tabla simulada en variables del módulo.
import global
import uiutil

ga_gestor = module("GestorArchivos")

var ga_BG_TOP = 0x121b2f
var ga_BG_BOT = 0x0b1220
var ga_TEXTO  = 0xeaf2ff
var ga_MUTED  = 0x9fb3d1
var ga_LINEA  = 0x1b2638
var ga_FILA   = 0x162238
var ga_SEL    = 0x243349
var ga_ROJO   = 0xf87171
var ga_AMAR   = 0xfbbF24

# simulación de FAT: padre, nombre, directorio(1/0), bytes (arrays paralelos)
var ga_FS_padre = ["/", "/", "/", "/", "/", "/",
                   "/notas", "/notas", "/fotos", "/fotos",
                   "/fotos/album", "/grabaciones"]
var ga_FS_nombre = ["notas", "fotos", "grabaciones", "screen.txt", "wifi.txt",
                    "launcher.elf", "notas.txt", "borrador.txt", "hoy.jpg",
                    "album", "playa.jpg", "nota1.wav"]
var ga_FS_dir = [1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0]
var ga_FS_bytes = [0, 0, 0, 12, 86, 215040, 512, 148, 486912, 0, 921600, 1536000]

var ga_cwd = "/"
var ga_sel = -1
var ga_pend = 0
var ga_mensaje = ""
var ga_esError = 0

var ga_nItems = 0
var ga_nom = []
var ga_rut = []
var ga_dir = []
var ga_bytes = []

var ga_pathLbl = 0
var ga_msgLbl = 0
var ga_lista = 0
var ga_bAtras = 0
var ga_bDel = 0
var ga_filaH = []
var ga_filaAcc = []
var ga_rowH = []

def ga_reg(o, acc)
    if o > 0
        ga_filaH.push(o)
        ga_filaAcc.push(acc)
    end
end

def ga_accion(h)
    var i = 0
    while i < size(ga_filaH)
        if h == ga_filaH[i] return ga_filaAcc[i] end
        i = i + 1
    end
    return ""
end

def ga_fmt(b)
    if b < 1024 return global.berry_itoa(b) + " B" end
    if b < 1048576 return global.berry_itoa(b / 1024) + " KB" end
    return global.berry_itoa(b / 1048576) + " MB"
end

def ga_subir(r)
    var s = r
    var n = size(s)
    while n > 1 && s[n - 1] == "/"
        s = s[0 .. n - 2]
        n = size(s)
    end
    if n <= 1 return "/" end
    var i = n - 1
    while i > 0
        if s[i] == "/" break end
        i = i - 1
    end
    if i <= 0 return "/" end
    return s[0 .. i - 1]
end

def ga_unir(base, nombre)
    if base == "/" return "/" + nombre end
    return base + "/" + nombre
end

def ga_poner_mensaje(t, err)
    ga_mensaje = t
    ga_esError = err
end

# prioridad de ordenación del C: "..", luego carpetas, luego archivos;
# dentro de cada grupo, orden alfabético por nombre.
def ga_prio(i)
    if ga_nom[i] == ".." return 0 end
    if ga_dir[i] == 1 return 1 end
    return 2
end

def ga_ordenar()
    var i = 1
    while i < ga_nItems
        var j = i
        while j > 0
            var pj = ga_prio(j)
            var pj1 = ga_prio(j - 1)
            var cambiar = 0
            if pj < pj1
                cambiar = 1
            elif pj == pj1 && ga_nom[j] < ga_nom[j - 1]
                cambiar = 1
            end
            if cambiar == 0 break end
            var t = ga_nom[j - 1]
            ga_nom[j - 1] = ga_nom[j]
            ga_nom[j] = t
            t = ga_rut[j - 1]
            ga_rut[j - 1] = ga_rut[j]
            ga_rut[j] = t
            var d = ga_dir[j - 1]
            ga_dir[j - 1] = ga_dir[j]
            ga_dir[j] = d
            var b = ga_bytes[j - 1]
            ga_bytes[j - 1] = ga_bytes[j]
            ga_bytes[j] = b
            j = j - 1
        end
        i = i + 1
    end
end

def ga_listar()
    ga_nom = []
    ga_rut = []
    ga_dir = []
    ga_bytes = []
    if ga_cwd != "/"
        ga_nom.push("..")
        ga_rut.push(ga_subir(ga_cwd))
        ga_dir.push(1)
        ga_bytes.push(0)
    end
    var i = 0
    while i < size(ga_FS_nombre)
        if ga_FS_padre[i] == ga_cwd
            ga_nom.push(ga_FS_nombre[i])
            ga_rut.push(ga_unir(ga_cwd, ga_FS_nombre[i]))
            ga_dir.push(ga_FS_dir[i])
            ga_bytes.push(ga_FS_bytes[i])
        end
        i = i + 1
    end
    ga_nItems = size(ga_nom)
    ga_ordenar()
    var dirs = 0
    var arch = 0
    i = 0
    while i < ga_nItems
        if ga_nom[i] != ".."
            if ga_dir[i] == 1 dirs = dirs + 1 else arch = arch + 1 end
        end
        i = i + 1
    end
    ga_poner_mensaje(global.berry_itoa(dirs) + " dir, " +
                     global.berry_itoa(arch) + " archivo(s)", 0)
end

def ga_render()
    global.lv_label_set_text(ga_pathLbl, ga_cwd)
    global.lv_label_set_text(ga_msgLbl, ga_mensaje)
    var col = ga_MUTED
    if ga_esError == 1
        col = ga_ROJO
    elif ga_pend > 0
        col = ga_AMAR
    end
    global.lv_label_set_color(ga_msgLbl, col, global.LV_PART_MAIN)

    # se borran las filas anteriores liberando sus handles (lv_obj_clean no
    # libera los handles del binding y agotaría la tabla al navegar)
    # se borran primero las etiquetas hijas y después la fila padre
    var k = 0
    while k < size(ga_rowH)
        global.lv_obj_delete(ga_rowH[k])
        k = k + 1
    end
    ga_rowH = []
    ga_filaH = []
    ga_filaAcc = []

    var i = 0
    while i < ga_nItems && i < 9
        var bg = ga_FILA
        if i == ga_sel bg = ga_SEL end
        # lv_obj_create con pad_all=4 y pad_row=4 en la lista del C
        var row = uiutil.caja(ga_lista, 4, 4 + i * 40, 296, 36, bg)
        global.lv_set_radius(row, 8, global.LV_PART_MAIN)
        if i == ga_sel && ga_pend > 0
            global.lv_set_border_width(row, 1, global.LV_PART_MAIN)
            var bc = ga_AMAR
            if ga_pend == 3 bc = ga_ROJO end
            global.lv_set_border_color(row, bc, global.LV_PART_MAIN)
        end
        ga_reg(row, "r" + global.berry_itoa(i))

        var det = "Archivo"
        var tam = ga_fmt(ga_bytes[i])
        if ga_dir[i] == 1
            if ga_nom[i] == ".." det = "Padre" else det = "Carpeta" end
            tam = "<DIR>"
        end
        var l1 = uiutil.lbl(row, 8, 2, ga_nom[i],
                            global.LV_FONT_MONTSERRAT_14, ga_TEXTO)
        global.lv_set_width(l1, 168)
        global.lv_label_set_long_mode(l1, global.LV_LABEL_LONG_DOT)
        var l2 = uiutil.lbl(row, 182, 11, det, global.LV_FONT_UNSCII_8, ga_MUTED)
        global.lv_set_width(l2, 54)
        var l3 = uiutil.lbl(row, 238, 11, tam, global.LV_FONT_UNSCII_8, ga_MUTED)
        global.lv_set_width(l3, 52)
        ga_rowH.push(l1)
        ga_rowH.push(l2)
        ga_rowH.push(l3)
        ga_rowH.push(row)
        i = i + 1
    end
end

def ga_recargar(resetSel)
    var viejo = ga_sel
    ga_pend = 0
    ga_mensaje = ""
    ga_esError = 0
    if resetSel == 1 ga_sel = -1 else ga_sel = viejo end
    ga_listar()
    if ga_sel >= ga_nItems ga_sel = -1 end
    ga_render()
end

def ga_do_back()
    ga_pend = 0
    if ga_cwd == "/"
        ga_poner_mensaje("Ya estas en la raiz", 0)
        ga_render()
        return
    end
    ga_cwd = ga_subir(ga_cwd)
    ga_recargar(1)
end

def ga_quitar(ruta, todo)
    var i = size(ga_FS_nombre) - 1
    while i >= 0
        var r = ga_unir(ga_FS_padre[i], ga_FS_nombre[i])
        var hijo = 0
        if todo == 1 && r == ruta
            hijo = 1
        elif todo == 1 && size(r) > size(ruta)
            if r[0 .. size(ruta) - 1] == ruta && r[size(ruta)] == "/" hijo = 1 end
        elif r == ruta
            hijo = 1
        end
        if hijo == 1
            ga_FS_padre.remove(i)
            ga_FS_nombre.remove(i)
            ga_FS_dir.remove(i)
            ga_FS_bytes.remove(i)
        end
        i = i - 1
    end
end

def ga_do_delete()
    if ga_sel < 0 || ga_sel >= ga_nItems
        ga_poner_mensaje("Selecciona un archivo o carpeta", 1)
        ga_pend = 0
        ga_render()
        return
    end
    if ga_nom[ga_sel] == ".."
        ga_poner_mensaje("No se puede eliminar ..", 1)
        ga_pend = 0
        ga_render()
        return
    end
    if ga_pend == 0
        if ga_dir[ga_sel] == 1
            ga_pend = 2
            ga_poner_mensaje("Eliminar: otra vez borra carpeta vacia", 0)
        else
            ga_pend = 1
            ga_poner_mensaje("Eliminar: otra vez confirma archivo", 0)
        end
        ga_render()
        return
    end
    var ruta = ga_rut[ga_sel]
    var nombre = ga_nom[ga_sel]
    if ga_pend == 1
        ga_quitar(ruta, 0)
        ga_pend = 0
        ga_recargar(1)
        ga_poner_mensaje("Eliminado: " + nombre, 0)
        ga_render()
        return
    end
    if ga_pend == 2
        var hijos = 0
        var i = 0
        while i < size(ga_FS_padre)
            if ga_FS_padre[i] == ruta hijos = hijos + 1 end
            i = i + 1
        end
        if hijos == 0
            ga_quitar(ruta, 0)
            ga_pend = 0
            ga_recargar(1)
            ga_poner_mensaje("Carpeta borrada: " + nombre, 0)
            ga_render()
            return
        end
        ga_pend = 3
        ga_poner_mensaje("No vacia: Eliminar otra vez = borrado recursivo", 1)
        ga_render()
        return
    end
    if ga_pend == 3
        ga_quitar(ruta, 1)
        ga_pend = 0
        ga_recargar(1)
        ga_poner_mensaje("Borrado recursivo: " + nombre, 0)
        ga_render()
    end
end

def ga_fila_click(i)
    if i < 0 || i >= ga_nItems return end
    if ga_dir[i] == 1
        ga_pend = 0
        ga_sel = -1
        if ga_nom[i] == ".."
            ga_cwd = ga_subir(ga_cwd)
        else
            ga_cwd = ga_rut[i]
        end
        ga_recargar(1)
        return
    end
    if ga_sel == i
        ga_sel = -1
        ga_pend = 0
        ga_poner_mensaje("Seleccion cancelada", 0)
    else
        ga_sel = i
        ga_pend = 0
        ga_poner_mensaje("Archivo seleccionado", 0)
    end
    ga_render()
end

def ga_mkbtn(p, x, y, w, h, txt, bg)
    var b = global.lv_btn_create(p)
    uiutil.limpio(b)
    global.lv_set_pos(b, x, y)
    global.lv_set_size(b, w, h)
    global.lv_set_radius(b, 8, global.LV_PART_MAIN)
    global.lv_set_bg_color(b, bg, global.LV_PART_MAIN)
    var l = uiutil.lbl(b, 0, 0, txt, global.LV_FONT_MONTSERRAT_14, ga_TEXTO)
    global.lv_set_align(l, global.LV_ALIGN_CENTER)
    return b
end

ga_gestor.setup = def (root)
    ga_filaH = []
    ga_filaAcc = []
    ga_rowH = []
    ga_cwd = "/"
    ga_sel = -1
    ga_pend = 0
    ga_mensaje = ""
    ga_esError = 0

    uiutil.caja(root, 0, 0, 320, 480, ga_BG_TOP)
    uiutil.caja(root, 0, 240, 320, 240, ga_BG_BOT)

    # barra superior con botones
    var bar = uiutil.caja(root, 0, 0, 320, 40, ga_BG_TOP)
    global.lv_set_border_width(bar, 1, global.LV_PART_MAIN)
    global.lv_set_border_color(bar, ga_LINEA, global.LV_PART_MAIN)
    ga_bAtras = ga_mkbtn(bar, 6, 5, 70, 30, "Atras", 0x334155)
    ga_reg(ga_bAtras, "back")
    uiutil.lbl(bar, 118, 11, "Archivos", global.LV_FONT_MONTSERRAT_14, ga_TEXTO)
    ga_bDel = ga_mkbtn(bar, 230, 5, 84, 30, "Eliminar", 0x7f1d1d)
    ga_reg(ga_bDel, "del")

    # ruta y mensaje
    ga_pathLbl = uiutil.lbl(root, 10, 46, "/", global.LV_FONT_UNSCII_8, ga_MUTED)
    global.lv_set_width(ga_pathLbl, 300)
    global.lv_label_set_long_mode(ga_pathLbl, global.LV_LABEL_LONG_DOT)
    ga_msgLbl = uiutil.lbl(root, 10, 62, "", global.LV_FONT_UNSCII_8, ga_MUTED)
    global.lv_set_width(ga_msgLbl, 300)

    # cabecera
    var hdr = uiutil.caja(root, 8, 78, 304, 16, 0x000000)
    global.lv_set_bg_opa(hdr, 0, global.LV_PART_MAIN)
    uiutil.lbl(hdr, 8, 2, "Nombre", global.LV_FONT_UNSCII_8, ga_MUTED)
    uiutil.lbl(hdr, 182, 2, "Detalle", global.LV_FONT_UNSCII_8, ga_MUTED)
    uiutil.lbl(hdr, 248, 2, "Tamano", global.LV_FONT_UNSCII_8, ga_MUTED)

    # lista con scroll (posición de filas = pad 4 + row 36 + pad_row 4)
    ga_lista = uiutil.caja(root, 8, 96, 304, 378, 0x000000)
    global.lv_set_bg_opa(ga_lista, 0, global.LV_PART_MAIN)

    ga_recargar(1)
end

ga_gestor.tick = def (h)
    if h == 0 return end
    var acc = ga_accion(h)
    if acc == "back"
        ga_do_back()
        return
    end
    if acc == "del"
        ga_do_delete()
        return
    end
    if acc != "" && acc[0] == "r"
        ga_fila_click(int(acc[1 ..]))
    end
end

ga_gestor.destroy = def ()
    ga_sel = -1
    ga_pend = 0
    ga_mensaje = ""
    ga_esError = 0
    ga_cwd = "/"
    ga_bAtras = 0
    ga_bDel = 0
    ga_filaH = []
    ga_filaAcc = []
    ga_rowH = []
end

return ga_gestor
