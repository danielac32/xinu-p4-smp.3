#include "vm.h"
#include "tinyvm_mem.h"
#include "../lib/strings_tinyvm.h"
#include <stdlib.h>
#include <string.h>
#include <timer.h> 

#define ARENA_BLOCK_SIZE 8192

void arena_init(Arena *a) { a->head = NULL; a->tail = NULL; a->total_used = 0; a->oom = false; }

void *arena_alloc(Arena *a, size_t size) {
    size = (size + 7) & ~(size_t)7;
    if (a->total_used + size > MAX_MEMORY) {
        a->oom = true;
        return NULL;
    }
    if (!a->tail || a->tail->used + size > a->tail->size) {
        size_t block_size = size > ARENA_BLOCK_SIZE ? size + sizeof(ArenaBlock) : ARENA_BLOCK_SIZE;
        ArenaBlock *b = tvm_malloc(block_size);
        if (!b) return NULL;
        b->size = block_size - sizeof(ArenaBlock);
        b->used = 0;
        b->next = NULL;
        if (a->tail) a->tail->next = b;
        else a->head = b;
        a->tail = b;
    }
    void *ptr = &a->tail->data[a->tail->used];
    a->tail->used += size;
    a->total_used += size;
    return ptr;
}

void arena_free(Arena *a) {
    ArenaBlock *b = a->head;
    while (b) { ArenaBlock *next = b->next; tvm_free(b); b = next; }
    a->head = NULL;
    a->tail = NULL;
}

static StrObj *make_str(VM *vm, const char *data, int len) {
    if (vm->arena->oom) return &vm->empty_str;
    StrObj *s = arena_alloc(vm->arena, sizeof(StrObj));
    if (!s) return &vm->empty_str;
    s->data = arena_alloc(vm->arena, len + 1);
    if (!s->data) return &vm->empty_str;
    s->len = len;
    if (data && len > 0) memcpy(s->data, data, len);
    s->data[len] = '\0';
    return s;
}

static ArrObj *make_arr(VM *vm, int32_t len) {
    if (vm->arena->oom) return &vm->empty_arr;
    ArrObj *a = arena_alloc(vm->arena, sizeof(ArrObj));
    if (!a) return &vm->empty_arr;
    a->data = arena_alloc(vm->arena, len * sizeof(int32_t));
    a->types = arena_alloc(vm->arena, len * sizeof(int));
    if (!a->data || !a->types) {
        a->len = 0;
        a->capacity = 0;
        return a;
    }
    a->len = len;
    a->capacity = len;
    return a;
}

static int32_t dbl_bits(double d) {
    int32_t x;
    memcpy(&x, &d, sizeof(x));
    return x;
}

static double fmod_d(double a, double b) {
    long long q = (long long)(a / b);
    return a - (double)q * b;
}

static void runtime_error(VM *vm, const char *msg) {
    fprintf(stderr, "Error de ejecucion: %s (ip %d)\n", msg, vm->ip);
    vm->halt = 1;
    vm->ip = -1;
}

static void push(VM *vm, int type, int32_t v) {
    if (vm->sp >= MAX_STACK) { runtime_error(vm, "desbordamiento de pila"); return; }
    vm->stack[vm->sp] = v;
    vm->stack_types[vm->sp] = type;
    if (type == T_FLOAT) {
        double d;
        memcpy(&d, &v, sizeof(d));
        vm->stack_f[vm->sp] = d;
    } else {
        vm->stack_f[vm->sp] = (double)v;
    }
    vm->sp++;
}

static void push_f(VM *vm, double v) {
    push(vm, T_FLOAT, dbl_bits(v));
}

static int32_t pop(VM *vm, int *type) {
    if (vm->sp <= 0) { runtime_error(vm, "pila vacia"); *type = T_NUM; return 0; }
    vm->sp--;
    *type = vm->stack_types[vm->sp];
    return vm->stack[vm->sp];
}

static double pop_f(VM *vm, int *type) {
    if (vm->sp <= 0) { runtime_error(vm, "pila vacia"); *type = T_NUM; return 0; }
    vm->sp--;
    *type = vm->stack_types[vm->sp];
    return vm->stack_f[vm->sp];
}

