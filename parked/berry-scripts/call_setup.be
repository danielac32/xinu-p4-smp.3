import global
import uiutil
import reloj

print("ANTES ", type(reloj), " ", type(reloj.setup), "\n")
var root = global.lv_obj_create(0)
global.lv_set_size(root, 320, 480)
reloj.setup(root)
print("DESPUES\n")
global.berry_sleep(2000)
