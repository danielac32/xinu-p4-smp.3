import global
import uiutil

var scr = global.lv_screen()
uiutil.caja(scr, 0, 0, 320, 480, 0x121b2f)
var root = global.berry_app_open_test(scr)
print("APP C ABIERTA\n")
global.berry_sleep(6000)
global.berry_app_close_test(root)
print("APP C CERRADA\n")
