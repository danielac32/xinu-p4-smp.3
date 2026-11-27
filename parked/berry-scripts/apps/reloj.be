import global
# reloj.be — applet Berry de prueba; se compila a reloj.bec.
# No declara natives: los globals lv_* los registra berry_lvgl.c.
reloj = module("reloj")

reloj.setup = def (root)
    var titulo = global.lv_label_create(root)
    global.lv_set_pos(titulo, 20, 60)
    global.lv_label_set_font(titulo, global.LV_FONT_MONTSERRAT_26)
    global.lv_label_set_color(titulo, 0xeaf2ff, global.LV_PART_MAIN)
    global.lv_label_set_text(titulo, "Hola desde Berry")

    var nota = global.lv_label_create(root)
    global.lv_set_pos(nota, 20, 110)
    global.lv_label_set_font(nota, global.LV_FONT_UNSCII_8)
    global.lv_label_set_text(nota, "toca para cambiar")
    return nota
end

reloj.tick = def (h)
    print("reloj.tick ", h, "\n")
end

reloj.destroy = def ()
    print("reloj.destroy\n")
end

return reloj
