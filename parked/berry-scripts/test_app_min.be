import global
import uiutil
import reloj

print("test app: setup\n")
var root = global.lv_obj_create(0)
global.lv_set_size(root, 320, 480)
reloj.setup(root)
print("test app: tick\n")
reloj.tick(0)
print("test app: destroy\n")
reloj.destroy()
global.lv_obj_delete(root)
print("test app: OK\n")
