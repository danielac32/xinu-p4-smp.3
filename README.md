# Xinu ESP32-P4

Port de **Embedded Xinu a baremetal RISC-V sobre ESP32-P4** (Waveshare
ESP32-P4-WIFI6-Touch-LCD-3.5). Sin FreeRTOS ni ESP-IDF en runtime: los drivers
escriben registros directamente y el kernel corre en HP_L2MEM, con la PSRAM
como heap grande para datos, bytecode y apps.

Árbol de trabajo: `/home/daniel/xinu-p4-smp` (rama `main`). Hay trabajo **sin
commitear** (audio/MP3, SMP y documentación); lo descrito está probado en placa
salvo lo marcado como pendiente.

---

## Documentación: una sola puerta

| documento | para qué |
|---|---|
| **[docs/port-esp32p4/00-indice.md](docs/port-esp32p4/00-indice.md)** | **índice del port**: estado medido en placa, documentos 01–17 y enlaces |
| [AGENTS.md](AGENTS.md) | estado de trabajo, reglas del árbol, regresión mínima y trampas conocidas |
| [docs/manual/index.html](docs/manual/index.html) | manual técnico en HTML (plataforma, kernel, drivers, red, shell, ELF/LVGL) |
| [docs/xinu-p4-dashboard.html](docs/xinu-p4-dashboard.html) | tablero visual del port |
| [kernel-scripts/README.md](kernel-scripts/README.md) | scripts TinyVM de arranque y servicios |
| [tools/README.md](tools/README.md) | herramientas de PC (`xsh.py`, toolchains; librería audio en `bin/python/lib/p4audio.py`) |

Los documentos de diseño histórico (core1, WiFi/SDIO, GUI) viven en
`docs/port-esp32p4/15`–`17` y llevan un aviso de estado al principio. La fuente
viva del estado es `AGENTS.md` + `00-indice.md`, no esos diseños.

---

## Arranque actual (`system/main.c` + `/boot.bc`)

`main()` registra las tareas y servicios con `svc_register()` y lanza
`bootscript`, una tarea TinyVM que ejecuta **`/boot.bc`**. La fuente del script
está en `kernel-scripts/boot.tvm`; su secuencia activa es:

1. `boot` — splash en el panel.
2. `netboot` — enciende el C6 por SDIO, asocia WiFi y levanta ETH0 por DHCP.
3. `ui-dash` — dashboard LVGL, dueño de la pantalla.
4. `shell` — consola serie.
5. espera a `netboot`, arranca `wifiwatch` y `netready` (IP sin busy-wait).
6. `sshd`, `telnetd`, `httpd`, `udpserver`, `seguridad`.

`p4demoTask` (panel vertical 320×480) está registrado pero **no lo arranca**
`boot.tvm`; es un panel alternativo. Si `/boot.bc` no existe o falla,
`bootScriptTask` entra en **modo recuperación** y deja una consola mínima. El
bloque de arranque directo antiguo sigue en `system/main.c` bajo `#else` como
rollback, pero no se compila.

```sh
tinycc /boot.tvm -o /boot.bc     # en la placa, tras editar el script
tinyvm /boot.bc                  # ejecutarlo a mano (con cuidado: duplica tareas)
```

La VM no conoce funciones ni cores: solo pide nombres al registro de
`system/main.c`. Ver `kernel-scripts/README.md`.

### Comandos de consola

```
help, clear, echo, date, uptime, sleep, reset
ps, stack, kill, smp, mem, memdump, psram, i2c, gpio, touchpanel, power
audio, lcd, wifi, netup, netdown, ping, ifconfig, netstat, arp, route
tcpstat, udpstat, dns
telnetserver, telnetd, sshd, httpd, udpserver, netboot
sd, pwd, cd, ls, cat, cp, mv, rm, mkdir, rmdir, stat, df, hexdump
tinycc, tinyvm, elf
```

