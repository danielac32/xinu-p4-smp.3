# Ejemplos Python (Xinu ESP32-P4)

## Librerías

- [`../lib/p4audio.py`](../lib/p4audio.py) — API host-side para audio
  (`XinuAudio`, `record`, `playback`, `play_mp3`, playlist).

## Ejemplos

- Audio (todos en `audio/`):
  - Host-side (PC, serial, `p4audio.py`):
    - [`audio/p4_audio_voice.py`](audio/p4_audio_voice.py) — graba con `audio rec` y reproduce con `audio loop`.
    - [`audio/p4_audio_playback_saved.py`](audio/p4_audio_playback_saved.py) — reproduce un audio guardado con `audio play`.
    - [`audio/p4_audio_music.py`](audio/p4_audio_music.py) — reproduce MP3(s) con `audio music`.
  - MicroPython en la placa (`python /ruta/script.py`):
    - [`audio/play_mp3.py`](audio/play_mp3.py) — reproduce MP3 (bloqueante): `python play_mp3.py /music/tema.mp3 [vol]`
    - [`audio/music_play.py`](audio/music_play.py) — reproduce MP3 en segundo plano: `python music_play.py /music/tema.mp3 [vol]`
    - [`audio/music_stop.py`](audio/music_stop.py) — para MP3 en segundo plano
    - [`audio/music_status.py`](audio/music_status.py) — estado del MP3 en segundo plano
    - [`audio/rec_voice.py`](audio/rec_voice.py) — graba y reproduce: `python rec_voice.py [ms]`
    - [`audio/save_voice.py`](audio/save_voice.py) — graba y guarda: `python save_voice.py [ms] [ruta.raw]`
    - [`audio/play_voice.py`](audio/play_voice.py) — reproduce RAW guardado: `python play_voice.py /music/voice.raw`
- Red:
  - [`net/http_server_demo.py`](net/http_server_demo.py) — servidor HTTP con loop en hilo y archivos desde la SD.

## Módulos C del port

En `tools/micropython/ports/xinu/`:

- `modxinu_wifi.c` (`import wifi`)
- `modxinu_system.c` (`import system`)
- `modxinu_audio.c` (`import audio`)
- `modxinu_power.c` (`import power`)
- `modxinu_touch.c` (`import touch`)
- `modxinu_socket.c` (`import socket`)

## TinyVM -> Python (propuesta)

Hoy el arranque usa `boot.tvm` -> `boot.bc` ejecutado por `bootScriptTask`/TinyVM (`shell/xsh_tinyvm.c`, `system/main.c`, `kernel-scripts/boot.tvm`).

La migración a Python requiere cambio de kernel/boot: hacer que `bootScriptTask` ejecute `/boot.py` con MicroPython, o registrar un runner Python.

**Pedir OK antes de modificar kernel/main/boot.**
