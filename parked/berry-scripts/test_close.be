import global
import uiutil
import reloj

var scr = global.lv_screen()
global.lv_set_bg_color(scr, 0x121b2f, global.LV_PART_MAIN)
global.lv_set_bg_opa(scr, 255, global.LV_PART_MAIN)
global.lv_scr_load(scr)

var i = 0
while i < 3
    print("ciclo ", str(i), " abrir\n")
    var root = global.lv_obj_create(0)
    global.lv_set_size(root, 320, 480)
    global.lv_set_bg_color(root, 0x0b1220, global.LV_PART_MAIN)
    global.lv_set_bg_opa(root, 255, global.LV_PART_MAIN)
    reloj.setup(root)
    global.lv_scr_load(root)
    global.berry_sleep(1000)
    print("ciclo ", str(i), " cerrar\n")
    reloj.destroy()
    global.lv_add_flag(root, global.LV_FLAG_HIDDEN)
    global.lv_scr_load(scr)
    global.berry_sleep(500)
    i = i + 1
end
print("test_close OK\n")
