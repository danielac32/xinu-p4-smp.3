# Xinu ESP32-P4 — README unificado

Port de **Embedded Xinu a baremetal RISC-V sobre ESP32-P4** (Waveshare
ESP32-P4-WIFI6-Touch-LCD-3.5). Sin FreeRTOS ni ESP-IDF en runtime: los drivers
escriben registros directamente y el kernel corre en HP_L2MEM, con la PSRAM
como heap grande para datos y bytecode.

Todo lo descrito aquí está **sin commitear** en `main` y ha sido probado en
placa.

---

## 1. Arranque y modelo de tareas

`system/main.c` crea, en este orden:

1. `boot` — splash en el panel (16 KB, muere al terminar).
2. `netboot` (core 1) — enciende el C6 por SDIO, asocia WiFi, levanta ETH0 por
   DHCP. **Ya no lanza servidores**: solo deja la red lista.
3. `ui-dash` (core 1, 64 KB) — dashboard LVGL.
4. `SHELL` (consola serial).
5. `services` (core 1, 16 KB) — ejecuta el script TinyVM `/services.bc`, que
   es el único lugar donde se decide qué servidores arrancan.

El objetivo es precisamente ese: **no mantener una lista de `launch()` a mano
en `main.c`**. Añadir o quitar un servidor se hace en un archivo de texto.

Comandos de consola / shell (serial, telnet o SSH):

```
help, clear, echo, date, uptime, sleep, reset
ps, stack, kill, smp, mem, memdump, psram, i2c, gpio, touchpanel, power
audio, lcd, wifi, netup, netdown, ping, ifconfig, netstat, arp, route
tcpstat, udpstat, dns
telnetserver, telnetd, sshd, httpd, udpserver, netboot
sd, pwd, cd, ls, cat, cp, mv, rm, mkdir, rmdir, stat, df, hexdump
tinycc, tinyvm
```

---

## 2. SMP

Dos cores HP con **BKL** (`disable()`/`restore()`), afinidad fija y dos colas
de listos + IPI. No hay migración en caliente: `create_on(core, ...)` fija el
core al crear.

- Tick del core 1 por SYSTIMER target1 (CLIC línea 30), no por mtimecmp.
- `smp status` y `xsh smp stress` son el banco de regresión (0 fallos).
- Servidores de red y UI en core 1; `httpd`/`udpserver` se movieron a core 0
  para repartir carga.
- `ps` muestra la columna CPU con ventana de 1 s sobre `cpu_cycles[]`.

---

## 3. Reservas del linker y memoria

`compile/platforms/esp32p4/ld.script`:

| Región | Uso |
|---|---|
| `.audioshare` | descriptores y anillos AHB-DMA del I2S0 (PSRAM directa `0x88...`) |
| `.sdshare` | página compartida del driver SDIO/C6 |
| `.l2reserve` (128 KB) | evita que un barrido de PSRAM desaloje `L2MEM` y rompa tablas/vectores |
| `.vectors` | tabla CLIC alineada a 64 |
| `.core1stk` (8 KB) | stack del bucle de aparcado del core 1 |
| `_l2mem_free_start` | **heap L2MEM** de Xinu: ~390 KB (stacks de hebras, buffers pequeños) |
| `_psram_free_start` | **heap PSRAM**: ~31 MB (bytecode, VMs, buffers grandes) |

Regla importante: **todo lo grande va a PSRAM**. Las secciones compartidas con
DMA se escriben por la ventana directa `0x88......`; la PSRAM normal se usa
por la ventana cacheada `0x48......`. Por eso los `malloc` de wolfSSH, TinyVM
y Q3VM se redirigen a `psram_malloc`/`psram_free` de `system/psrammem.c`.

El proyecto `compile/Makefile` deja `DEPFLAGS` vacío: **cambiar una cabecera no
recompila a quien la incluye**. Tras tocar un `.h` hay que `make clean` o
`touch` de los `.c` afectados.

---

## 4. Servidores de red

Todos viven en la pila TCP nativa (`device/tcp`, `NTCP=12`) y se gestionan
desde el shell. El puerto 22 admite SSH y SFTP a la vez.