StrObj *vm_make_str(VM *vm, const char *data, int len) {
    return make_str(vm, data, len);
}

ArrObj *vm_make_arr(VM *vm, int len) {
    return make_arr(vm, len);
}

void vm_push(VM *vm, int type, int32_t v) {
    push(vm, type, v);
}

static int32_t read_imm16(VM *vm) {
    int32_t lo = vm->code[vm->ip++];
    int32_t hi = vm->code[vm->ip++];
    return lo | (hi << 8);
}

static ArrObj *arr_grow(VM *vm, ArrObj *arr, int32_t need) {
    if (need > MAX_ARRAY_LEN) { runtime_error(vm, "array demasiado grande"); return NULL; }
    if (need <= arr->capacity) return arr;
    int32_t nc = arr->capacity > 0 ? arr->capacity : 4;
    while (nc < need) nc *= 2;
    int32_t *nd = arena_alloc(vm->arena, nc * sizeof(int32_t));
    int *nt = arena_alloc(vm->arena, nc * sizeof(int));
    if (arr->len > 0) {
        memcpy(nd, arr->data, arr->len * sizeof(int32_t));
        memcpy(nt, arr->types, arr->len * sizeof(int));
    }
    arr->data = nd;
    arr->types = nt;
    arr->capacity = nc;
    return arr;
}

static uint8_t read_u8(VM *vm) { return vm->code[vm->ip++]; }

bool vm_run(Bytecode *bc) {
    return vm_run_args(bc, NULL, 0, 0, NULL);
}

bool vm_run_ctx(Bytecode *bc, const HostFn *hosts, int host_count) {
    return vm_run_args(bc, hosts, host_count, 0, NULL);
}

int32_t vm_parse_num(const char *s, size_t len) {
    char buf[64];
    if (len >= sizeof(buf)) len = sizeof(buf) - 1;
    memcpy(buf, s, len);
    buf[len] = '\0';
    char *end = NULL;
    if (len > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        return strtol(buf, &end, 16);
    return strtol(buf, &end, 10);
}

static int32_t start_ticks = -1;
static int32_t host_millis(void) {
     
    return (int32_t)millis();
}

static void hf_internal_argc(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)args; (void)types; (void)argc;
    vm_push(vm, T_NUM, vm->script_argc);
}

static void hf_internal_arg(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int idx = argc > 0 ? (int)args[0] : 0;
    if (idx < 0 || idx >= vm->script_argc) { vm_push(vm, T_STR, (int32_t)make_str(vm, "", 0)); return; }
    const char *s = vm->script_argv[idx];
    vm_push(vm, T_STR, (int32_t)make_str(vm, s, (int)strlen(s)));
}

static void hf_internal_argv(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)argc; (void)args; (void)types;
    ArrObj *arr = make_arr(vm, vm->script_argc);
    if (arr->data && arr->types) {
        for (int i = 0; i < vm->script_argc; i++) {
            StrObj *s = make_str(vm, vm->script_argv[i], (int)strlen(vm->script_argv[i]));
            arr->data[i] = (int32_t)s;
            arr->types[i] = T_STR;
        }
    }
    vm_push(vm, T_ARR, (int32_t)arr);
}

static void hf_internal_atoi(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    if (argc < 1 || types[0] != T_STR) { vm_push(vm, T_NUM, 0); return; }
    StrObj *s = (StrObj *)args[0];
    vm_push(vm, T_NUM, vm_parse_num(s->data, (size_t)s->len));
}

static void hf_internal_str(VM *vm, int argc, const int32_t *args, const int *types) {
    char buf[32];
    int len;
    if (argc > 0 && types[0] == T_FLOAT) {
        double d;
        memcpy(&d, &args[0], sizeof(d));
        len = snprintf(buf, sizeof(buf), "%g", d);
    } else {
        int32_t n = argc > 0 ? args[0] : 0;
        len = snprintf(buf, sizeof(buf), "%lld", (long long)n);
    }
    vm_push(vm, T_STR, (int32_t)make_str(vm, buf, len));
}

static void hf_internal_hex(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int32_t n = argc > 0 ? args[0] : 0;
    char buf[32];
    int len = snprintf(buf, sizeof(buf), "0x%llx", (unsigned long long)n);
    vm_push(vm, T_STR, (int32_t)make_str(vm, buf, len));
}

