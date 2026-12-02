# Documentación del port ESP32-P4 — índice

Árbol: **`/home/daniel/xinu-p4-smp`** (rama `main`, sin commitear) · placa:
ESP32-P4 (RV32 dual-core HP + core LP "ULP"), 16 MB flash QIO a 80 MHz,
32 MB PSRAM, ESP32-C6 en SDIO slot 1, microSD en slot 0, ST7796 320×480 por
SPI2, GT911 por I2C, AXP2101 (PMIC), ES8311 (codec audio).

Última revisión: **2026-12-02**. Los documentos 01–08 se escribieron el
2026-11-04; desde entonces el árbol cambió (SMP real, MP3, arranque por `/boot.bc`).
La **fuente viva del estado** es este índice + [`../../AGENTS.md`](../../AGENTS.md).
Entrada rápida del proyecto: [`../../README.md`](../../README.md). El manual HTML
y el dashboard son instantáneas y pueden ir por detrás.

## Cómo leer esto

1. Este índice y `AGENTS.md` mandan sobre cualquier otro documento.
2. Los documentos **01–08** son análisis por área; si algo huele a viejo,
   contrasta con `AGENTS.md` y con el código.
3. Los documentos **15–17** son **diseño histórico** (core1, WiFi/SDIO, GUI):
   llevan un aviso al principio. Se conservan por el análisis, no como estado.
4. El manual (`../manual/index.html`) y el dashboard
   (`../xinu-p4-dashboard.html`) son útiles para leer, no para citar estado.

## Documentos

| fichero | contiene | tipo |
|---|---|---|
| [01-memoria-nucleos.md](01-memoria-nucleos.md) | mapa de memoria real, SBL/ULP/kernel, PSRAM 0x48/0x88, core1 y core LP | vivo |
| [02-dispositivos.md](02-dispositivos.md) | audio (formato, opcodes, slot mono, MP3), power, LCD/LVGL, touch, SD/FAT | vivo |
| [03-red-y-wifi.md](03-red-y-wifi.md) | TCP/UDP/RAW, comandos de red, `espeth`, `udpserver`, esp_hosted/WiFi | vivo |
| [04-elf-java-apps.md](04-elf-java-apps.md) | cargador ELF, `exports[]`, shell, apps C, JVM aparcada, Java vs ELF | vivo |
| [05-roadmap-y-conf.md](05-roadmap-y-conf.md) | STT/TTS, USB, cámara, MP3 (hecho), OTA, dashboard, `conf.c` | vivo |
| [06-syscheck.md](06-syscheck.md) | medida real del CPU, `millis()`, chequeo del kernel | vivo |
| [07-flash-map-diseño.md](07-flash-map-diseño.md) | mapa de particiones y ULP (diseño; ULP ya recortada) | diseño |
| [08-smp.md](08-smp.md) | análisis de factibilidad SMP; **ya implementado**, ver aviso | histórico |
| [09-audio-mono-reproductor.md](09-audio-mono-reproductor.md) | bug del slot mono y reproductor `audio music` | vivo |
| [10-gui-ruta.md](10-gui-ruta.md) | hoja de ruta del entorno gráfico y rendimiento | vivo |
| [11-lcd-boot.md](11-lcd-boot.md) | LCD como pantalla de arranque (notas) | vivo |
| [12-scc-tcc.md](12-scc-tcc.md) | estado de `scc`/TCC dentro de Xinu | vivo |
| [13-ssh-sftp.md](13-ssh-sftp.md) | SSH y SFTP (wolfSSH sobre TCP/FAT) | vivo |
| [14-httpd-archivos.md](14-httpd-archivos.md) | subir/gestionar archivos por HTTP | vivo |
| [15-core1-diseno.md](15-core1-diseno.md) | diseño del segundo núcleo (API de buzón) | histórico |
| [16-wifi-sdio.md](16-wifi-sdio.md) | fase del C6 por SDIO y el bloqueo CMD53 | histórico |
| [17-gui-elf.md](17-gui-elf.md) | GUI sobre apps ELF (estado 2026-11-05) | histórico |

Dashboard: [`../xinu-p4-dashboard.html`](../xinu-p4-dashboard.html). Manual:
[`../manual/index.html`](../manual/index.html).

## Estado actual (medido, no deducido)

