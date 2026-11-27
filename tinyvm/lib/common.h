#ifndef TINYVM_COMMON_H
#define TINYVM_COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define TINYVM_VERSION_MAJOR 1
#define TINYVM_VERSION_MINOR 0
#define TINYVM_MAGIC "TVM1"

#define MAX_STACK 1024
#define MAX_LOCALS 64
#define MAX_FUNCTIONS 24
#define MAX_CONSTANTS 512
#define MAX_STRINGS 128
#define MAX_CODE 2048
#define MAX_FUNC_PARAMS 8
#define MAX_NESTING 16
#define MAX_LINE_LEN 256/2
#define MAX_ARRAY_LEN 1024/2
#define MAX_STR_SIZE 4096/2
#define MAX_MEMORY (50 * 1024)

typedef enum {
    OP_PUSH = 0x01,
    OP_POP,
    OP_DUP,
    OP_LOAD,
    OP_STORE,
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_MOD,
    OP_NEG,
    OP_NOT,
    OP_EQ,
    OP_NEQ,
    OP_LT,
    OP_GT,
    OP_LEQ,
    OP_GEQ,
    OP_AND,
    OP_OR,
    OP_JMP,
    OP_JMP_IF,
    OP_JMP_IFN,
    OP_CALL,
    OP_HOST_CALL,
    OP_RET,
    OP_PRINT,
    OP_PRINTLN,
    OP_NEWLINE,
    OP_STR_PUSH,
    OP_STR_CAT,
    OP_STR_LEN,
    OP_STR_GET,
    OP_ARRAY_CREATE,
    OP_ARRAY_GET,
    OP_ARRAY_SET,
    OP_ARRAY_LEN,
    OP_LEN,
    OP_PUSH_F,
    OP_ARRAY_GET_S,
    OP_ARRAY_SET_G,
    OP_STORE_G,        
    OP_LOAD_G,         
    OP_NOP = 0xFE,
    OP_HALT = 0xFF,
} Opcode;

typedef enum {
    TOK_ERROR = 0,
    TOK_EOF,
    TOK_NUMBER,
    TOK_STRING,
    TOK_IDENT,
    TOK_VAR,
    TOK_FUNC,
    TOK_RETURN,
    TOK_IF,
    TOK_ELSE,
    TOK_ELSEIF,
    TOK_WHILE,
    TOK_FOR,
    TOK_BREAK,
    TOK_CONTINUE,
    TOK_PRINT,
    TOK_HOSTCALL,
    TOK_LEN,
    TOK_TRUE,
    TOK_FALSE,
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_PERCENT,
    TOK_ASSIGN,
    TOK_EQ,
    TOK_NEQ,
    TOK_LT,
    TOK_GT,
    TOK_LEQ,
    TOK_GEQ,
    TOK_AND,
    TOK_OR,
    TOK_NOT,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_LBRACKET,
    TOK_RBRACKET,
    TOK_COMMA,
    TOK_SEMICOLON,
    TOK_COLON,
    TOK_DOT,
} TokenType;

typedef struct {
    TokenType type;
    const char *start;
    int length;
    int line;
    char str[MAX_LINE_LEN];
    int str_len;
    bool is_float;
    union {
        int32_t number;
        int string_idx;
        double number_f;
    } value;
} Token;

typedef struct {
    const char *source;
    const char *current;
    int line;
    Token current_token;
    Token peek_token;
    bool has_peek;
} Lexer;

typedef struct {
    int string_idx;
    int num_params;
    int num_locals;
    int arity;
    uint8_t code[MAX_CODE];
    int code_len;
} Function;

typedef struct {
    char *strings[MAX_STRINGS];
    int string_count;

    int32_t constants[MAX_CONSTANTS];
    int constant_count;

    Function functions[MAX_FUNCTIONS];
    int function_count;

    uint8_t main_code[MAX_CODE];
    int main_code_len;
    int main_num_locals;
} Bytecode;

typedef struct ArenaBlock ArenaBlock;
struct ArenaBlock {
    ArenaBlock *next;
    size_t size;
    size_t used;
    uint8_t data[];
};

typedef struct {
    ArenaBlock *head;
    ArenaBlock *tail;
    size_t total_used;
    bool oom;
} Arena;

typedef struct VM VM;

typedef struct {
    int len;
    char *data;
} StrObj;

typedef struct {
    int32_t len;
    int32_t capacity;
    int32_t *data;
    int *types;
} ArrObj;

#define T_NUM 0
#define T_STR 1
#define T_ARR 2
#define T_FLOAT 3

/*
 * Host-function para FFI: un script llama `hostcall("nombre", args...)`.
 * `fn` recibe la VM (para asignar objetos en su arena) y sus argumentos.
 * Debe devolver su resultado empujandolo con vm_push(). Si no produce valor,
 * empuja 0 (T_NUM).
 */
typedef void (*HostFnImpl)(VM *vm, int argc, const int32_t *args, const int *types);

typedef struct {
    const char *name;
    HostFnImpl fn;
} HostFn;

struct VM {
    Bytecode *bc;
    Arena *arena;
    int halt;
    int32_t stack[MAX_STACK];
    int stack_types[MAX_STACK];
    double stack_f[MAX_STACK];
    int sp;
    int fp;
    const uint8_t *code;
    int ip;
    const uint8_t *call_code[MAX_FUNCTIONS];
    int call_ip[MAX_FUNCTIONS];
    int call_sp;
    int cur_func;
    const HostFn *hosts;
    int host_count;
int script_argc;
    const char **script_argv;
    StrObj empty_str;
    ArrObj empty_arr;
};

#define TAG_STRING 0x1
#define TAG_ARRAY  0x2

#endif
