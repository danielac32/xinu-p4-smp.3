# Apps P4 (Xinu + LVGL) – estructura y despliegue a SD

Este directorio contiene las apps del lanzador en `xinu-p4-smp` (árbol LVGL). Cada app va en su propia carpeta y se instala en la SD bajo `/apps/<dir>/`.

## 1) Estructura de cada carpeta de app

Cada carpeta `examples/p4-elfsdk/apps/<dir>/` debe dejar lista al menos:

- `app.txt` — metadatos que lee el launcher.
- `app.elf` — ejecutable que lanza el sistema (debe coincidir con `exec` del `app.txt` y con la ruta usada por `appmgr_register` en la app).
- `<dir>.elf` — copia del binario compilado (mismo contenido que `app.elf`, útil para identificar).
- `icon565.bin` — icono 96×96 RGB565 crudo (18432 bytes). **Formato preferido**: el launcher lo carga directo y rápido desde `/apps/<dir>/icon565.bin`.
- `icon.jpg` / `icon.png` (opcional) — imagen original; si se usa, referenciarla en `app.txt` con `icon=S:/apps/<dir>/icon.jpg` (ruta LVGL). Aun así se recomienda tener también `icon565.bin`.
- Código fuente (`*.c`, `Makefile`, etc.) y opcionalmente `README` propio de la app.

### Formato de `app.txt`
Ejemplo:
```
name=Calculadora
exec=/apps/calculadora/app.elf
color=0x5DADE2
```
Campos habituales:
- `name=`: nombre mostrado.
- `exec=`: ruta absoluta en SD del ELF a ejecutar (usar `/apps/<dir>/app.elf`).
- `icon=` (opcional): ruta LVGL a imagen (`S:/apps/<dir>/icon.jpg` o `.png`). Si existe `icon565.bin` en la carpeta, el launcher lo prefiere.
- `color=`: color de acento (hex).

> Importante: la ruta de `exec` debe ser **la misma** que registra la app con `appmgr_register(...)` (p.ej. `/apps/calculadora/app.elf`). Si no coinciden, el launcher/appmgr no emparejan el estado y al hacer swipe atrás la pantalla puede quedarse en negro.

## 2) Compilar

Kernel (desde la raíz del repo):
```bash
cd compile
make ESPTOOL=/home/daniel/esp-idf-py/bin/esptool
# flashear:
make ESPTOOL=/home/daniel/esp-idf-py/bin/esptool flashxinu
```

Una app:
```bash
cd examples/p4-elfsdk/apps/<dir>
make clean all
```
Tras compilar, copia el ELF como `app.elf`:
```bash
cp <dir>.elf app.elf
```

## 3) Preparar icono `icon565.bin` (96×96, rápido)

Si tienes una imagen fuente (jpg/png) y la herramienta disponible:
```bash
# desde examples/p4-elfsdk/
python3 tools/mkicon565.py apps/<dir>/icon.jpg apps/<dir>/icon565.bin
```
El resultado debe pesar **18432 bytes** (96×96×2, RGB565 little-endian).

## 4) Subir a la SD (vía HTTP, con red activa)

Con la placa accesible (ej. `http://<IP>`), crear carpeta y subir ficheros con la API del dispositivo:

```bash
IP=192.168.1.103   # ajustar a la IP actual

# crear carpeta de la app
curl -X POST "http://$IP/api/mkdir?path=/apps/<dir>"

# subir icono, app.txt y ejecutable
curl -X PUT --data-binary @apps/<dir>/icon565.bin "http://$IP/api/file?path=/apps/<dir>/icon565.bin"
curl -X PUT --data-binary @apps/<dir>/app.txt     "http://$IP/api/file?path=/apps/<dir>/app.txt"
curl -X PUT --data-binary @apps/<dir>/app.elf     "http://$IP/api/file?path=/apps/<dir>/app.elf"
# (opcional) copiar también <dir>.elf
curl -X PUT --data-binary @apps/<dir>/<dir>.elf   "http://$IP/api/file?path=/apps/<dir>/<dir>.elf"
# (opcional) imagen original
curl -X PUT --data-binary @apps/<dir>/icon.jpg    "http://$IP/api/file?path=/apps/<dir>/icon.jpg"
```

Subir todas las apps (ejemplo rápido desde `examples/p4-elfsdk/`):
```bash
IP=192.168.1.103
for a in launcher calculadora tetris tictac flappy snake musica settings tareas photos grabador micdemo; do
  curl -s -X POST "http://$IP/api/mkdir?path=/apps/$a" >/dev/null
  [ -f apps/$a/icon565.bin ] && curl -s -X PUT --data-binary @apps/$a/icon565.bin "http://$IP/api/file?path=/apps/$a/icon565.bin"
  [ -f apps/$a/icon.jpg ]    && curl -s -X PUT --data-binary @apps/$a/icon.jpg    "http://$IP/api/file?path=/apps/$a/icon.jpg"
  [ -f apps/$a/icon.png ]    && curl -s -X PUT --data-binary @apps/$a/icon.png    "http://$IP/api/file?path=/apps/$a/icon.png"
  [ -f apps/$a/app.txt ]     && curl -s -X PUT --data-binary @apps/$a/app.txt     "http://$IP/api/file?path=/apps/$a/app.txt"
  [ -f apps/$a/app.elf ]     && curl -s -X PUT --data-binary @apps/$a/app.elf     "http://$IP/api/file?path=/apps/$a/app.elf"
  [ -f apps/$a/$a.elf ]      && curl -s -X PUT --data-binary @apps/$a/$a.elf      "http://$IP/api/file?path=/apps/$a/$a.elf"
  echo "subida: $a"
done
```

> Nota: si el launcher en ejecución interfiere con el acceso a SD/red, se puede comentar temporalmente el arranque del launcher en `system/main.c`, compilar+flashear, subir archivos y luego restaurar+reflashear (como se hizo en el despliegue de restauración).

## 5) Orden/conjunto original de apps

Conjunto en `/apps` (un directorio por app): `launcher`, `calculadora`, `tetris`, `tictac`, `flappy`, `snake`, `musica`, `settings`, `tareas`, `photos`, `grabador`, `micdemo`.

## 6) Verificación rápida

- Listar contenido: `GET http://<IP>/api/files?path=/apps/<dir>`
- Comprobar que existen `app.txt`, `app.elf` y `icon565.bin` (18432 bytes) y que `exec` en `app.txt` es `/apps/<dir>/app.elf`.
- En el dispositivo: icono visible en el launcher y swipe borde inferior ↑ vuelve al launcher (si una app queda en negro al volver, revisar coincidencia de rutas `exec` ↔ `appmgr_register`).

## 7) Generar un `icon565.bin` sencillo por script (si falta icono original)

Se puede generar un icono 96×96 RGB565 con Python (struct, sin dependencias extra) dibujando sobre un buffer y guardando 18432 bytes little-endian. Ver `tools/mkicon565.py` para convertir desde imagen, o generar un buffer sólido/simbólico y escribirlo como `<H` por píxel.
