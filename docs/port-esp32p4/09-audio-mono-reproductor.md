# Audio: bug del slot mono y reproductor MP3 de la shell

Notas medidas en placa sobre el árbol de trabajo (2026-12-02). Nada de esto
está commiteado. Cubre dos cosas que se tocaron juntas:

1. la causa real del **silencio intermitente** al grabar y reproducir la voz;
2. el **reproductor MP3 no bloqueante** de la shell (`audio music`).

---

## 1. Silencio intermitente al reproducir la voz (causa raíz)

### Síntoma

En `p4demoTask` (y en `audio loop`) la grabación salía con pico bueno y la
reproducción se oía **unas veces sí y otras no**, sin patrón aparente al
principio y luego claramente alterno. Los contadores del driver estaban
perfectos en las tomas mudas:

- `rec pico` distinto de cero,
- `out` (muestras sacadas por el I2S) igual a lo escrito,
- `gaps = 0`,
- registros del ES8311 idénticos en las tomas buenas y en las mudas.

Por eso parecía hardware, DMA o una enable/disable del codec. No lo era.

### Causa

El ADC del ES8311 es **mono** y entrega la muestra en **un solo slot** del par
estéreo (izquierdo o derecho). El slot donde cae **cambia entre capturas**:
depende del flanco en que arranca el RX del I2S, no de una configuración fija
del codec.

El código duplicaba siempre el slot izquierdo sobre el derecho:

```c
data[i + 2] = data[i];      /* izquierda -> derecha */
data[i + 3] = data[i + 1];
```

Cuando la voz caía en el slot **derecho**, esa copia metía ceros encima y
borraba la toma. Como el pico de grabación se medía sobre **las dos mitades**
antes de duplicar, el `rec pico` salía bien, pero el buffer que se mandaba al
DAC quedaba mudo. De ahí el patrón: grabación correcta, reproducción muda.

La shell con un tono no fallaba porque el tono se genera en **los dos slots**;
solo la voz (mono, un slot) lo destapaba.

### Prueba en placa

Añadiendo a `audio rec` la medida de cada mitad por separado:

```
rec1: izq 2732,  der 0      -> slot IZQUIERDO   pico tras duplicar 2732
rec2: izq 0,     der 2746   -> slot DERECHO     pico tras duplicar 2746  (antes: 0, mudo)
rec3: izq 27328, der 2724   -> slot IZQUIERDO   pico tras duplicar 27328
rec4: izq 2800,  der 9376   -> slot DERECHO     pico tras duplicar 9376  (antes: 2800, casi mudo)
```

Se ve el slot cambiando de toma en toma y cómo el duplicado viejo habría
borrado las tomas con el dato a la derecha. El caso `rec2` es el diagnóstico
limpio: izquierda a cero y toda la señal en la derecha.

### Arreglo

`v_dup_mono()` (en `shell/p4demoTask.c`) y el duplicado de `audio rec` (en
`shell/xsh_audio.c`) eligen ahora, **trama a trama**, la mitad de **mayor
amplitud** y la copian a las dos:

```c
int16_t mono = (|l| >= |r|) ? l : r;
data[i]     = low(mono);
data[i + 1] = high(mono);
data[i + 2] = data[i];
data[i + 3] = data[i + 1];
```

Da igual en qué slot caiga el micro: la señal real se conserva. `audio rec`
imprime además `pico izq / der` para poder ver el slot de cada toma.

El arreglo es deliberadamente **por frame y no por bloque**: el slot puede
cambiar entre capturas, así que no se puede decidir una vez al principio. La
alternativa de hardware (registro `0x09 SDP_IN_SEL`, bit 7, para forzar el slot
del DAC) se descartó porque el orden de slots del ADC y del DAC no coincide de
forma garantizada en esta placa; la duplicación por amplitud no depende de eso.

### Cómo comprobarlo

```
audio rec 3000        # imprime `pico izq / der` y si el slot fue I o D
audio loop            # debe oírse siempre, no una de cada dos
audio tonecap 1000    # graba un tono y mide cada mitad por separado
audio stest           # comparativa de duplicados sobre la misma toma
audio stestseq        # varias tomas seguidas para ver la alternancia
audio bck             # BCLK medido sin arrancar relojes
```

Ficheros tocados por esta parte:

