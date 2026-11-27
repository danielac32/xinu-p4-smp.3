import global
import uiutil
import reloj

var scr = global.lv_screen()
global.lv_set_bg_color(scr, 0x121b2f, global.LV_PART_MAIN)
global.lv_set_bg_opa(scr, 255, global.LV_PART_MAIN)
global.lv_scr_load(scr)

var root = uiutil.caja(scr, 0, 0, 320, 480, 0x0b1220)
global.lv_move_foreground(root)
reloj.setup(root)
print("app abierta; 6 s para captura\n")
global.berry_sleep(6000)
reloj.destroy()
global.lv_add_flag(root, global.LV_FLAG_HIDDEN)
print("app cerrada sin borrar root: OK\n")
