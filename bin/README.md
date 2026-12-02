# bin - programas ELF independientes

Cada programa usa `int main(int argc, char **argv)`. No hace falta `_start` en el `.c`.
Arranque comun: `bin/start.S` (`_start -> main`, `call exit`).

## Headers / librerias

- Kernel: `-Iinclude -Icompile -Isystem/platforms/esp32p4 -Isystem/arch/riscv`
- FAT: `-Ifatfs`
- TCC: `-Itools/tcc-riscv32/include`
- Raiz: `-I.`

`include/percpu.h` tiene guard `TCC_XINU` para no exigir `__asm__` RISC-V a TCC.

## Compilar con TCC de la PC (verificado)

```sh
./tools/tcc-riscv32/riscv32-tcc \
  -nostdlib -nostdinc -r \
  -march=rv32im_zicsr -mabi=ilp32 \
  -DRISCV32 -DTCC_XINU \
  -I. -Iinclude -Ifatfs -Icompile \
  -Itools/tcc-riscv32/include \
  -Isystem/platforms/esp32p4 -Isystem/arch/riscv \
  -o bin/ls/ls.elf \
  bin/ls/ls.c bin/start.S
```

Ejecutar en placa: `elf /apps/bin/ls.elf /apps`. `OK=1` del kernel no aplica; este `ls` devuelve `0/1`.

## Compilar dentro de la placa (`scc`)

```sh
scc /apps/bin/ls/ls.c /apps/bin/start.S -o /apps/bin/ls.elf \
  -nostdlib -r -nostdinc -DRISCV32 -DTCC_XINU \
  -I/apps/include -I/apps/fatfs -I/apps
```

`scc` tambien puede anadir `-nostdlib -r`, `-nostdinc`, `-I/apps/include`, `-I/apps/fatfs`, `/apps/bin/start.S`.
Kernel headers en `/apps/include`; FAT en `/apps/fatfs`.

## SD sugerida

```text
/apps/bin/          compilador + programas ELF + start.S
/apps/bin/ls/       ls.c
/apps/bin/cat/      cat.c
/apps/include/      headers del kernel
/apps/fatfs/        headers FAT
/apps/lib/          librerias/runtime
/apps/tinyvm/       conservar
/apps/screen.txt    conservar
/apps/wifi.txt      conservar
```

Sin commit ni push.
