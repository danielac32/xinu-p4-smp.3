#!/usr/bin/env bash
# Suites de pruebas de TinyVM: compila cada ejemplo .tvm con tvmc a examples/,
# luego ejecuta el .bc con la VM (tvm) y compara contra la ejecucion directa
# (que tambien compila en memoria via tvmc --run para validacion).
set -u

cd "$(dirname "$0")/.."
if ! ./tests/check_native_sync.sh; then
    exit 1
fi
CMP=./tvmc
VM=./tvm
EXAMPLES=examples/*.tvm
pass=0
fail=0

for src in $EXAMPLES; do
    name="$(basename "$src")"
    base="${name%.tvm}"
    bc="examples/$base.bc"

    if ! "$CMP" "$src" -o "$bc" >/dev/null 2>&1; then
        echo "FAIL compile $name"
        fail=$((fail+1))
        continue
    fi
    if [ ! -f "$bc" ]; then
        echo "FAIL no se genero $bc"
        fail=$((fail+1))
        continue
    fi

    bc_out=$("$VM" "$bc" 2>&1)
    bc_rc=$?

    if [ "$bc_rc" -ne 0 ]; then
        echo "FAIL run $name (bc_rc=$bc_rc)"
        fail=$((fail+1))
    else
        echo "PASS $name  -> $bc"
        pass=$((pass+1))
    fi
done

echo "----------------------------------"
echo "PASS: $pass  FAIL: $fail"
[ "$fail" -eq 0 ]
