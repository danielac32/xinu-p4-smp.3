#ifndef TINYVM_VM_H
#define TINYVM_VM_H

#include "../lib/common.h"
#include <stdio.h>

#define T_HOST_NUM T_NUM
#define T_HOST_STR T_STR
#define T_HOST_ARR T_ARR

/* asigna un string en el arena de la VM (para devolver desde host-fn) */
StrObj *vm_make_str(VM *vm, const char *data, int len);

/* asigna un array en el arena de la VM (para devolver desde host-fn) */
ArrObj *vm_make_arr(VM *vm, int len);

/* empuja un valor tipado al tope de la pila (para devolver desde host-fn) */
void vm_push(VM *vm, int type, int32_t v);

/* ejecuta el bytecode con un conjunto de host-functions registradas */
bool vm_run_ctx(Bytecode *bc, const HostFn *hosts, int host_count);

/*
 * ejecuta el bytecode con host-functions y argumentos de script (como sys.argv).
 * `argc`/`argv` se exponen al script via hostcall("argc") y hostcall("arg", i).
 */
bool vm_run_args(Bytecode *bc, const HostFn *hosts, int host_count,
                 int argc, const char **argv);

/* conversor string -> numero (usa para to_number en host-fns) */
int32_t vm_parse_num(const char *s, size_t len);

/* ejecuta el bytecode sin host-functions */
bool vm_run(Bytecode *bc);

#endif
