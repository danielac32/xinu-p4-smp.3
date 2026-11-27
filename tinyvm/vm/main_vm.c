#include "vm.h"
#include "tinyvm_mem.h"
#include "../lib/bytecode.h"
#include "../lib/strings_tinyvm.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <services.h>

static const char *DIR_BC = "examples/";

/* ===== host-functions de ejemplo (simulan hardware/archivos) ===== */

static void hf_blink(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int pin = argc > 0 ? (int)args[0] : 0;
    int ms  = argc > 1 ? (int)args[1] : 1000;
    printf("[GPIO %d] blink cada %d ms\n", pin, ms);
    vm_push(vm, T_NUM, 0);
}

static void hf_gpio_write(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int pin = argc > 0 ? (int)args[0] : 0;
    int lvl = argc > 1 ? (int)args[1] : 0;
    printf("[GPIO %d] = %d\n", pin, lvl);
    vm_push(vm, T_NUM, 0);
}

static void hf_delay(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int ms = argc > 0 ? (int)args[0] : 0;
    printf("[delay] %d ms\n", ms);
    vm_push(vm, T_NUM, 0);
}

static void hf_adc_read(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int pin = argc > 0 ? (int)args[0] : 0;
    printf("[ADC %d] = 2048 (simulado)\n", pin);
    vm_push(vm, T_NUM, 2048);
}

static void hf_read_file(VM *vm, int argc, const int32_t *args, const int *types) {
    if (argc < 1 || types[0] != T_STR) {
        vm_push(vm, T_STR, (int32_t)vm_make_str(vm, "", 0));
        return;
    }
    StrObj *fname = (StrObj *)args[0];
    printf("[fs] leer '%s' -> content (simulado)\n", fname->data);
    const char *content = "id=42\nmodo=auto";
    vm_push(vm, T_STR, (int32_t)vm_make_str(vm, content, (int)strlen(content)));
}

static void hf_print_str(VM *vm, int argc, const int32_t *args, const int *types) {
    if (argc < 1 || types[0] != T_STR) { vm_push(vm, T_NUM, 0); return; }
    StrObj *s = (StrObj *)args[0];
    printf("STR: %s\n", s->data);
    vm_push(vm, T_NUM, 0);
}

static void hf_temp_pin(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int pin = argc > 0 ? (int)args[0] : 0;
    int temp = 20 + (int)((pin * 7) % 15);   /* simula 20..34 C */
    printf("[temp pin %d] = %d C (simulado)\n", pin, temp);
    vm_push(vm, T_NUM, temp);
}

/* ---- Registro generico del kernel ---------------------------------- */
/* TinyVM no conoce nombres concretos: start/wait/stop/status/list solo
 * hablan con system/services.c.  Anadir una tarea o servicio no toca la VM. */

static void hf_start(VM *vm, int argc, const int32_t *args, const int *types)
{
    int rc;

    if (argc < 1 || types[0] != T_STR)
    {
        vm_push(vm, T_NUM, 1);
        return;
    }
    rc = svc_start(((StrObj *)args[0])->data);
    vm_push(vm, T_NUM, (rc == OK) ? 0 : 1);
}

static void hf_wait(VM *vm, int argc, const int32_t *args, const int *types)
{
    int rc;

    if (argc < 1 || types[0] != T_STR)
    {
        vm_push(vm, T_NUM, 1);
        return;
    }
    rc = svc_wait(((StrObj *)args[0])->data);
    vm_push(vm, T_NUM, (rc == OK) ? 0 : 1);
}

static void hf_stop(VM *vm, int argc, const int32_t *args, const int *types)
{
    int rc;

    if (argc < 1 || types[0] != T_STR)
    {
        vm_push(vm, T_NUM, 1);
        return;
    }
    rc = svc_stop(((StrObj *)args[0])->data);
    vm_push(vm, T_NUM, (rc == OK) ? 0 : 1);
}

static void hf_status(VM *vm, int argc, const int32_t *args, const int *types)
{
    int rc;

    if (argc < 1 || types[0] != T_STR)
    {
        vm_push(vm, T_NUM, 1);
        return;
    }
    rc = svc_status(((StrObj *)args[0])->data);
    vm_push(vm, T_NUM, (rc == 1) ? 0 : 1);
}

static void hf_list(VM *vm, int argc, const int32_t *args, const int *types)
{
    (void)argc; (void)args; (void)types;
    svc_list();
    vm_push(vm, T_NUM, 0);
}

static void hf_sleep(VM *vm, int argc, const int32_t *args, const int *types)
{
    int ms;

    (void)types;
    ms = (argc > 0) ? (int)args[0] : 0;
    if (ms < 0) ms = 0;
    sleep((uint)ms);
    vm_push(vm, T_NUM, 0);
}

#define NATIVES_HARDWARE
#define NATIVE_N(name, min_a, max_a) { #name, hf_##name },
static const HostFn HOST_FUNCS[] = {
#include "../lib/native_list.inc"
};
#undef NATIVE_N
#undef NATIVES_HARDWARE
#define HOST_FUNC_COUNT (int)(sizeof(HOST_FUNCS) / sizeof(HOST_FUNCS[0]))

static Bytecode *new_bytecode(void) {
    return tvm_calloc(1, sizeof(Bytecode));
}

static void free_bytecode(Bytecode *bc) {
    strings_free(bc);
    tvm_free(bc);
}

static void usage(const char *prog) {
    printf("Uso: %s <archivo.bc> [arg1 arg2 ...] [opciones]\n", prog);
    printf("  %s <archivo.bc> [args]  Ejecuta el bytecode con la VM\n", prog);
    printf("   (los argumentos tras el .bc se pasan al script como strings,\n");
    printf("    accesibles via hostcall(\"argc\") y hostcall(\"arg\", i))\n");
    printf("   (si el .bc no existe en el cwd, se busca en %s)\n", DIR_BC);
    printf("  %s version             Muestra version\n", prog);
}

int main_vm(int argc, char **argv) {
    if (argc < 2) { usage(argv[0]); return 1; }

    if (strcmp(argv[1], "version") == 0 ||
        (strcmp(argv[1], "-v") == 0)) {
        printf("TinyVM VM %d.%d\n", TINYVM_VERSION_MAJOR, TINYVM_VERSION_MINOR);
        return 0;
    }

    const char *path = argv[1];

    Bytecode *bc = new_bytecode();
    if (!bc) { fprintf(stderr, "Error: sin memoria\n"); return 1; }

    bool ok;
    if (bytecode_load(path, bc)) {
        ok = true;
    } else {
        char alt[512];
        snprintf(alt, sizeof(alt), "%s%s", DIR_BC, path);
        if (!bytecode_load(alt, bc)) {
            fprintf(stderr, "No se pudo cargar %s (ni %s)\n", path, alt);
            free_bytecode(bc);
            return 1;
        }
        ok = true;
    }

    bool r = ok && vm_run_args(bc, HOST_FUNCS, HOST_FUNC_COUNT,
                               argc - 2, (const char **)&argv[2]);
    free_bytecode(bc);
    return r ? 0 : 1;
}
