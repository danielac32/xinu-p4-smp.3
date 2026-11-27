#include "bytecode.h"
#include "strings_tinyvm.h"
#include <stdio.h>
#include <device.h>
#include <string.h>
#include <fat_filelib.h>

/* Mezclar fl_fputc/fl_fgetc con fwrite/fread desalinea la FAT de Xinu:
 * todas las primitivas de aqui usan fwrite/fread sobre el mismo FILE. */
static void write_u8(FILE *f, uint8_t v)
{
    fwrite(&v, 1, 1, f);
}

static void write_u16(FILE *f, uint16_t v)
{
    uint8_t b[2] = { (uint8_t)(v & 0xFF), (uint8_t)(v >> 8) };
    fwrite(b, 1, 2, f);
}

static void write_u32(FILE *f, uint32_t v)
{
    uint8_t b[4] = { (uint8_t)(v), (uint8_t)(v >> 8),
                     (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    fwrite(b, 1, 4, f);
}

static uint8_t read_u8(FILE *f)
{
    uint8_t b = 0;
    if (fread(&b, 1, 1, f) != 1) return 0;
    return b;
}

static uint16_t read_u16(FILE *f)
{
    uint8_t b[2] = {0, 0};
    if (fread(b, 1, 2, f) != 2) return 0;
    return (uint16_t)(b[0] | ((uint16_t)b[1] << 8));
}

static uint32_t read_u32(FILE *f)
{
    uint8_t b[4] = {0, 0, 0, 0};
    if (fread(b, 1, 4, f) != 4) return 0;
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
           ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

bool bytecode_save(const char *path, Bytecode *bc) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "No se pudo crear %s\n", path); return false; }
    fwrite(TINYVM_MAGIC, 1, 4, f);
    write_u16(f, TINYVM_VERSION_MAJOR);
    write_u16(f, TINYVM_VERSION_MINOR);
    write_u16(f, (uint16_t)bc->constant_count);
    write_u16(f, (uint16_t)bc->string_count);
    write_u16(f, (uint16_t)bc->function_count);
    write_u16(f, (uint16_t)bc->main_num_locals);
    write_u32(f, (uint32_t)bc->main_code_len);
    for (int i = 0; i < bc->constant_count; i++) {
        int32_t v = bc->constants[i];
        fwrite(&v, sizeof(v), 1, f);
    }
    for (int i = 0; i < bc->string_count; i++) {
        const char *s = strings_get(bc, i);
        int len = (int)strlen(s);
        write_u16(f, (uint16_t)len);
        fwrite(s, 1, len, f);
    }
    for (int i = 0; i < bc->function_count; i++) {
        Function *fn = &bc->functions[i];
        write_u16(f, (uint16_t)i);
        write_u8(f, (uint8_t)fn->num_params);
        write_u8(f, (uint8_t)fn->num_locals);
        write_u32(f, (uint32_t)fn->code_len);
        fwrite(fn->code, 1, fn->code_len, f);
    }
    fwrite(bc->main_code, 1, bc->main_code_len, f);
    fclose(f);
    return true;
}

bool bytecode_load(const char *path, Bytecode *bc) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char magic[4];
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, TINYVM_MAGIC, 4) != 0) {
        fclose(f); return false;
    }
    uint16_t major = read_u16(f), minor = read_u16(f);
    (void)major; (void)minor;
    strings_init(bc);
    bc->constant_count = read_u16(f);
    bc->string_count = read_u16(f);
    bc->function_count = read_u16(f);
    bc->main_num_locals = read_u16(f);
    bc->main_code_len = (int)read_u32(f);
    int n_constants = bc->constant_count;
    int n_strings = bc->string_count;
    int n_funcs = bc->function_count;
    bc->string_count = 0;
    for (int i = 0; i < n_constants; i++) {
        /* fl_fread ignora el argumento `size': siempre pedir bytes con size=1. */
        if (fread(&bc->constants[i], 1, sizeof(int32_t), f) != sizeof(int32_t)) {
            fclose(f); return false;
        }
    }
    for (int i = 0; i < n_strings; i++) {
        int len = read_u16(f);
        char buf[MAX_LINE_LEN];
        if (len > 0 && (int)fread(buf, 1, len, f) != len) {
            fclose(f); return false;
        }
        strings_add(bc, buf, len);
    }
    for (int i = 0; i < n_funcs; i++) {
        read_u16(f);
        Function *fn = &bc->functions[i];
        fn->num_params = read_u8(f);
        fn->num_locals = read_u8(f);
        fn->code_len = (int)read_u32(f);
        if (fn->code_len > 0 &&
            (int)fread(fn->code, 1, fn->code_len, f) != fn->code_len) {
            fclose(f); return false;
        }
    }
    if ((int)fread(bc->main_code, 1, bc->main_code_len, f) != bc->main_code_len) {
        fclose(f); return false;
    }
    fclose(f);
    return true;
}
