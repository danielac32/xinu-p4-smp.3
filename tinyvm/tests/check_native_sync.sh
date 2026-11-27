#!/usr/bin/env bash
# Comprueba que los objetos que GENAN la tabla de natives no esten desfasados
# respecto a native_list.inc.  El build no tiene DEPFLAGS, asi que un cambio en
# el .inc no recompila por si solo vm.c ni natives.c: era la causa del error
# historico "funcion no definida (ip N)" al arrancar con un /boot.bc viejo.
set -u

cd "$(dirname "$0")/../.."      # raiz del repo
INC=tinyvm/lib/native_list.inc
OBJS=(
    tinyvm/vm/vm.o
    tinyvm/compiler/natives.o
    tinyvm/vm/main_vm.o
)

fail=0
for obj in "${OBJS[@]}"; do
    if [ ! -f "$obj" ]; then
        echo "FAIL: no existe $obj (compila el kernel antes de ejecutar los tests)"
        fail=1
        continue
    fi
    if [ "$INC" -nt "$obj" ]; then
        echo "FAIL: $obj es mas viejo que $INC"
        echo "       touch tinyvm/vm/vm.c tinyvm/compiler/natives.c && make"
        fail=1
    fi
done

if [ "$fail" -ne 0 ]; then
    echo "Tabla de natives desincronizada."
    exit 1
fi

echo "OK: tabla de natives sincronizada ($INC)"