static void hf_internal_millis(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)argc; (void)args; (void)types;
    vm_push(vm, T_NUM, host_millis());
}

static void hf_internal_random(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int32_t lo = argc > 0 ? args[0] : 0;
    int32_t hi = argc > 1 ? args[1] : 100;
    if (hi <= lo) { vm_push(vm, T_NUM, lo); return; }
    vm_push(vm, T_NUM, lo + (rand() % (hi - lo + 1)));
}

static void hf_internal_abs(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int32_t n = argc > 0 ? args[0] : 0;
    vm_push(vm, T_NUM, n < 0 ? -n : n);
}

static void hf_internal_random_seed(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    if (argc >= 1) srand((unsigned)args[0]);
    printf("[rng] semilla = %d\n", (int)(argc >= 1 ? args[0] : 0));
    vm_push(vm, T_NUM, 0);
}

static void hf_internal_sum(VM *vm, int argc, const int32_t *args, const int *types) {
    (void)types;
    int32_t total = 0;
    for (int i = 0; i < argc; i++) total += args[i];
    vm_push(vm, T_NUM, total);
}

#define NATIVES_CORE
#define NATIVE_N(name, min_a, max_a) { #name, hf_internal_##name },
static const HostFn INTERNAL_HOSTS[] = {
#include "../lib/native_list.inc"
};
#undef NATIVE_N
#undef NATIVES_CORE
#define INTERNAL_HOST_COUNT (int)(sizeof(INTERNAL_HOSTS) / sizeof(INTERNAL_HOSTS[0]))

