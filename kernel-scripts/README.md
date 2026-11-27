# Scripts de arranque y operación del kernel

Aquí viven los `.tvm` que orquestan el kernel. Están separados de
`tinyvm/examples/` porque **no son demos del lenguaje**: son parte del arranque
y de la operación de la placa.

## Regla de oro

La VM no conoce funciones, pilas, cores ni servicios concretos. Solo conoce
nombres registrados en `system/main.c` mediante `svc_register(...)`.

Para añadir algo nuevo:

1. Registrar el nombre en `system/main.c`.
2. Referenciarlo aquí con `start("nombre")`, `wait("nombre")`,
   `stop("nombre")`, `status("nombre")` o `list()`.

API disponible en los scripts:

| llamada        | efecto                                                        |
|----------------|---------------------------------------------------------------|
| `start(nombre)`| arranca la entrada registrada; `0` = OK                        |
| `wait(nombre)` | espera a que termine una tarea registrada; `0` = OK            |
| `stop(nombre)` | para una tarea registrada; `0` = OK                            |
| `status(nombre)`| `0` = activo, `1` = parado/desconocido                        |
| `list()`       | imprime el registro                                           |
| `sleep(ms)`    | duerme ms milisegundos (nativo genérico, sin busy-wait)        |

## Scripts

- `boot.tvm` → `/boot.bc`: arranque automático. `main.c` lanza la tarea
  registrada `bootscript`, que ejecuta este bytecode.
- `services.tvm` → `/services.bc`: arranca/reaplica los servicios a mano.
- `watchdog.tvm` → `/watchdog.bc`: comprueba servicios con `status()` y los
  reinicia con `start()`, durmiendo con `sleep()`.
- `apps.tvm` → `/apps.bc`: lanza apps TinyVM registradas por nombre. Cada app
  es un `.bc` de la microSD registrado en `main.c` con `svc_register_bc()`;
  el runner comun `vmAppTask()` recibe la ruta como argumento.

## Compilar y desplegar en la placa

Los `.bc` se guardan en la raíz de la microSD:

```sh
tinycc /boot.tvm -o /boot.bc
tinycc /services.tvm -o /services.bc
tinycc /watchdog.tvm -o /watchdog.bc
tinycc /apps.tvm -o /apps.bc

# bytecode de las apps registradas en main.c
tinycc /apps/hello.tvm -o /apps/hello.bc
tinycc /apps/contador.tvm -o /apps/contador.bc
```

Ejecutar a mano:

```sh
tinyvm /services.bc
tinyvm /watchdog.bc
```

Tras cambiar `tinyvm/lib/native_list.inc`, regenerar los objetos del
compilador y de la VM antes de flashear (no hay dependencias automáticas):

```sh
touch tinyvm/vm/vm.c tinyvm/compiler/natives.c
cd compile && make
```

`tinyvm/tests/check_native_sync.sh` avisa si algún `.o` quedó más viejo que
`native_list.inc`.