| cosa | estado | evidencia |
|---|---|---|
| **SMP real** | **operativo**: dos HP cores con BKL, afinidad fija, dos colas e IPI | `smp status`, `smp stress` (0 fallos) → `AGENTS.md` §4 |
| **arranque** | **por script**: `main.c` lanza `bootscript`, que ejecuta `/boot.bc` (boot → netboot → ui-dash → shell → wifiwatch → netready → servicios) | `system/main.c` (`#if 1`), `shell/xsh_tinyvm.c`, `kernel-scripts/boot.tvm` |
| **core1** | **ejecuta hebras Xinu** (red, UI, daemons); no está aparcado | `ps` con columna CPU, `smp status` |
| core LP (ULP) | se flashea y arranca, `main()` vacío | `machine/ulp/main.c` |
| WiFi + DHCP + tráfico | operativo; la IP cambia con la AP | `netboot`, `ifconfig`; `03-red-y-wifi.md` |
| **velocidad real del core** | **319,977 MHz**, no los 360 declarados | `syscheck cpu`; `06-syscheck.md` §1 |
| **`millis()`** | monótona, pero 1 s del kernel ≈ 1,26 s reales | `syscheck clk`; `06-syscheck.md` §3 |
| chequeo del kernel | 23 tests, 19 OK, 4 avisos, 0 fallos (2026-11-04) | `syscheck all` |
| audio TX + RX | operativo; slot mono alterno resuelto | `09-audio-mono-reproductor.md` |
| reproductor MP3 | `audio music F [VOL]` en segundo plano; un tema, sin seek | `09-audio-mono-reproductor.md` |
| LCD + touch + power + audio | operativo; panel activo `ui-dash` (LVGL), `p4demoTask` alternativo | `ui/`, `shell/p4demoTask.c`, `kernel-scripts/boot.tvm` |
| LVGL | biblioteca en el árbol; `ui-dash` es el panel que arranca `/boot.bc` | `ui/`, `kernel-scripts/boot.tvm` |
| microSD + FAT | operativo | `ls`/`df`/`cat`; `02-dispositivos.md` |
| ELF en runtime | operativo para ET_REL RV32 | `elf`, `04-elf-java-apps.md` |
| TinyVM / TinyCC | operativo para el arranque por script (`/boot.tvm` → `/boot.bc`);
  TCC RV32 host no genera los `.bc` Berry (Berry aparcado) | `kernel-scripts/`, `shell/xsh_tinyvm.c` |
| httpd | servidor completo + API REST, validado en placa | `03-red-y-wifi.md` §5 |
| `udpserver` | comandos + subida de firmware por UDP (315.820 B en 4,45 s) | `03-red-y-wifi.md` §7 |
| aplicar imagen a flash | **bloqueado**: no hay driver de escritura/borrado; el SBL no lee la SD | `05-roadmap-y-conf.md` §6 |
| cámara, USB device, AAC/MP4, STT/TTS, Java/Berry | **no activo** en este árbol (Java/Berry en `parked/`) | `05-roadmap-y-conf.md` |
| MicroPython | **presente en el árbol** (`tools/micropython/`); `/boot.py` no opera y el arranque activo sigue por script (`/boot.bc`) | `tools/micropython/`, `AGENTS.md` §1/§2 |

## Convenciones

- `xsh$` es la consola del P4 (UART0 a 115200 por el USB-C; en este PC,
  `/dev/ttyACM0`).
- Abrir el puerto **no resetea**; `make flash` o el comando `reset` sí. Para
  hablar con una placa ya arrancada usa `tools/xsh.py` o telnet.
- **La IP es de DHCP y cambia con la AP.** La dicen `ifconfig` (línea `inet`),
  el resumen de `netboot` o `netstat`.
- Los scripts de PC que abren el puerto serie van con
  `/home/daniel/esp-idf-py/bin/python` (el `python3` del sistema no tiene
  `pyserial`). `tools/xsh.py` lo comprueba y avisa.
- "medido en placa" = hay una salida copiada en el documento. "propuesto" =
  nadie lo ha ejecutado todavía.
- **El `#NNNN` del banner no identifica la imagen**: `version.h` se regenera en
  cada `make`, pero solo algunos `.o` se recompilan. Cita la talla del kernel o
  di de qué fuente sale el número.
- Reglas del proyecto en `AGENTS.md` §3: bare-metal sin ESP-IDF, etapas nuevas
  solo con autorización explícita. La regla histórica "sin coma flotante en el
  kernel" tiene una excepción documentada: minimp3, cubierto por el guardado de
  `f0-f31`/`fcsr` en `ctxsw.S`.
