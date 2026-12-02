# Python (Xinu ESP32-P4)

Este directorio agrupa el código Python del port, los ejemplos y las pruebas.

## Estructura

- `bin/python/lib/` — librerías Python:
  - `platform.py`, `shutil.py`, `pathlib.py`, `p4audio.py`, `mylib.py`, `myclass.py`.
- `bin/python/examples/` — ejemplos Python por módulo (`audio/`, `net/`, `threads/`, etc.).
- `bin/python/tests/` — tests.
- `bin/python/probes/` — probes.

## En la SD

- Librerías MicroPython: `/usr/share/python/lib/...`
- Ejemplos MicroPython: `/usr/share/python/examples/...`
- Librería host-side de audio: `bin/python/lib/p4audio.py`

Subir con SFTP (`xinu:xinu`, puerto 22, ver `docs/port-esp32p4/13-ssh-sftp.md`):

```sh
sshpass -p xinu sftp -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null xinu@172.16.0.117 <<'SFTP'
put bin/python/examples/audio/save_voice.py /usr/share/python/examples/audio/save_voice.py
put bin/python/examples/audio/play_voice.py /usr/share/python/examples/audio/play_voice.py
SFTP
```

## Ejemplos de audio

Todos en `bin/python/examples/audio/`.

### MicroPython en la placa (consola `xsh$`)

Se ejecutan en la placa con `python /ruta/script.py` (no con el Python del host).

| Script | Qué hace | Uso |
|---|---|---|
| `save_voice.py` | Graba voz y guarda RAW en SD | `python /usr/share/python/examples/audio/save_voice.py 3000 /music/mi_voz.raw` |
| `play_voice.py` | Reproduce un RAW guardado | `python /usr/share/python/examples/audio/play_voice.py /music/mi_voz.raw` |
| `rec_voice.py` | Graba a `/music/_rec_tmp.raw` y lo reproduce | `python /usr/share/python/examples/audio/rec_voice.py 3000` |
| `play_mp3.py` | Reproduce MP3 (bloqueante) | `python /usr/share/python/examples/audio/play_mp3.py /music/tema.mp3 80` |
| `music_play.py` | Reproduce MP3 en segundo plano | `python /usr/share/python/examples/audio/music_play.py /music/tema.mp3 70` |
| `music_status.py` | Estado del MP3 en segundo plano | `python /usr/share/python/examples/audio/music_status.py` |
| `music_stop.py` | Para el MP3 en segundo plano | `python /usr/share/python/examples/audio/music_stop.py` |

Formato RAW: PCM crudo, 16 bits signed little-endian, estéreo, 48000 Hz, 4 bytes/frame, 192000 bytes/s.

### Host-side (PC, por serial)

Usan `bin/python/lib/p4audio.py` y `tools/xsh.py`/serial desde el PC:

- `p4_audio_voice.py` — graba con `audio rec` y reproduce con `audio loop`.
- `p4_audio_playback_saved.py` — reproduce un audio guardado con `audio play`.
- `p4_audio_music.py` — reproduce MP3(s) con `audio music`.

## Comandos shell de audio

Los scripts MicroPython se apoyan en el device `audio0` y en la misma ruta que los comandos shell:

```sh
audio                  # estado codec/relojes/salida
audio vol 80           # volumen 0..100
audio unmute           # quitar mute
audio rec 3000         # grabar 3 s a PSRAM (shell)
audio loop             # reproducir lo grabado (shell)
audio play /music/mi_voz.raw
audio music /music/tema.mp3 70
audio music stop
audio music
```

## Cómo probar (en la placa)

Desde la consola de la placa (`xsh$`):

```sh
# Guardar voz (3 s) en /music/mi_voz.raw
python /usr/share/python/examples/audio/save_voice.py 3000 /music/mi_voz.raw

# Reproducir ese RAW guardado
python /usr/share/python/examples/audio/play_voice.py /music/mi_voz.raw

# Grabar y reproducir sin guardar nombre propio
python /usr/share/python/examples/audio/rec_voice.py 3000

# MP3 en segundo plano
python /usr/share/python/examples/audio/music_play.py /music/tema.mp3 70
python /usr/share/python/examples/audio/music_status.py
python /usr/share/python/examples/audio/music_stop.py
```

Verificar rápido:

```sh
ls /music/mi_voz.raw
audio play /music/mi_voz.raw
```

## Cómo están hechos

### Scripts MicroPython

- `save_voice.py` llama a `audio.capture(path, ms)`.
- `play_voice.py` llama a `audio.play_file(path)`.
- `rec_voice.py` captura a `/music/_rec_tmp.raw` y luego llama a `audio.play_file`.

La lógica pesada está en C (`tools/micropython/ports/xinu/modxinu_audio.c`), no en bucles Python de lectura/escritura por muestra:

- `audio.capture(path, ms)`: configura mic (`MIC_GAIN/PGA`), arranca captura, lee en chunks de 4 KB a un **buffer PSRAM**, detiene captura, duplica el slot mono del ADC ES8311, y recién después escribe el RAW a SD. Devuelve bytes escritos.
- `audio.play_file(path)`: quita mute, sube volumen si está < 10, monta `AUDIO_CTRL_STREAM`, lee el fichero y escribe en `AUDIO0`, hace `STREAM_WAIT` y apaga salida.
- `audio.music_play/stop/status`: reproductor MP3 en segundo plano con hilo del kernel.

### Gotchas importantes

- **No escribir en SD dentro del bucle de captura DMA**. Las escrituras FAT pueden bloquear; el anillo DMA se desborda y se pierden tramas (`in_drop` sube). Síntoma: el audio suena acelerado/comprimido aunque el tamaño de archivo “parezca correcto”. Fix: capturar a PSRAM y volcar a SD al final.
- **ES8311 ADC mono con slot alterno**. El dato útil puede caer en L o R según la toma; hay que duplicar por trama la mitad de mayor amplitud a ambos slots antes de guardar/reproducir.
- **`fl_fopen("wb")` de esta FatFs no trunca** un archivo existente. Antes de grabar se hace `fl_remove(path)` o truncado explícito.
- Los scripts MicroPython se ejecutan en la placa (`xsh$ python ...`), no con `/home/daniel/esp-idf-py/bin/python`, que es el Python del host.

## Tests y probes

- Tests: `bin/python/tests/`.
- Probes: `bin/python/probes/`.

## Notas

- Los scripts reciben argumentos en `sys.argv`.
- `pathlib` es un shim mínimo, no CPython completo.