| Servicio | Comando | Puerto |Qué hace |
|---|---|---|---|
| SSH | `sshd` / `sshd -h` | 22 | shell cifrada y SFTP; un listener y un hilo de sesión por cliente |
| Telnet | `telnetserver` / `telnetd` | 23 | shell remota sin cifrar (legado) |
| HTTP | `httpd` | 80 | servidor de ficheros + API REST `/api/` |
| UDP | `udpserver` | 5000 | comandos y subida de firmware |

`sshd -n` ya no crea varios listeners: la pila TCP no admite varios
`open(..., TCP_PASSIVE)` en el mismo puerto. El único listener atiende hasta
`NSSH=4` clientes simultáneos.

### SSH / SFTP

- Usuario `xinu`, contraseña `xinu` (`include/ssh.h`).
- Clave de host ECDSA P-256 embebida (`device/ssh/hostkey.h`).
- wolfSSH + wolfCrypt compilados en `lib/wolf/` con `WOLFSSH_USER_IO` sobre
  `read()/write()` TCP y `WOLFSSH_USER_FILESYSTEM` sobre la FAT (`fl_*`).
- `device/ssh/sshRead.c` ensambla líneas completas (CR o LF), filtra no
  imprimibles, atiende backspace y hace eco inmediato, igual que
  `device/telnet/telnetRead.c`. `sshWrite.c` convierte LF en CRLF.
- SFTP usa la microSD como raíz `/`. No hay permisos/uid/gid/fechas en FAT:
  `chmod`, `chown` y `link` devuelven *unsupported*.

```sh
ssh -tt xinu@192.168.1.109                 # password: xinu

# SFTP: NO usar -b (fuerza BatchMode y no pide password)
printf 'ls /\nput local.txt /remote.txt\nget /remote.txt copia.txt\n' \
  | sshpass -p xinu sftp -o StrictHostKeyChecking=no xinu@192.168.1.109
```

Más detalle en `docs/ssh-sftp.md`.

---

## 5. TinyVM — lenguaje de script y servicios centralizados

`tinyvm/` contiene el compilador y la VM portados. Toda su memoria sale de la
PSRAM (`tvm_malloc/calloc/free` → `psram_*` en `tinyvm/tinyvm_mem.h`). Los
límites se ajustaron a programas pequeños: 1024 niveles de pila, 24 funciones,
2048 bytes de código por función, 256 KB de arena, `MAX_LINE_LEN=256`.

Comandos:

```
tinycc entrada.tvm [-o salida.bc]   # compila a bytecode
tinyvm programa.bc [args...]        # ejecuta
tinyvm version / tinycc version
```

Ejemplo:

```
var i = 0
while i < 3 {
    print "i = ", i
    i = i + 1
}
```

### Script de arranque centralizado

Los scripts del kernel viven en **`kernel-scripts/`**, separados de las demos
del lenguaje en `tinyvm/examples/`. `kernel-scripts/README.md` explica la API y
el flujo de compilación.

`main.c` no crea a mano la shell, el netboot, la UI ni los servidores: solo
registra nombres con `svc_register()` y lanza por nombre la tarea registrada
`bootscript`, que ejecuta `/boot.bc`. El arranque directo antiguo está
comentado bajo `#if 0` como rollback.

```sh
tinycc /boot.tvm -o /boot.bc        # recompilar en la placa
tinyvm /boot.bc                     # ejecutar a mano
```

El orden lo decide `kernel-scripts/boot.tvm`:

```tvm
start("boot")          # splash bloqueante
start("netboot")       # WiFi + DHCP en paralelo
start("ui-dash")       # LVGL
start("shell")
wait("netboot")        # termina cuando ETH0 tiene IP (o falla)
start("wifiwatch")     # recupera la red si cae después
start("netready")      # bloqueante con sleep(): espera IP sin busy-wait
start("sshd")
start("telnetd")
start("httpd")
start("udpserver")
start("seguridad")
list()
```