Audio y MP3: `audio music /music/tema.mp3 [VOL]`, `audio music stop`,
`audio music`. Detalle en
[docs/port-esp32p4/09-audio-mono-reproductor.md](docs/port-esp32p4/09-audio-mono-reproductor.md).

---

## Construcción y flasheo

```sh
cd compile
make ESPTOOL=/home/daniel/esp-idf-py/bin/esptool
make flashxinu ESPTOOL=/home/daniel/esp-idf-py/bin/esptool \
     PORT=/dev/ttyACM0 BAUD=460800
```

- Consola: `/dev/ttyACM0` a 115200. **Solo un proceso puede abrirla**
  (`fuser -v /dev/ttyACM0`).
- Abrir el puerto **no** resetea; `make flash` o `reset` sí. Tras un `reset`,
  re-sincroniza la USB con
  `esptool --chip esp32p4 --port /dev/ttyACM0 --after hard_reset chip_id`.
- `compile/Makefile` deja `DEPFLAGS` vacío: **cambiar una cabecera no
  recompila a quien la incluye**. Tras tocar un `.h` o el linker, `make clean`.
- La AP se guarda en `/wifi.txt` (`ssid;clave`, una por línea).

Herramienta de consola desde el PC (reemplaza los viejos scripts sueltos):

```sh
tools/xsh.py -c ifconfig -t 3 -c ps -t 3
tools/xsh.py --read 60 --log /tmp/boot.log

Para audio desde el PC ver [`bin/python/lib/p4audio.py`](bin/python/lib/p4audio.py) y los
ejemplos [`bin/python/examples/p4_audio_voice.py`](bin/python/examples/p4_audio_voice.py) y
[`bin/python/examples/p4_audio_music.py`](bin/python/examples/p4_audio_music.py).
```

---

## Mapa rápido del árbol

| ruta | contenido |
|---|---|
| `system/` | kernel, planificador SMP, memoria, red, ELF, MP3, servicios |
| `device/` | drivers por periférico (audio, LCD, SD, I2C, touch, power, red) |
| `shell/` | comandos de la shell (`xsh_*.c`) y paneles (`ui-dash`, `p4demoTask`) |
| `include/` | cabeceras del kernel y del port |
| `compile/` | Makefile, linker `ld.script`, configuración y build |
| `tinyvm/`, `kernel-scripts/` | compilador/VM y scripts de arranque |
| `examples/p4-elfsdk/` | SDK y apps ELF de referencia |
| `ui/`, `lvgl/` | dashboard LVGL y biblioteca |
| `apps/`, `sd/` | assets y apps en la microSD |
| `parked/` | Java, Berry y scripts retirados (no entran en el build) |
| `docs/` | documentación (port, manual, dashboard) |
| `tools/` | toolchains y `xsh.py` |
| `bin/python/lib/` | librerías Python (`p4audio.py`, `pathlib.py`, ...) |
| `bin/python/examples/` | ejemplos Python (`audio/`, `net/`, ...) |

---

## Limitaciones conocidas

- RNG de bring-up en wolfSSH (`rdcycle` + xorshift): sustituir por TRNG del P4
  antes de uso real.
- Clave SSH y credenciales fijas (`xinu`/`xinu`); SFTP sin atributos POSIX.
- `power` es solo lectura: escribir registros del AXP2101 puede tumbar la placa.
- `date` no tiene RTC: la hora viene de NTP y se resincroniza.
- `P4_TIMER_FREQ` declarado a 360 MHz frente a ~320 MHz reales: los retardos
  del kernel van ~13 % largos.
- `system/mp3.c` no toma `fs_lock()`: no conviene leer la SD en paralelo
  mientras suena un MP3. (Nota: no hace falta `fs_lock()`; FATFS ya expone su
  candado, así que no es un doble candado.)
- El arranque por `/boot.py` (MicroPython) está **diferido**: el árbol
  `micropython/` está **presente**, pero lo que no opera es ese arranque; el
  camino activo sigue siendo C + TinyVM.
