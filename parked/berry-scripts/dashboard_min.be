# dashboard_min.be — banco estable: dashboard + una applet, sin listas dinámicas.
import global
import uiutil
import reloj

var scr = global.lv_screen()
uiutil.limpio(scr)
global.lv_set_size(scr, 320, 480)
global.lv_set_bg_color(scr, 0x121b2f, global.LV_PART_MAIN)
global.lv_set_bg_opa(scr, 255, global.LV_PART_MAIN)

var bar = uiutil.caja(scr, 0, 0, 320, 34, 0x1c2740)
uiutil.lbl(bar, 10, 8, "Berry Dashboard", global.LV_FONT_MONTSERRAT_14, 0xeaf2ff)
uiutil.lbl(bar, 10, 18, "banco minimo", global.LV_FONT_UNSCII_8, 0x9fb3d1)

var icono = uiutil.boton(scr, 14, 60, 72, 72, "R", 0x1a2740)
global.lv_set_radius(icono, 12, global.LV_PART_MAIN)

var appRoot = 0
var abierta = 0

global.lv_scr_load(scr)
print("dashboard_min listo\n")

while true
    while global.lv_poll_event() == 1
        var code = global.lv_event_code()
        var w = global.lv_event_widget()

        if code == global.LV_EVENT_CLICKED
            if w == icono && abierta == 0
                appRoot = global.lv_obj_create(0)
                global.lv_set_size(appRoot, 320, 480)
                global.lv_set_bg_color(appRoot, 0x0b1220, global.LV_PART_MAIN)
                reloj.setup(appRoot)
                global.lv_scr_load(appRoot)
                abierta = 1
            end
        end
        if code == global.LV_EVENT_RELEASED
            if abierta == 1 && appRoot != 0
                reloj.destroy()
                global.lv_obj_delete(appRoot)
                appRoot = 0
                abierta = 0
                global.lv_scr_load(scr)
            end
        end
        global.lv_event_pop()
    end
    global.berry_sleep(20)
end