Hostcalls del registro: `start(nombre)`, `wait(nombre)`, `stop(nombre)`,
`status(nombre)` (`0` = activo, `1` = parado), `list()` y `sleep(ms)`. La VM no
sabe qué hay detrás de cada nombre; eso lo decide `system/main.c`.

También se pueden registrar apps TinyVM con `svc_register_bc(nombre, ruta,
stack, core)`. `main.c` guarda la ruta del `.bc` y `kernel-scripts/apps.tvm`
las lanza con `start("hello-app")` o `start("count-app")`. El runner común
`vmAppTask()` recibe la ruta como argumento de la hebra.

Tras tocar `tinyvm/lib/native_list.inc` hay que regenerar los objetos del
compilador y de la VM (`touch tinyvm/vm/vm.c tinyvm/compiler/natives.c`) porque
no hay `DEPFLAGS`. `tinyvm/tests/check_native_sync.sh` lo comprueba.

Verificado en placa con `ps`/`svc`: `shell`, `ui-dash`, `wifiwatch`,
`sshServ_0`, `telnetServ_0`, `httpd`, `UDPSERVER` y `seguridad` levantados por
el script; `boot`, `netboot` y `netready` ya terminaron. Si falta `/boot.bc`,
la hebra de arranque cae a consola de recuperación.

---


## Maestro de seguridad (6 PIR, UDP 4211)

`seguridad/seguridadServer.c` escucha en UDP 4211 con el mismo patrón que
`xsh_udpserver.c` (`udpAlloc` → `open` → `UDP_FLAG_PASSIVE` → pseudo-header
para sacar la IP de origen). Añade `UDP_FLAG_NOBLOCK` porque, a diferencia del
servidor de comandos, aquí hay que mantener reloj propio sin depender de que
llegue tráfico: cada segundo actualiza la cuenta regresiva de 3 minutos y, si
no se conoce la IP del PIR, emite un broadcast `info` cada 5 s por el UDP3.

Protocolo del sketch Arduino (INFO / EST / EV) y estado compartido con
semaforo. `seguridadSnapshot()` marca `SIN CONEXION` cuando pasan 10 s sin RX
(`millis()`), igual que el reference. `NUDP=4` (UDP0..UDP3) para no quitar
ranuras al `udpserver` de comandos.

App de UI `seguridad` (listada en `ui/ui_apps.c`): conexión/IP/RSSI, ARM/CAL,
las 6 zonas con MOVIMIENTO/reposo, contador y alarma. Elimina su timer y
libera la PSRAM al cerrarse (`LV_EVENT_DELETE`).

Comando de diagnóstico: `seguridad` imprime el estado por consola.

## 6. Herramientas retiradas

Q3VM, lcc y q3asm se probaron pero **no se conservan en el sistema**: su
toolchain (FILE* POSIX, símbolos globales y un array estático de 20 MB) no
encaja con el kernel de forma segura. La toolchain de host sigue disponible
en `/home/daniel/Descargas/q3vm-master` si en el futuro se quiere evaluar
como apps ELF aisladas.

## 7. Construcción y flasheo

```sh
cd compile
make ESPTOOL=/home/daniel/esp-idf-py/bin/esptool
make flashxinu ESPTOOL=/home/daniel/esp-idf-py/bin/esptool
```

- Consola: `/dev/ttyACM0` a 115200. **Solo un proceso puede abrirla**
  (`fuser -v /dev/ttyACM0`).
- Abrir el puerto no resetea; `make flash` o `chip_id --after hard_reset` sí.
- Si el shell no responde tras un `reset`, re-sincroniza la USB con
  `esptool --chip esp32p4 --port /dev/ttyACM0 --after hard_reset chip_id`.
- La AP se guarda en `/wifi.txt` (`ssid;clave`, una por línea).

---

## 8. Limitaciones conocidas

- RNG de bring-up en wolfSSH (`rdcycle` + xorshift): sustituir por TRNG del P4
  antes de uso real.
- Clave SSH embebida y credenciales fijas.
- SFTP sin atributos POSIX (FAT).
- `power` es solo lectura; escribir registros del AXP2101 puede tumbar la placa.
- `date` no tiene RTC: la hora del banner viene de NTP y se resincroniza sola.

