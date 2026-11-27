#include <fat_filelib.h>
#include "tinyvm_mem.h"
#include "compiler.h"
#include "../lib/bytecode.h"
#include <stdio.h>
#include <stdlib.h>
#include "../lib/strings_tinyvm.h"
#include <string.h>


static const char *DIR_BC = "/";

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = tvm_malloc(size + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, size, f);
    buf[got] = '\0';
    fclose(f);
    return buf;
}

static Bytecode *new_bytecode(void) {
    return tvm_calloc(1, sizeof(Bytecode));
}

static void free_bytecode(Bytecode *bc) {
    strings_free(bc);
    tvm_free(bc);
}

static void strip_ext(char *out, size_t n, const char *path) {
    const char *slash = strrchr(path, '/');
    const char *base = slash ? slash + 1 : path;
    snprintf(out, n, "%s", base);
    char *dot = strrchr(out, '.');
    if (dot) *dot = '\0';
}

static void usage(const char *prog) {
    printf("Uso: %s <entrada.tvm> [-o salida.bc]\n", prog);
    printf("  Si no se da -o, el .bc se guarda como %s<base>.bc\n", DIR_BC);
    printf("  %s version              Muestra version\n", prog);
}

int main_compiler(int argc, char **argv) {
    if (argc < 2) { usage(argv[0]); return 1; }

    if (strcmp(argv[1], "version") == 0 || strcmp(argv[1], "-v") == 0) {
        printf("TinyVM compilador %d.%d\n", TINYVM_VERSION_MAJOR, TINYVM_VERSION_MINOR);
        return 0;
    }

    const char *in = NULL;
    const char *out = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) out = argv[++i];
        else if (!in) in = argv[i];
    }
    if (!in) { usage(argv[0]); return 1; }

    char *src = read_file(in);
    if (!src) { fprintf(stderr, "No se pudo leer %s\n", in); return 1; }

    Bytecode *bc = new_bytecode();
    bool cc = compile_source(src, bc);
    if (!cc) { tvm_free(src); free_bytecode(bc); return 1; }

    static char outbuf[600];
    if (!out) {
        static char base[512];
        strip_ext(base, sizeof(base), in);
        snprintf(outbuf, sizeof(outbuf), "%s%s.bc", DIR_BC, base);
        out = outbuf;
    }

    bool ok = bytecode_save(out, bc);
    if (ok) printf("Compilado: %s -> %s\n", in, out);

    tvm_free(src);
    free_bytecode(bc);
    return ok ? 0 : 1;
}