- `shell/p4demoTask.c` — `v_dup_mono()` robusto, sin logs de depuración.
- `shell/xsh_audio.c` — duplicado robusto en `audio rec`, diagnóstico de
  slots y comandos de prueba (`tonecap`, `stest`, `stestseq`, `bck`).

---

## 2. Reproductor MP3 no bloqueante: `audio music`

Referencia de comportamiento: `examples/p4-elfsdk/apps/musica/musica.c`.
El decodificador MP3 ya vive en el kernel (`system/mp3.c`, minimp3) y entrega
siempre estéreo de 16 bits a 48 kHz, que es justo el formato del device de
audio. Por eso el reproductor de la shell no toca ni el codec ni el I2S: solo
alimenta el mismo `write()` que usa `audio play`, pero con PCM decodificado.

### Uso

```
audio music /music/tema.mp3        # reproduce en segundo plano al 80 %
audio music /music/tema.mp3 60     # al 60 % (se limita a 1..100)
audio music                        # estado: fichero, posición y volumen
audio music stop                   # para y libera el hardware
audio vol 40                       # volumen en caliente (comando ya existente)
```

- La ruta pasa por `fs_resolve()`, así que vale la ruta que entiende la FAT
  (`/music/tema.mp3`, `S:/...`, etc.).
- El volumen por defecto es **80 %**; los valores fuera de rango se recortan a
  `1..100` (el 0 se trata como «sin pedir» en el arranque del pipeline, por eso
  no se permite).
- `audio music` sin argumentos solo informa; no cambia nada.
- `audio music stop` es la única parada ordenada; no hay `pause`, `resume`,
  `seek` ni `loop`.

### Cómo funciona

`audio music FICHERO [VOL]` crea una hebra (`create`, 32 KB de pila,
`SHELL_CMDPRIO`) y **vuelve al instante**: la consola no se bloquea. La hebra
abre su propio descriptor de `/dev/audio0` (su `open/close` es `ionull`, así
que no interfiere con otros descriptores), pone volumen y desmutea, monta el
stream y va haciendo `mp3_leer()` + `write()` en tramas de 2048 frames
(8 KB de PCM).

```
audio_music()  [shell]
  ├─ comprueba FAT montada y resuelve la ruta
  ├─ si ya suena otro: stop + espera a que suelte
  ├─ ajusta volumen 1..100 (def. 80)
  └─ create(music_thread, 32 KB, SHELL_CMDPRIO) → ready → vuelve

music_thread()
  ├─ getdev("/dev/audio0")
  ├─ control(VOLUME, vol); control(MUTE, 0)
  ├─ mp3_abrir(path)         (valida que sea MP3 de verdad)
  ├─ control(STREAM, 1)      (monta la salida)
  ├─ psram_malloc(2048 * 4)  (8 KB de PCM)
  └─ mientras no haya stop:
        n = mp3_leer(pcm, 2048)
        write(fd, pcm, n * 4)          (acepta escrituras parciales)
     fin natural → control(STREAM_WAIT)  (deja sonar el anillo)
     control(STREAM, 0) → mp3_cerrar() → psram_free() → close()
```

Detalles que importan:

- **Fin natural**: se espera a que el anillo termine de sonar
  (`AUDIO_CTRL_STREAM_WAIT`) y luego se baja la salida. Un `stop` explícito
  corta sin esperar; el `control(STREAM, 0)` apaga el pipeline, silencia el
  codec y apaga el amplificador.
- **Escrituras parciales**: `write()` puede devolver menos de lo pedido; el
  bucle avanza el puntero y reintenta. Si devuelve `0`, duerme 2 ticks para no
  girar en vacío.
- **Cambio de tema**: arrancar otro fichero pone `stop`, espera a que la hebra
  anterior salga y crea la nueva. Hay un solo tema a la vez.
- **Estado**: `audio music` usa `mp3_ms_actual()` / `mp3_ms_total()` del
  decodificador; solo tiene sentido mientras `music.active` está a 1. Al
  terminar, el estado vuelve a `music: parado`.

### El decodificador (`system/mp3.c`)

- **minimp3**, dominio público, en el **kernel**. No va en un ELF porque el
  texto de una app ELF se ejecuta por la ventana directa de PSRAM
  (`0x88......`), sin caché de instrucciones; un decodificador de este tamaño
  ahí no llegaría a tiempo real. En el kernel corre desde flash con su caché.