static bool vm_run_core(Bytecode *bc, const HostFn *hosts, int host_count,
                        int src_argc, const char **src_argv) {
    Arena arena;
    arena_init(&arena);
    VM *vm = tvm_calloc(1, sizeof(VM));
    if (!vm) { arena_free(&arena); return false; }
    vm->bc = bc;
    vm->arena = &arena;
    vm->code = bc->main_code;
    vm->ip = 0;
    vm->halt = 0;
    vm->cur_func = -1;
    vm->hosts = hosts;
    vm->host_count = host_count;
    vm->script_argc = src_argc;
    vm->script_argv = src_argv;

    for (int i = 0; i < bc->main_num_locals; i++)
        push(vm, T_NUM, 0);
    vm->fp = 0;

    while (!vm->halt) {
        if (vm->arena->oom) { runtime_error(vm, "memoria agotada"); break; }
        uint8_t op;
        int32_t a, b;
        int ta, tb;
        int f;
        switch (op = vm->code[vm->ip++]) {
            case OP_PUSH: push(vm, T_NUM, bc->constants[(int)read_imm16(vm)]); break;
            case OP_PUSH_F: { double d; int ci = (int)read_imm16(vm); memcpy(&d, &bc->constants[ci], sizeof(d)); push_f(vm, d); break; }
            case OP_POP: pop(vm, &ta); break;
            case OP_DUP: if (vm->sp <= 0) runtime_error(vm, "pila vacia"); else push(vm, vm->stack_types[vm->sp-1], vm->stack[vm->sp-1]); break;
            case OP_LOAD: {
                int idx = read_u8(vm);
                int pos = vm->fp + idx;
                if (pos >= vm->sp || pos < 0) { runtime_error(vm, "local no inicializada"); break; }
                push(vm, vm->stack_types[pos], vm->stack[pos]);
                break;
            }
            case OP_LOAD_G: {
                int idx = read_u8(vm);
                if (idx >= vm->sp || idx < 0) { runtime_error(vm, "global no inicializada"); break; }
                push(vm, vm->stack_types[idx], vm->stack[idx]);
                break;
            }
            case OP_STORE: {
                int idx = read_u8(vm);
                a = pop(vm, &ta);
                int pos = vm->fp + idx;
                vm->stack[pos] = a;
                vm->stack_types[pos] = ta;
                if (ta == T_FLOAT) {
                    double d;
                    memcpy(&d, &a, sizeof(d));
                    vm->stack_f[pos] = d;
                } else {
                    vm->stack_f[pos] = (double)a;
                }
                break;
            }
            case OP_STORE_G: {
                int idx = read_u8(vm);
                a = pop(vm, &ta);
                if (idx >= vm->sp || idx < 0) { runtime_error(vm, "slot global invalido"); break; }
                vm->stack[idx] = a;
                vm->stack_types[idx] = ta;
                if (ta == T_FLOAT) {
                    double d;
                    memcpy(&d, &a, sizeof(d));
                    vm->stack_f[idx] = d;
                } else {
                    vm->stack_f[idx] = (double)a;
                }
                break;
            }
            case OP_ADD: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_STR && tb == T_STR) {
                    StrObj *sa = (StrObj*)a, *sb = (StrObj*)b;
                    StrObj *r = make_str(vm, sa->data, sa->len + sb->len);
                    if (r->data) memcpy(r->data + sa->len, sb->data, sb->len);
                    push(vm, T_STR, (int32_t)r);
                } else if (ta == T_FLOAT || tb == T_FLOAT) {
                    push_f(vm, vm->stack_f[vm->sp] + vm->stack_f[vm->sp + 1]);
                } else {
                    push(vm, T_NUM, a + b);
                }
                break;
            }
            case OP_STR_CAT: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta != T_STR || tb != T_STR) { runtime_error(vm, "concatenacion requiere strings"); break; }
                StrObj *sa = (StrObj*)a, *sb = (StrObj*)b;
                StrObj *r = make_str(vm, sa->data, sa->len + sb->len);
                if (r->data) memcpy(r->data + sa->len, sb->data, sb->len);
                push(vm, T_STR, (int32_t)r);
                break;
            }
            case OP_SUB: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_FLOAT || tb == T_FLOAT) push_f(vm, vm->stack_f[vm->sp] - vm->stack_f[vm->sp + 1]);
                else push(vm, T_NUM, a - b);
                break;
            }
            case OP_MUL: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_FLOAT || tb == T_FLOAT) push_f(vm, vm->stack_f[vm->sp] * vm->stack_f[vm->sp + 1]);
                else push(vm, T_NUM, a * b);
                break;
            }
            case OP_DIV: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_FLOAT || tb == T_FLOAT) {
                    double fb = vm->stack_f[vm->sp + 1];
                    if (fb == 0.0) runtime_error(vm, "division por cero");
                    else push_f(vm, vm->stack_f[vm->sp] / fb);
                } else {
                    if (b == 0) runtime_error(vm, "division por cero");
                    else push(vm, T_NUM, a / b);
                }
                break;
            }
            case OP_MOD: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_FLOAT || tb == T_FLOAT) {
                    double fb = vm->stack_f[vm->sp + 1];
                    if (fb == 0.0) runtime_error(vm, "modulo por cero");
                    else push_f(vm, fmod_d(vm->stack_f[vm->sp], fb));
                } else {
                    if (b == 0) runtime_error(vm, "modulo por cero");
                    else push(vm, T_NUM, a % b);
                }
                break;
            }
            case OP_NEG: {
                a = pop(vm, &ta);
                if (ta == T_FLOAT) push_f(vm, -vm->stack_f[vm->sp]);
                else push(vm, T_NUM, -a);
                break;
            }
            case OP_NOT: {
                a = pop(vm, &ta);
                push(vm, T_NUM, vm->stack_f[vm->sp] == 0.0 ? 1 : 0);
                break;
            }
            case OP_EQ: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_STR && tb == T_STR) {
                    StrObj *sa = (StrObj*)a, *sb = (StrObj*)b;
                    int eq = (sa->len == sb->len) && (sa->len == 0 || memcmp(sa->data, sb->data, sa->len) == 0);
                    push(vm, T_NUM, eq);
                } else if (ta == T_FLOAT || tb == T_FLOAT) {
                    push(vm, T_NUM, vm->stack_f[vm->sp] == vm->stack_f[vm->sp + 1] ? 1 : 0);
                } else {
                    push(vm, T_NUM, a == b);
                }
                break;
            }
            case OP_NEQ: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_STR && tb == T_STR) {
                    StrObj *sa = (StrObj*)a, *sb = (StrObj*)b;
                    int eq = (sa->len == sb->len) && (sa->len == 0 || memcmp(sa->data, sb->data, sa->len) == 0);
                    push(vm, T_NUM, !eq);
                } else if (ta == T_FLOAT || tb == T_FLOAT) {
                    push(vm, T_NUM, vm->stack_f[vm->sp] != vm->stack_f[vm->sp + 1] ? 1 : 0);
                } else {
                    push(vm, T_NUM, a != b);
                }
                break;
            }
            case OP_LT: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_FLOAT || tb == T_FLOAT) push(vm, T_NUM, vm->stack_f[vm->sp] < vm->stack_f[vm->sp + 1] ? 1 : 0);
                else push(vm, T_NUM, a < b);
                break;
            }
            case OP_GT: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_FLOAT || tb == T_FLOAT) push(vm, T_NUM, vm->stack_f[vm->sp] > vm->stack_f[vm->sp + 1] ? 1 : 0);
                else push(vm, T_NUM, a > b);
                break;
            }
            case OP_LEQ: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_FLOAT || tb == T_FLOAT) push(vm, T_NUM, vm->stack_f[vm->sp] <= vm->stack_f[vm->sp + 1] ? 1 : 0);
                else push(vm, T_NUM, a <= b);
                break;
            }
            case OP_GEQ: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta == T_FLOAT || tb == T_FLOAT) push(vm, T_NUM, vm->stack_f[vm->sp] >= vm->stack_f[vm->sp + 1] ? 1 : 0);
                else push(vm, T_NUM, a >= b);
                break;
            }
            case OP_AND: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                int truth_a = vm->stack_f[vm->sp] != 0.0;
                int truth_b = vm->stack_f[vm->sp + 1] != 0.0;
                push(vm, T_NUM, truth_a && truth_b);
                break;
            }
            case OP_OR: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                int truth_a = vm->stack_f[vm->sp] != 0.0;
                int truth_b = vm->stack_f[vm->sp + 1] != 0.0;
                push(vm, T_NUM, truth_a || truth_b);
                break;
            }
            case OP_JMP: vm->ip = (int)read_imm16(vm); break;
            case OP_JMP_IF: a = pop(vm, &ta); { int t = (int)read_imm16(vm); if (vm->stack_f[vm->sp] != 0.0) vm->ip = t; } break;
            case OP_JMP_IFN: a = pop(vm, &ta); { int t = (int)read_imm16(vm); if (vm->stack_f[vm->sp] == 0.0) vm->ip = t; } break;
            case OP_CALL: {
                int nargs = read_u8(vm);
                f = (int)read_imm16(vm);
                if (f < 0 || f >= bc->function_count) { runtime_error(vm, "llamada a funcion invalida"); break; }
                Function *fn = &bc->functions[f];
                if (fn->code_len == 0) { runtime_error(vm, "funcion no definida"); break; }
                if (vm->call_sp >= MAX_FUNCTIONS) { runtime_error(vm, "pila de llamadas llena"); break; }
                vm->call_code[vm->call_sp] = vm->code;
                vm->call_ip[vm->call_sp] = vm->ip;
                vm->call_sp++;
                int start = vm->sp - nargs;
                if (start < 0) { runtime_error(vm, "argumentos invalidos"); break; }
                for (int i = nargs; i >= 1; i--) {
                    vm->stack[start + i] = vm->stack[start + i - 1];
                    vm->stack_types[start + i] = vm->stack_types[start + i - 1];
                    vm->stack_f[start + i] = vm->stack_f[start + i - 1];
                }
                vm->stack[start] = vm->fp;
                vm->stack_f[start] = (double)vm->fp;
                vm->fp = start + 1;
                vm->sp = start + 1 + nargs;
                while (vm->sp < start + 1 + fn->num_locals) push(vm, T_NUM, 0);
                vm->code = fn->code;
                vm->ip = 0;
                vm->cur_func = f;
                break;
            }
            case OP_HOST_CALL: {
                int name_idx = (int)read_imm16(vm);
                int argc = read_u8(vm);
                const char *name = strings_get(vm->bc, name_idx);
                HostFn const *found = NULL;
                for (int i = 0; i < vm->host_count; i++) {
                    if (vm->hosts[i].name && strcmp(vm->hosts[i].name, name) == 0) {
                        found = &vm->hosts[i];
                        break;
                    }
                }
                if (!found) {
                    for (int i = 0; i < INTERNAL_HOST_COUNT; i++) {
                        if (strcmp(INTERNAL_HOSTS[i].name, name) == 0) {
                            found = &INTERNAL_HOSTS[i];
                            break;
                        }
                    }
                }
                if (!found) {
                    runtime_error(vm, "host-funcion no registrada");
                    for (int i = 0; i < argc; i++) pop(vm, &ta);
                    push(vm, T_NUM, 0);
                    break;
                }
                if (argc > MAX_FUNC_PARAMS) { runtime_error(vm, "demasiados argumentos host"); break; }
                if (argc > 0 && vm->sp < argc) { runtime_error(vm, "argumentos invalidos"); break; }
                int base = vm->sp - argc;
                int32_t hargs[MAX_FUNC_PARAMS];
                int htypes[MAX_FUNC_PARAMS];
                for (int i = 0; i < argc; i++) {
                    hargs[i] = vm->stack[base + i];
                    htypes[i] = vm->stack_types[base + i];
                }
                vm->sp = base;
                found->fn(vm, argc, hargs, htypes);
                if (vm->halt) break;
                if (vm->sp == base) push(vm, T_NUM, 0);
                break;
            }
            case OP_RET: {
                a = pop(vm, &ta);
                int guard = vm->fp - 1;
                int new_fp = (int)vm->stack[guard];
                vm->sp = guard;
                vm->fp = new_fp;
                if (vm->call_sp <= 0) { runtime_error(vm, "return sin llamada"); break; }
                vm->call_sp--;
                vm->code = vm->call_code[vm->call_sp];
                vm->ip = vm->call_ip[vm->call_sp];
                push(vm, ta, a);
                break;
            }
            case OP_PRINT: {
                a = pop(vm, &ta);
                if (ta == T_STR) { 
                    StrObj *s = (StrObj*)a; 
                    printf("%s", s->data);
                }
                else if (ta == T_FLOAT) printf("%d", (int)vm->stack_f[vm->sp]);
                else printf("%ld", (long)a);
                //fflush(stdout);
                break;
            }
            case OP_PRINTLN: {
                a = pop(vm, &ta);
                if (ta == T_STR) { 
                    StrObj *s = (StrObj*)a; 
                    printf("%s", s->data);
                }
                else if (ta == T_FLOAT) printf("%d", (int)vm->stack_f[vm->sp]);
                else printf("%ld", (long)a);
                printf("\n"); //fflush(stdout);
                break;
            }
            case OP_NEWLINE: printf("\n");  break;
            case OP_STR_PUSH: {
                int idx = (int)read_imm16(vm);
                const char *s = strings_get(bc, idx);
                push(vm, T_STR, (int32_t)make_str(vm, s, (int)strlen(s)));
                break;
            }
            case OP_LEN: {
                a = pop(vm, &ta);
                if (ta == T_STR) push(vm, T_NUM, ((StrObj*)a)->len);
                else if (ta == T_ARR) push(vm, T_NUM, ((ArrObj*)a)->len);
                else runtime_error(vm, "len requiere string o array");
                break;
            }
            case OP_STR_GET: {
                b = pop(vm, &tb); a = pop(vm, &ta);
                if (ta != T_STR) { runtime_error(vm, "indexado requiere string"); break; }
                StrObj *s = (StrObj*)a;
                if (b < 0 || b >= s->len) { runtime_error(vm, "indice fuera de rango"); break; }
                push(vm, T_NUM, (unsigned char)s->data[b]);
                break;
            }
            case OP_ARRAY_CREATE: {
                int n = read_u8(vm);
                ArrObj *arr = make_arr(vm, n);
                if (arr->data && arr->types) {
                    for (int i = n - 1; i >= 0; i--) {
                        double fv = pop_f(vm, &ta);
                        arr->data[i] = (ta == T_FLOAT) ? dbl_bits(fv) : (int32_t)fv;
                        arr->types[i] = ta;
                    }
                } else {
                    for (int i = 0; i < n; i++) pop(vm, &ta);
                }
                push(vm, T_ARR, (int32_t)arr);
                break;
            }
            case OP_ARRAY_GET: {
                int idx = read_u8(vm);
                int ix = (int)pop(vm, &ta);
                int pos = vm->fp + idx;
                int t_val = vm->stack_types[pos];
                if (t_val == T_ARR) {
                    ArrObj *arr = (ArrObj*)vm->stack[pos];
                    if (ix < 0 || ix >= arr->len) { runtime_error(vm, "indice fuera de rango"); break; }
                    push(vm, arr->types[ix], arr->data[ix]);
                } else if (t_val == T_STR) {
                    StrObj *s = (StrObj*)vm->stack[pos];
                    if (ix < 0 || ix >= s->len) { runtime_error(vm, "indice fuera de rango"); break; }
                    push(vm, T_NUM, (unsigned char)s->data[ix]);
                } else {
                    runtime_error(vm, "indexado requiere array o string");
                }
                break;
            }
            case OP_ARRAY_GET_S: {
                int ix = (int)pop(vm, &tb);
                a = pop(vm, &ta);
                if (ta == T_ARR) {
                    ArrObj *arr = (ArrObj*)a;
                    if (ix < 0 || ix >= arr->len) { runtime_error(vm, "indice fuera de rango"); break; }
                    push(vm, arr->types[ix], arr->data[ix]);
                } else if (ta == T_STR) {
                    StrObj *s = (StrObj*)a;
                    if (ix < 0 || ix >= s->len) { runtime_error(vm, "indice fuera de rango"); break; }
                    push(vm, T_NUM, (unsigned char)s->data[ix]);
                } else {
                    runtime_error(vm, "indexado requiere array o string");
                }
                break;
            }
            case OP_ARRAY_SET: {
                int idx = read_u8(vm);
                double fv = pop_f(vm, &ta);
                int ix = (int)pop(vm, &tb);
                int pos = vm->fp + idx;
                if (vm->stack_types[pos] != T_ARR) { runtime_error(vm, "indexado requiere array"); break; }
                ArrObj *arr = (ArrObj*)vm->stack[pos];
                if (ix < 0 || ix > arr->len) { runtime_error(vm, "indice fuera de rango"); break; }
                if (ix == arr->len) {
                    arr = arr_grow(vm, arr, arr->len + 1);
                    if (!arr) break;
                    vm->stack[pos] = (int32_t)arr;
                    arr->len++;
                }
                arr->data[ix] = (ta == T_FLOAT) ? dbl_bits(fv) : (int32_t)fv;
                arr->types[ix] = ta;
                push(vm, T_NUM, 0);
                break;
            }
            case OP_ARRAY_SET_G: {
                int idx = read_u8(vm);
                double fv = pop_f(vm, &ta);
                int ix = (int)pop(vm, &tb);
                if (idx >= vm->sp || idx < 0) { runtime_error(vm, "slot global invalido"); break; }
                if (vm->stack_types[idx] != T_ARR) { runtime_error(vm, "indexado requiere array"); break; }
                ArrObj *arr = (ArrObj*)vm->stack[idx];
                if (ix < 0 || ix > arr->len) { runtime_error(vm, "indice fuera de rango"); break; }
                if (ix == arr->len) {
                    arr = arr_grow(vm, arr, arr->len + 1);
                    if (!arr) break;
                    vm->stack[idx] = (int32_t)arr;
                    arr->len++;
                }
                arr->data[ix] = (ta == T_FLOAT) ? dbl_bits(fv) : (int32_t)fv;
                arr->types[ix] = ta;
                push(vm, T_NUM, 0);
                break;
            }
            case OP_ARRAY_LEN: {
                a = pop(vm, &ta);
                if (ta != T_ARR) { runtime_error(vm, "len requiere array"); break; }
                push(vm, T_NUM, ((ArrObj*)a)->len);
                break;
            }
            case OP_NOP: break;
            case OP_HALT: vm->halt = 1; break;
            default:
                fprintf(stderr, "Opcode desconocido: 0x%02X\n", op);
                vm->halt = 1;
        }
    }

    bool ok = (vm->ip != -1);
    arena_free(&arena);
    tvm_free(vm);
    return ok;
}

bool vm_run_args(Bytecode *bc, const HostFn *hosts, int host_count,
                 int argc, const char **argv) {
    return vm_run_core(bc, hosts, host_count, argc, argv);
}
