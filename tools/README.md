# Herramientas de PC

## `xsh.py` — consola serie de la placa

Reemplaza los scripts sueltos que había en la raíz (`.serial.py`, `.ps.py`,
`.ifc.py`, `.bootlog.py`, `.recompile.py`, …). Abre `/dev/ttyACM0` una sola vez,
manda comandos con su ventana de lectura y puede guardar un log.

Requiere **pyserial**. En este PC el `python3` del sistema no lo tiene:

```sh
/home/daniel/esp-idf-py/bin/python tools/xsh.py -c ifconfig -t 3
```

Uso:

```sh
# varios comandos, cada uno con su ventana
tools/xsh.py -c ifconfig -t 3 -c ps -t 3

# comandos posicionales
tools/xsh.py "audio" -t 2 "audio music /music/tema.mp3" -t 1

# leer el arranque durante 60 s y guardarlo
tools/xsh.py --read 60 --log /tmp/boot.log

# esperar el prompt y ejecutar un script de comandos
tools/xsh.py --prompt --cmd-file /tmp/comandos.txt
```

Notas:

- El puerto es **exclusivo**: si cutecom, telnet o otro proceso lo tiene
  abierto, falla. Mira `fuser -v /dev/ttyACM0`.
- Abrir el puerto **no resetea** la placa. Para reiniciar usa `make flash`, el
  comando `reset` o `esptool ... --after hard_reset chip_id`.
- `-t/--timeout` es el máximo de lectura por comando; no es una espera fija.
- `examples/p4console.py`, `p4serial.py`, `p4shellwait.py`, `p4serialrun.py` y
  `tlnetcmd.py` se conservan como ejemplos históricos de automatización; para
  el uso diario, `xsh.py` cubre los mismos casos.

## `bin/python/lib/p4audio.py` — biblioteca Python para el audio

La librería host-side que envuelve los comandos de la shell serie para el
device de audio (`/dev/audio0`) queda centralizada en:

- [`bin/python/lib/p4audio.py`](../bin/python/lib/p4audio.py)

API principal:

- `XinuAudio(port="/dev/ttyACM0", baud=115200, timeout=3.0)`
- `record(ms=3000) -> RecordInfo`: graba con `audio rec <ms>` y parsea duración,
  pico, picos por slot y tramas perdidas.
- `playback(duration_ms=None, timeout=None) -> str`: reproduce lo grabado con
  `audio loop`.
- `play_wav(path, timeout=30.0) -> str`: reproduce WAV/PCM con `audio play <path>`.
- `play_mp3(path, volume=80, timeout=3.0) -> MusicStatus`: reproduce MP3 con
  `audio music <path> <vol>`.
- `music_status() -> MusicStatus`: consulta `audio music`.
- `stop_music() -> str`: para el MP3 con `audio music stop`.
- `play_playlist(paths, volume=80, stop_between=True, track_timeout=3.0) -> list[MusicStatus]`

Ejemplos host-side (PC, serial):

```sh
# grabar ~3 s y reproducirlos con `audio loop`
/home/daniel/esp-idf-py/bin/python bin/python/examples/audio/p4_audio_voice.py --record-ms 3000

# reproducir MP3(s)
/home/daniel/esp-idf-py/bin/python bin/python/examples/audio/p4_audio_music.py \
    /music/tema.mp3 /music/otra.mp3 -v 70

# reproducir un audio guardado (RAW/WAV) desde la SD
/home/daniel/esp-idf-py/bin/python bin/python/examples/audio/p4_audio_playback_saved.py /music/voice_0.raw
```

Ejemplos MicroPython (consola de la placa, `xsh$`):

```sh
# reproducir MP3 (bloqueante)
python /usr/share/python/examples/audio/play_mp3.py /music/tema.mp3 70

# reproducir MP3 en segundo plano (no bloqueante) + stop + status
python /usr/share/python/examples/audio/music_play.py /music/tema.mp3 70
python /usr/share/python/examples/audio/music_status.py
python /usr/share/python/examples/audio/music_stop.py

# grabar voz y reproducir
python /usr/share/python/examples/audio/rec_voice.py 3000

# grabar y guardar
python /usr/share/python/examples/audio/save_voice.py 3000 /music/voice.raw

# reproducir voz guardada
python /usr/share/python/examples/audio/play_voice.py /music/voice.raw
```

El servidor HTTP ya no es un one-shot: `bin/python/examples/net/http_server_demo.py`
usa un hilo de aceptacion con loop y sirve archivos desde la SD.

Uso directo:

```python
from p4audio import AudioError, XinuAudio

audio = XinuAudio()
info = audio.record(3000)
audio.playback(duration_ms=info.duration_ms)
status = audio.play_mp3("/music/tema.mp3", volume=80)
audio.stop_music()
audio.close()
```

## Toolchains y bytecode

| ruta | contenido |
|---|---|
| `tinyvm/`, `kernel-scripts/` | compilador/VM TinyVM y scripts de arranque (`.tvm` → `.bc`) |
| `micropython/` | port de MicroPython a Xinu (presente en el árbol; integración/núcleo y `/boot.py` no operativo o diferido) |
| `shecc/` | compilador C de Shecc |
| `tcc-riscv32/` | TinyCC para RISC-V32 (host; no genera los `.bc` Berry; el bytecode lo genera TinyVM) |
