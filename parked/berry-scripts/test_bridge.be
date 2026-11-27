import global
import uiutil

var scr = global.lv_obj(nil)
scr.set_size(320, 480)
scr.set_bg_color(0x121b2f)
scr.set_bg_opa(255)
global.lv_load_screen(scr)

var h = global.lv_handle(scr)
var box = uiutil.caja(h, 10, 10, 120, 40, 0x4da3ff)
var lab = uiutil.lbl(h, 20, 70, "HOLA HANDLE", global.LV_FONT_UNSCII_8, 0xffffff)

print("BRIDGE OK handle=", global.berry_itoa(h), "\n")
global.berry_sleep(8000)
