import global
import reloj

var root = global.lv_obj(nil)
root.set_size(320, 480)
root.set_bg_color(0x0b1220)
root.set_bg_opa(255)
global.lv_load_screen(root)
reloj.setup(root)
print("APP OBJ ABIERTA\n")
global.berry_sleep(6000)
reloj.destroy()
print("APP OBJ OK\n")
