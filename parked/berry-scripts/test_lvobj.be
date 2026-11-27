import global

var scr = global.lv_obj(nil)
scr.set_size(320, 480)
scr.set_bg_color(0x121b2f)
scr.set_bg_opa(255)
global.lv_load_screen(scr)

var box = global.lv_obj(scr)
box.set_pos(10, 10)
box.set_size(120, 40)
box.set_bg_color(0x4da3ff)
box.set_bg_opa(255)

var lab = global.lv_label(scr)
lab.set_pos(20, 70)
lab.set_text("HOLA OBJ")
lab.set_text_font(1)
lab.set_text_color(0xffffff)
lab.refr_size()
lab.refr_pos()

print("LVOBJ OK\n")
global.berry_sleep(6000)
