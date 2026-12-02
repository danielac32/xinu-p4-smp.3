# Estado `scc` TCC dentro de Xinu (ESP32-P4)

## Objetivo
Compilador completo dentro de la placa; salida ELF cargable por `elfload`; `int main(int argc, char **argv)`; `start.S` comun; headers del kernel; sin syscalls.

## Lo que funciona
- TCC RV32 host: `tools/tcc-riscv32/riscv32-tcc`.
- `bin/start.S`, `bin/ls/ls.c`, `bin/cat/cat.c`.
- `scc` enlazado en kernel llama `tcc_main`.
- `scc` `-nostdlib -r -nostdinc -DRISCV32 -DTCC_XINU`, `start.S`, `/apps/include`, `/apps/fatfs`, `/apps`.
- `scc` `tcc_setjmp/tcc_longjmp`; `exit` no-op eliminado.
- `scc` `tcc_arena_release`.
- `TCC_ARENA_SIZE=16MB`.
- FAT API: `fl_fopen`, `fl_fclose`, `fl_fread`, `fl_fwrite`, `fl_fseek`, `fl_ftell`, `fl_fputc`, `fl_fgetc`, `fl_remove`.
- `fputc(0,f)` padding reemplazado por `fwrite` para ELF.
- `include/percpu.h` `#ifdef TCC_XINU`.
- **PC TCC verificado:** `ls.elf`, `_start`, `main`, `elf: exit(0)`.

## Lo que NO funciona
- `scc` on-board no genera `ls_scc.elf`.
- `scc` no es PC TCC.
- `fputc/fopen/fseek/exit/lseek/fwrite/fprintf` no son `fl_*`.
- `fprintf` stdio; `exit` `elfload`; `lseek` `fl_fseek`.
- `<kernel.h>`, `<system/arch/riscv/interrupt.h>`, `<queue.h>`, `<semaphore.h>`.
- headers `/apps/include`, `/apps/fatfs`, `/apps/system/...`.
- `memory full (arena)` con 8MB; con 16MB luego `<kernel.h>` no encontrado.
- `mcause=5`.
- no verifica `scc_failed`, `tcc_main`, `main`, `.symtab`, `_start`.
- `/apps/include/system/arch/riscv/interrupt.h`.
- `/apps/include/kernel.h`.
- `/apps/include/queue.h`.
- `/apps/include/semaphore.h`.

## Solucion pendiente
Comparar `scc` con PC TCC; subir `include/` completo; `-I` identicos; `fl_*`; revisar `tcc_open/tcc_close`; `_tcc_error`; `tcc_main`; `scc` retorno; no `scc` no-op.



## Estado final
TCC enlazado en kernel y comando `scc` eliminados. TCC disponible solo en PC (`tools/tcc-riscv32/riscv32-tcc`). `elfload`, exports y `bin/` se conservan.
