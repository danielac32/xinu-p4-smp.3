# Dashboard Berry (réplica de `ui/`)

Los scripts de esta carpeta son el dashboard y las 24 apps escritas en Berry.
La referencia visual y funcional es `/home/daniel/xinu-p4-smp/ui`.

## Contrato de una app

Cada módulo en `apps/*.be` define:

```berry
app = module("Nombre")
app.setup = def (root) ... end   # construye la vista dentro de root
app.tick  = def (h) ... end      # h = handle en CLICKED, 0 en cada pasada
app.destroy = def () ... end     # suelta estado; NO borra root
return app
```

El dashboard importing `apps/*.bec` las carga desde `/apps`.

## Compilar (host)

El intérprete de host se construyó desde el mismo commit de Berry con la
configuración `BE_USE_GLOBAL_MODULE=1`:

```sh
B=/tmp/opencode/berry/host-build/berry
$B -c dashboard.be -o dashboard.bec
$B -c apps/uiutil.be -o apps/uiutil.bec
for f in apps/*.be; do $B -c "$f" -o "${f%.be}.bec"; done
```

## Subir y ejecutar

```sh
put dashboard.bec /dashboard.bec
put apps/uiutil.bec /apps/uiutil.bec
put apps/*.bec /apps/
```

```sh
berry dashboard.bec
```

## Natives registrados por `berry/berry_lvgl.c`

- Objetos: `lv_screen`, `lv_obj_create`, `lv_btn_create`, `lv_label_create`,
  `lv_obj_delete`, `lv_scr_load`, `lv_set_pos`, `lv_set_size`, `lv_set_align`,
  `lv_add_flag`, `lv_clear_flag`, `lv_set_radius`, ...
- Estilos: `lv_set_bg_color`, `lv_set_bg_opa`, `lv_set_border_color`,
  `lv_set_border_width`, `lv_set_pad_all`, `lv_label_set_font`, ...
- Eventos: `lv_poll_event`, `lv_event_code`, `lv_event_widget`,
  `lv_event_point_x/y`, `lv_event_pop`, `LV_EVENT_TIMER`.
- Timers: `lv_timer_create`, `lv_timer_delete`. El dashboard crea los mismos
  tres timers que `ui_dashboard.c` (WiFi 1 s, batería 5 s, reloj 1 s).
- Datos: `berry_net_ip`, `berry_net_connected`, `berry_wifi_quality`,
  `berry_power_percent`, `berry_start_time_sync`, `berry_time_text`,
  `berry_date_text`, `berry_uptime_text`, `berry_millis`, `berry_sleep`.

**No existe `LVGL.tick()`**: la hebra `lvglui` del kernel mueve el refresco.