- Salida **siempre estéreo, 16 bits, 48 kHz**, el formato exacto del cable
  (`include/audio.h`). Si el MP3 es de 44,1 kHz se remuestrea con
  interpolación lineal en 16.16 y aritmética entera; a 48 kHz el paso es
  65536 y la interpolación es una copia exacta.
- Salta la cabecera **ID3v2** si existe y estima la duración con
  tamaño/bitrate. La posición se cuenta a la salida (48 kHz), no por bytes.
- **Un solo decodificador global, no reentrante**: no se pueden abrir dos
  ficheros a la vez. Por eso el reproductor del kernel y la app ELF `musica`
  **no pueden sonar simultáneamente**.
- La FPU **sí es segura**: `system/arch/riscv/ctxsw.S` guarda y restaura
  `f0-f31` y `fcsr` en cada cambio de contexto. El aviso antiguo de «minimp3
  viola la regla de no-float» era incorrecto en este árbol; minimp3 puede ser
  expropiado a mitad de cálculo sin corromper nada. Lo que sigue siendo cierto
  es lo de arriba: hay un único estado global.

### Verificación en placa

Probado con ficheros reales de la microSD:

- `audio music FICHERO` devuelve el prompt **inmediatamente**; la shell sigue
  usable mientras suena.
- `audio music` avanza en tiempo real: en una prueba, `0:10 → 0:19 → 0:27 →
  0:36` sobre el total estimado.
- Lanzar otro tema para el anterior automáticamente y arranca el nuevo.
- `audio music stop` responde `music: parado` y deja el codec muteado y el
  amplificador apagado; después se puede usar `audio play`, `audio rec`, etc.
- Al terminar el fichero, la hebra espera a que el anillo se vacíe (no corta
  el final) y después imprime `music: fin`.

### Límites y cosas que no hace

- **Un tema a la vez** y **un solo decodificador**. No hay mezcla ni dos
  reproductores.
- **Solo MP3** (minimp3 con `MINIMP3_ONLY_MP3`). `.m4a`/AAC, MP2, OGG, FLAC y
  WAV comprimido no pasan por aquí; `audio play` sigue siendo para WAV/PCM sin
  comprimir y **bloquea**.
- **Sin seek, sin pausa, sin loop, sin reanudar**. Para repetir hay que volver
  a lanzar el fichero; para parar, `audio music stop`.
- **El FS no requiere un candado extra durante la reproducción.** `system/mp3.c`
  incluye `fslock.h` y conserva nombres `_nolock`, pero **no llama a `fs_lock()` /
  `fs_unlock()`**: no hace falta, porque FATFS ya expone su candado reentrante
  (`fatLibLock`/`fatLibUnlock`); añadir `fs_lock()` sería un doble candado. Evita
  `ls`, `elf_run`, `httpd` o cualquier lectura intensiva de la SD mientras suena un
  MP3: el acceso queda serializado por la librería FAT.
- **Espera de parada acotada**: `music_wait_idle()` espera como máximo 2 s
  (400 × 5 ms). Si la hebra no saliera en ese plazo, lanzar otro tema podría
  crear una segunda hebra; en las pruebas siempre salió mucho antes.
- **Memoria**: 32 KB de pila de hebra, 8 KB de PCM por bloque y el estado del
  decodificador (~24 KB) más la ventana de lectura de 8 KB, todo en PSRAM.
- **Volumen**: el porcentaje es lineal sobre el registro del DAC, que a su vez
  es lineal en dB (0,5 dB/paso). 75 % = 0 dB y 100 % = +32 dB con riesgo de
  recorte; ver el aviso de escala en `AGENTS.md` §6.

### Ficheros

- `shell/xsh_audio.c` — `audio_music()`, `music_thread()`, estado global,
  ayuda y despacho del subcomando.
- `system/mp3.c` / `include/mp3.h` — decodificador y API
  (`mp3_abrir`, `mp3_leer`, `mp3_cerrar`, `mp3_ms_*`, `mp3_rebobinar`).
- `device/audio/audioOps.c` — `write()`/`control()` del device; el reproductor
  no añade rutas nuevas.
- `device/audio/audioOut.c` — `STREAM`, `STREAM_WAIT` y la secuencia de
  arranque/parada del pipeline.
- `examples/p4-elfsdk/apps/musica/musica.c` — referencia de comportamiento de
  la app ELF (no se usa desde la shell).
