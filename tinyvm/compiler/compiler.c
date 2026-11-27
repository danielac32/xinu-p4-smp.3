#include "tinyvm_mem.h"
#include "compiler.h"
#include "lexer.h"
#include "natives.h"
#include <stdlib.h>
#include <stdio.h>
#include "../lib/strings_tinyvm.h"
#include <string.h>

typedef enum {
    LOCAL_VAR,
    LOCAL_FUNC,
    LOCAL_PARAM,
} LocalKind;

typedef struct {
    const char *name;
    int length;
    LocalKind kind;
} Local;

typedef struct {
    int continue_target;
    int brk_start;
    int cont_start;
} LoopCtx;

typedef struct {
    Lexer lexer;
    Bytecode *bc;
    uint8_t *code;
    uint8_t func_buf[MAX_CODE];
    int code_len;
    int current_scope;
    Local locals[MAX_LOCALS];
    Local saved_locals[MAX_LOCALS];
    int local_count;
    int saved_local_count;
    char func_names[MAX_FUNCTIONS][MAX_LINE_LEN];
    int func_name_len[MAX_FUNCTIONS];
    int func_name_count;
    int errors;
    const char *current_func;
    LoopCtx loops[MAX_NESTING];
    int loop_depth;
    int brk_slots[MAX_CODE / 3];
    int brk_slot_count;
    int cont_slots[MAX_CODE / 3];
    int cont_slot_count;
} Compiler;

static Compiler *g_c = NULL;

static void emit_writer(Compiler *c, uint8_t byte) {
    c->code[c->code_len++] = byte;
}

static void emit(Compiler *c, Opcode op) {
    emit_writer(c, (uint8_t)op);
}

static uint8_t *emit_reserve(Compiler *c, int n) {
    uint8_t *slot = &c->code[c->code_len];
    c->code_len += n;
    return slot;
}

static void emit_imm16(Compiler *c, uint16_t val) {
    c->code[c->code_len++] = val & 0xFF;
    c->code[c->code_len++] = (val >> 8) & 0xFF;
}

static void emit_imm8(Compiler *c, uint8_t val) {
    c->code[c->code_len++] = val;
}

static void patch_16(uint8_t *slot, uint16_t val) {
    slot[0] = val & 0xFF;
    slot[1] = (val >> 8) & 0xFF;
}

static bool current_matches(Compiler *c, TokenType type) {
    return lexer_peek(&c->lexer).type == type;
}

static Token advance(Compiler *c) {
    return lexer_next(&c->lexer);
}

static bool match(Compiler *c, TokenType type) {
    if (current_matches(c, type)) {
        advance(c);
        return true;
    }
    return false;
}

static Token consume(Compiler *c, TokenType type, const char *context) {
    if (current_matches(c, type)) return advance(c);
    fprintf(stderr, "Error en linea %d: %s - se esperaba '%s'\n",
            lexer_peek(&c->lexer).line, context, token_type_name(type));
    c->errors++;
    Token t; t.type = TOK_ERROR; t.line = lexer_peek(&c->lexer).line;
    return t;
}

static int32_t add_constant(Compiler *c, int32_t value) {
    for (int i = 0; i < c->bc->constant_count; i++) {
        if (c->bc->constants[i] == value) return i;
    }
    if (c->bc->constant_count >= MAX_CONSTANTS) {
        fprintf(stderr, "Error: pool de constantes lleno\n");
        c->errors++;
        return 0;
    }
    int idx = c->bc->constant_count++;
    c->bc->constants[idx] = value;
    return idx;
}

static int add_constant_f(Compiler *c, double value) {
    for (int i = 0; i < c->bc->constant_count; i++) {
        double d;
        memcpy(&d, &c->bc->constants[i], sizeof(d));
        if (d == value) return i;
    }
    if (c->bc->constant_count >= MAX_CONSTANTS) {
        fprintf(stderr, "Error: pool de constantes lleno\n");
        c->errors++;
        return 0;
    }
    int idx = c->bc->constant_count++;
    memcpy(&c->bc->constants[idx], &value, sizeof(value));
    return idx;
}

static int add_string_const(Compiler *c, const char *str, int len) {
    for (int i = 0; i < c->bc->string_count; i++) {
        const char *s = strings_get(c->bc, i);
        if ((int)strlen(s) == len && strncmp(s, str, len) == 0) return i;
    }
    int idx = strings_add(c->bc, str, len);
    if (idx < 0) c->errors++;
    return idx;
}

static int find_local(Compiler *c, const char *name, int length) {
    for (int i = c->local_count - 1; i >= 0; i--) {
        if (c->locals[i].length == length &&
            strncmp(c->locals[i].name, name, length) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_global(Compiler *c, const char *name, int length) {
    for (int i = 0; i < c->saved_local_count; i++) {
        if (c->saved_locals[i].length == length &&
            strncmp(c->saved_locals[i].name, name, length) == 0) {
            return i;
        }
    }
    return -1;
}

static int add_local(Compiler *c, const char *name, int length, LocalKind kind) {
    if (c->local_count >= MAX_LOCALS) {
        fprintf(stderr, "Error: demasiadas variables locales\n");
        c->errors++;
        return -1;
    }
    int idx = c->local_count++;
    c->locals[idx].name = name;
    c->locals[idx].length = length;
    c->locals[idx].kind = kind;
    return idx;
}

static int declare_func(Compiler *c, const char *name, int length) {
    int idx = -1;
    for (int i = 0; i < c->bc->function_count; i++) {
        if (c->func_name_len[i] == length &&
            strncmp(c->func_names[i], name, length) == 0) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        if (c->bc->function_count >= MAX_FUNCTIONS) {
            fprintf(stderr, "Error: demasiadas funciones\n");
            c->errors++;
            return -1;
        }
        idx = c->bc->function_count++;
        memcpy(c->func_names[idx], name, length);
        c->func_names[idx][length] = '\0';
        c->func_name_len[idx] = length;
        c->bc->functions[idx].arity = -1;
    }
    return idx;
}

typedef enum {
    PREC_NONE,
    PREC_OR,
    PREC_AND,
    PREC_EQUALITY,
    PREC_COMPARISON,
    PREC_TERM,
    PREC_FACTOR,
    PREC_UNARY,
    PREC_PRIMARY,
} Precedence;

static Precedence binop_precedence(TokenType t) {
    switch (t) {
        case TOK_OR: return PREC_OR;
        case TOK_AND: return PREC_AND;
        case TOK_EQ: case TOK_NEQ: return PREC_EQUALITY;
        case TOK_LT: case TOK_GT: case TOK_LEQ: case TOK_GEQ: return PREC_COMPARISON;
        case TOK_PLUS: case TOK_MINUS: return PREC_TERM;
        case TOK_STAR: case TOK_SLASH: case TOK_PERCENT: return PREC_FACTOR;
        default: return PREC_NONE;
    }
}

static Opcode binop_opcode(TokenType t) {
    switch (t) {
        case TOK_OR: return OP_OR;
        case TOK_AND: return OP_AND;
        case TOK_EQ: return OP_EQ;
        case TOK_NEQ: return OP_NEQ;
        case TOK_LT: return OP_LT;
        case TOK_GT: return OP_GT;
        case TOK_LEQ: return OP_LEQ;
        case TOK_GEQ: return OP_GEQ;
        case TOK_PLUS: return OP_ADD;
        case TOK_MINUS: return OP_SUB;
        case TOK_STAR: return OP_MUL;
        case TOK_SLASH: return OP_DIV;
        case TOK_PERCENT: return OP_MOD;
        default: return OP_NOP;
    }
}

static void compile_expr_prec(Compiler *c, Precedence min_prec);
static void compile_expr(Compiler *c);

static void compile_statement(Compiler *c);

static void compile_var_decl(Compiler *c) {
    advance(c);
    Token name = consume(c, TOK_IDENT, "esperaba nombre de variable");
    if (name.type == TOK_ERROR) return;
    if (find_local(c, name.start, name.length) >= 0) {
        fprintf(stderr, "Error en linea %d: la variable ya existe\n", name.line);
        c->errors++;
    }
    int idx = add_local(c, name.start, name.length, LOCAL_VAR);
    if (idx < 0) return;

    if (match(c, TOK_ASSIGN)) {
        compile_expr(c);
    } else {
        emit(c, OP_PUSH);
        emit_imm16(c, (uint16_t)add_constant(c, 0));
    }
    emit(c, OP_STORE);
    emit_imm8(c, (uint8_t)idx);
}

static void compile_print(Compiler *c) {
    advance(c);
    for (;;) {
        compile_expr(c);
        emit(c, OP_PRINT);
        if (!match(c, TOK_COMMA)) break;
    }
    emit(c, OP_NEWLINE);
}

static void compile_if(Compiler *c, int depth) {
    advance(c);
    compile_expr(c);
    consume(c, TOK_LBRACE, "esperaba '{' para bloque if");
    emit(c, OP_JMP_IFN);
    uint8_t *else_jump = emit_reserve(c, 2);

    while (!current_matches(c, TOK_RBRACE) && !current_matches(c, TOK_EOF)) {
        compile_statement(c);
    }
    consume(c, TOK_RBRACE, "esperaba '}' al cerrar bloque if");

    if (current_matches(c, TOK_ELSEIF)) {
        uint8_t *end_jump;
        emit(c, OP_JMP);
        end_jump = emit_reserve(c, 2);
        patch_16(else_jump, c->code_len);
        compile_if(c, depth + 1);
        patch_16(end_jump, c->code_len);
    } else if (current_matches(c, TOK_ELSE)) {
        uint8_t *jmp;
        advance(c);
        emit(c, OP_JMP);
        jmp = emit_reserve(c, 2);
        patch_16(else_jump, c->code_len);
        if (current_matches(c, TOK_IF)) {
            compile_if(c, depth + 1);
        } else {
            consume(c, TOK_LBRACE, "esperaba '{' para bloque else");
            while (!current_matches(c, TOK_RBRACE) && !current_matches(c, TOK_EOF)) {
                compile_statement(c);
            }
            consume(c, TOK_RBRACE, "esperaba '}' al cerrar bloque else");
        }
        patch_16(jmp, c->code_len);
    } else {
        patch_16(else_jump, c->code_len);
    }
}

static void compile_while(Compiler *c) {
    advance(c);
    if (c->loop_depth >= MAX_NESTING) {
        fprintf(stderr, "Error en linea %d: demasiados bucles anidados\n", lexer_peek(&c->lexer).line);
        c->errors++;
        return;
    }
    LoopCtx *L = &c->loops[c->loop_depth++];
    L->continue_target = -1;
    L->brk_start = c->brk_slot_count;
    L->cont_start = c->cont_slot_count;

    uint16_t loop_start = c->code_len;
    compile_expr(c);
    emit(c, OP_JMP_IFN);
    uint8_t *exit_jump = emit_reserve(c, 2);

    consume(c, TOK_LBRACE, "esperaba '{' para bloque while");
    while (!current_matches(c, TOK_RBRACE) && !current_matches(c, TOK_EOF)) {
        compile_statement(c);
    }
    consume(c, TOK_RBRACE, "esperaba '}' al cerrar bloque while");
    emit(c, OP_JMP);
    emit_imm16(c, loop_start);
    uint16_t exit = (uint16_t)c->code_len;
    patch_16(exit_jump, exit);
    L->continue_target = loop_start;
    for (int i = L->brk_start; i < c->brk_slot_count; i++) patch_16(&c->code[c->brk_slots[i]], exit);
    for (int i = L->cont_start; i < c->cont_slot_count; i++) patch_16(&c->code[c->cont_slots[i]], loop_start);
    c->loop_depth--;
}

static void compile_loop_ctl(Compiler *c, bool is_continue) {
    Token t = advance(c);
    if (c->loop_depth <= 0) {
        fprintf(stderr, "Error en linea %d: '%s' fuera de un bucle\n",
                t.line, is_continue ? "continue" : "break");
        c->errors++;
        return;
    }
    emit(c, OP_JMP);
    uint16_t slot = (uint16_t)c->code_len;
    emit_imm16(c, 0);
    if (is_continue) {
        c->cont_slots[c->cont_slot_count++] = slot;
    } else {
        c->brk_slots[c->brk_slot_count++] = slot;
    }
}

static void compile_for(Compiler *c) {
    advance(c);
    Token name = consume(c, TOK_IDENT, "esperaba variable de for");
    if (name.type == TOK_ERROR) return;
    int idx = add_local(c, name.start, name.length, LOCAL_VAR);
    consume(c, TOK_ASSIGN, "esperaba '=' en for");
    compile_expr(c);
    emit(c, OP_STORE);
    emit_imm8(c, (uint8_t)idx);
    consume(c, TOK_COLON, "esperaba ':' en for");

    int end_loc = add_local(c, "$fin", 4, LOCAL_VAR);
    if (end_loc < 0) return;
    compile_expr(c);
    emit(c, OP_STORE);
    emit_imm8(c, (uint8_t)end_loc);

    int32_t step = 1;
    bool descending = false;
    bool auto_step = false;
    if (match(c, TOK_COLON)) {
        bool neg = match(c, TOK_MINUS);
        Token st = consume(c, TOK_NUMBER, "esperaba paso (numero entero) en for");
        if (st.type == TOK_ERROR) return;
        if (st.is_float) {
            fprintf(stderr, "Error en linea %d: el paso del for debe ser un entero\n", st.line);
            c->errors++;
            emit(c, OP_PUSH);
            emit_imm16(c, (uint16_t)add_constant(c, 0));
            return;
        }
        step = neg ? -st.value.number : st.value.number;
        if (step == 0) {
            fprintf(stderr, "Error en linea %d: el paso del for no puede ser 0\n", st.line);
            c->errors++;
            emit(c, OP_PUSH);
            emit_imm16(c, (uint16_t)add_constant(c, 0));
            return;
        }
        descending = step < 0;
    } else {
        auto_step = true;
    }

    int paso_loc = -1;
    if (auto_step) {
        paso_loc = add_local(c, "$paso", 5, LOCAL_VAR);
        if (paso_loc < 0) return;
        emit(c, OP_LOAD);
        emit_imm8(c, (uint8_t)idx);
        emit(c, OP_LOAD);
        emit_imm8(c, (uint8_t)end_loc);
        emit(c, OP_LT);
        emit(c, OP_PUSH);
        emit_imm16(c, (uint16_t)add_constant(c, 2));
        emit(c, OP_MUL);
        emit(c, OP_PUSH);
        emit_imm16(c, (uint16_t)add_constant(c, 1));
        emit(c, OP_SUB);
        emit(c, OP_STORE);
        emit_imm8(c, (uint8_t)paso_loc);
    }

    if (c->loop_depth >= MAX_NESTING) {
        fprintf(stderr, "Error en linea %d: demasiados bucles anidados\n", lexer_peek(&c->lexer).line);
        c->errors++;
        return;
    }
    LoopCtx *L = &c->loops[c->loop_depth++];
    L->continue_target = -1;
    L->brk_start = c->brk_slot_count;
    L->cont_start = c->cont_slot_count;

    uint16_t cond_start = c->code_len;
    if (auto_step) {
        emit(c, OP_LOAD);
        emit_imm8(c, (uint8_t)idx);
        emit(c, OP_LOAD);
        emit_imm8(c, (uint8_t)end_loc);
        emit(c, OP_SUB);
        emit(c, OP_LOAD);
        emit_imm8(c, (uint8_t)paso_loc);
        emit(c, OP_MUL);
        emit(c, OP_PUSH);
        emit_imm16(c, (uint16_t)add_constant(c, 0));
        emit(c, OP_LT);
    } else {
        emit(c, OP_LOAD);
        emit_imm8(c, (uint8_t)idx);
        emit(c, OP_LOAD);
        emit_imm8(c, (uint8_t)end_loc);
        emit(c, descending ? OP_GT : OP_LT);
    }
    emit(c, OP_JMP_IFN);
    uint8_t *exit_jump = emit_reserve(c, 2);

    consume(c, TOK_LBRACE, "esperaba '{' para bloque for");
    while (!current_matches(c, TOK_RBRACE) && !current_matches(c, TOK_EOF)) {
        compile_statement(c);
    }
    consume(c, TOK_RBRACE, "esperaba '}' al cerrar bloque for");

    L->continue_target = c->code_len;
    emit(c, OP_LOAD);
    emit_imm8(c, (uint8_t)idx);
    if (auto_step) {
        emit(c, OP_LOAD);
        emit_imm8(c, (uint8_t)paso_loc);
        emit(c, OP_ADD);
    } else {
        emit(c, OP_PUSH);
        emit_imm16(c, (uint16_t)add_constant(c, step));
        emit(c, OP_ADD);
    }
    emit(c, OP_STORE);
    emit_imm8(c, (uint8_t)idx);
    emit(c, OP_JMP);
    emit_imm16(c, cond_start);
    uint16_t exit = (uint16_t)c->code_len;
    patch_16(exit_jump, exit);
    for (int i = L->brk_start; i < c->brk_slot_count; i++) patch_16(&c->code[c->brk_slots[i]], exit);
    for (int i = L->cont_start; i < c->cont_slot_count; i++) patch_16(&c->code[c->cont_slots[i]], L->continue_target);
    c->loop_depth--;
}

static void compile_return_statement(Compiler *c) {
    if (c->current_func == NULL) {
        fprintf(stderr, "Error: 'return' fuera de funcion\n");
        c->errors++;
        return;
    }
    advance(c);
    if (!current_matches(c, TOK_LBRACE) && !current_matches(c, TOK_EOF) &&
        !current_matches(c, TOK_RBRACE) && !current_matches(c, TOK_SEMICOLON)) {
        compile_expr(c);
    } else {
        emit(c, OP_PUSH);
        emit_imm16(c, (uint16_t)add_constant(c, 0));
    }
    emit(c, OP_RET);
}

static void compile_block(Compiler *c) {
    consume(c, TOK_LBRACE, "esperaba '{'");
    while (!current_matches(c, TOK_RBRACE) && !current_matches(c, TOK_EOF)) {
        compile_statement(c);
    }
    consume(c, TOK_RBRACE, "esperaba '}'");
}

static void compile_func_decl(Compiler *c) {
    advance(c);
    Token name = consume(c, TOK_IDENT, "esperaba nombre de funcion");
    if (name.type == TOK_ERROR) return;
    char full_name[MAX_LINE_LEN];
    int nl = name.length;
    memcpy(full_name, name.start, nl);
    full_name[nl] = '\0';
    int f_idx = declare_func(c, full_name, nl);
    if (f_idx < 0) return;
    Function *f = &c->bc->functions[f_idx];

    int saved_code_len = c->code_len;
    int saved_local_count = c->local_count;
    c->saved_local_count = saved_local_count;
    int saved_loop_depth = c->loop_depth;
    int saved_brk_count = c->brk_slot_count;
    int saved_cont_count = c->cont_slot_count;
    const char *saved_func = c->current_func;
    c->current_func = full_name;

    for (int i = 0; i < saved_local_count; i++) {
        c->saved_locals[i] = c->locals[i];
    }

    uint8_t *saved_code_ptr = c->code;
    c->code = c->func_buf;
    c->code_len = 0;
    c->local_count = 0;
    c->loop_depth = 0;

    if (match(c, TOK_LPAREN)) {
        int param_count = 0;
        if (!current_matches(c, TOK_RPAREN)) {
            do {
                Token p = consume(c, TOK_IDENT, "esperaba parametro");
                if (p.type == TOK_ERROR) return;
                int pidx = add_local(c, p.start, p.length, LOCAL_PARAM);
                if (pidx < 0) return;
                param_count++;
            } while (match(c, TOK_COMMA));
        }
        consume(c, TOK_RPAREN, "esperaba ')' tras parametros");
        f->num_params = param_count;
    } else {
        f->num_params = 0;
    }

    consume(c, TOK_LBRACE, "esperaba '{' para cuerpo de funcion");
    while (!current_matches(c, TOK_RBRACE) && !current_matches(c, TOK_EOF)) {
        compile_statement(c);
    }
    consume(c, TOK_RBRACE, "esperaba '}' al cerrar funcion");
    emit(c, OP_PUSH);
    emit_imm16(c, (uint16_t)add_constant(c, 0));
    emit(c, OP_RET);

    f->num_locals = c->local_count;
    f->code_len = c->code_len;
    memcpy(f->code, c->code, c->code_len);

    c->code_len = saved_code_len;
    c->code = saved_code_ptr;
    for (int i = 0; i < saved_local_count; i++) {
        c->locals[i] = c->saved_locals[i];
    }
    c->local_count = saved_local_count;
    c->loop_depth = saved_loop_depth;
    c->brk_slot_count = saved_brk_count;
    c->cont_slot_count = saved_cont_count;
    c->current_func = saved_func;
}

static void compile_statement(Compiler *c) {
    TokenType t = lexer_peek(&c->lexer).type;
    switch (t) {
        case TOK_VAR: compile_var_decl(c); break;
        case TOK_PRINT: compile_print(c); break;
        case TOK_IF: compile_if(c, 0); break;
        case TOK_WHILE: compile_while(c); break;
        case TOK_FOR: compile_for(c); break;
        case TOK_BREAK: compile_loop_ctl(c, false); break;
        case TOK_CONTINUE: compile_loop_ctl(c, true); break;
        case TOK_RETURN: compile_return_statement(c); break;
        case TOK_FUNC: compile_func_decl(c); break;
        case TOK_LBRACE: compile_block(c); break;
        case TOK_SEMICOLON: advance(c); break;
        case TOK_EOF: break;
        case TOK_RBRACE: break;
        default: {
            if (current_matches(c, TOK_IDENT)) {
                Token lh = lexer_peek(&c->lexer);
                int lidx = find_local(c, lh.start, lh.length);
                int gidx = (lidx >= 0) ? -1 : find_global(c, lh.start, lh.length);
                if (lidx >= 0 || gidx >= 0) {
                    advance(c);
                    if (current_matches(c, TOK_ASSIGN)) {
                        advance(c);
                        compile_expr(c);
                        emit(c, (lidx >= 0) ? OP_STORE : OP_STORE_G);
                        emit_imm8(c, (uint8_t)((lidx >= 0) ? lidx : gidx));
                        break;
                    }
                    if (current_matches(c, TOK_LBRACKET)) {
                        advance(c);
                        compile_expr(c);
                        consume(c, TOK_RBRACKET, "esperaba ']'");
                        consume(c, TOK_ASSIGN, "esperaba '='");
                        compile_expr(c);
                        emit(c, (lidx >= 0) ? OP_ARRAY_SET : OP_ARRAY_SET_G);
                        emit_imm8(c, (uint8_t)((lidx >= 0) ? lidx : gidx));
                        break;
                    }
                    emit(c, OP_LOAD);
                    emit_imm8(c, (uint8_t)lidx);
                    emit(c, OP_POP);
                } else {
                    compile_expr(c);
                    emit(c, OP_POP);
                }
            } else {
                compile_expr(c);
                emit(c, OP_POP);
            }
        }
    }
}

static void compile_primary(Compiler *c) {
    Token t = lexer_next(&c->lexer);
    switch (t.type) {
        case TOK_NUMBER: {
            if (t.is_float) {
                int idx = add_constant_f(c, t.value.number_f);
                emit(c, OP_PUSH_F);
                emit_imm16(c, (uint16_t)idx);
            } else {
                int idx = add_constant(c, t.value.number);
                emit(c, OP_PUSH);
                emit_imm16(c, (uint16_t)idx);
            }
            break;
        }
        case TOK_TRUE:
            emit(c, OP_PUSH);
            emit_imm16(c, add_constant(c, 1));
            break;
        case TOK_FALSE:
            emit(c, OP_PUSH);
            emit_imm16(c, add_constant(c, 0));
            break;
        case TOK_STRING: {
            int idx = add_string_const(c, t.str, t.str_len);
            emit(c, OP_STR_PUSH);
            emit_imm16(c, (uint16_t)idx);
            break;
        }
        case TOK_LPAREN:
            compile_expr(c);
            consume(c, TOK_RPAREN, "esperaba ')'");
            break;
        case TOK_LBRACKET: {
            int count = 0;
            if (!current_matches(c, TOK_RBRACKET)) {
                do {
                    compile_expr(c);
                    count++;
                } while (match(c, TOK_COMMA));
            }
            consume(c, TOK_RBRACKET, "esperaba ']' para cerrar array");
            emit(c, OP_ARRAY_CREATE);
            emit_imm8(c, (uint8_t)count);
            break;
        }
        case TOK_IDENT: {
            int local = find_local(c, t.start, t.length);
            int global = find_global(c, t.start, t.length);
            if (current_matches(c, TOK_LPAREN)) {
                int nat = native_lookup(t.start, (size_t)t.length);
                if (nat >= 0) {
                    const Native *nf = &NATIVES[nat];
                    advance(c);
                    int argc = 0;
                    if (!current_matches(c, TOK_RPAREN)) {
                        do {
                            compile_expr(c);
                            argc++;
                        } while (match(c, TOK_COMMA));
                    }
                    consume(c, TOK_RPAREN, "esperaba ')' tras argumentos");
                    if (argc < nf->min_args || (nf->max_args >= 0 && argc > nf->max_args)) {
                        fprintf(stderr, "Error en linea %d: %s() espera %d argumento(s)\n",
                                t.line, nf->name, nf->min_args);
                        c->errors++;
                        emit(c, OP_PUSH);
                        emit_imm16(c, (uint16_t)add_constant(c, 0));
                        break;
                    }
                    int name_idx = add_string_const(c, (char*)nf->name, (int)strlen(nf->name));
                    emit(c, OP_HOST_CALL);
                    emit_imm16(c, (uint16_t)name_idx);
                    emit_imm8(c, (uint8_t)argc);
                    break;
                }
                int f_idx = -1;
                for (int i = 0; i < c->bc->function_count; i++) {
                    if (c->func_name_len[i] == t.length &&
                        strncmp(c->func_names[i], t.start, t.length) == 0) {
                        f_idx = i;
                        break;
                    }
                }
                if (f_idx < 0) {
                    f_idx = declare_func(c, t.start, t.length);
                }
                if (f_idx < 0) return;
                advance(c);
                int argc = 0;
                if (!current_matches(c, TOK_RPAREN)) {
                    do {
                        compile_expr(c);
                        argc++;
                    } while (match(c, TOK_COMMA));
                }
                consume(c, TOK_RPAREN, "esperaba ')' tras argumentos");
                emit(c, OP_CALL);
                emit_imm8(c, (uint8_t)argc);
                emit_imm16(c, (uint16_t)f_idx);
            } else if (local >= 0) {
                emit(c, OP_LOAD);
                emit_imm8(c, (uint8_t)local);
            } else if (global >= 0) {
                emit(c, OP_LOAD_G);
                emit_imm8(c, (uint8_t)global);
            } else {
                fprintf(stderr, "Error en linea %d: variable '%.*s' no definida\n",
                        t.line, t.length, t.start);
                c->errors++;
                emit(c, OP_PUSH);
                emit_imm16(c, (uint16_t)add_constant(c, 0));
            }
            break;
        }
        case TOK_HOSTCALL: {
            consume(c, TOK_LPAREN, "esperaba '(' tras hostcall");
            Token name_tok = consume(c, TOK_STRING, "esperaba nombre de host-funcion (string)");
            if (name_tok.type == TOK_ERROR) { emit(c, OP_PUSH); emit_imm16(c, (uint16_t)add_constant(c, 0)); break; }
            int name_idx = add_string_const(c, name_tok.str, name_tok.str_len);
            int argc = 0;
            if (match(c, TOK_COMMA)) {
                do {
                    compile_expr(c);
                    argc++;
                } while (match(c, TOK_COMMA));
            }
            consume(c, TOK_RPAREN, "esperaba ')' tras argumentos de hostcall");
            emit(c, OP_HOST_CALL);
            emit_imm16(c, (uint16_t)name_idx);
            emit_imm8(c, (uint8_t)argc);
            break;
        }
        case TOK_LEN:
            compile_primary(c);
            emit(c, OP_LEN);
            break;
        case TOK_NOT:
            compile_primary(c);
            emit(c, OP_NOT);
            break;
        case TOK_MINUS:
            compile_primary(c);
            emit(c, OP_NEG);
            break;
        case TOK_PLUS:
            compile_primary(c);
            break;
        default:
            fprintf(stderr, "Error en linea %d: expresion invalida (token tipo %d)\n", t.line, (int)t.type);
            c->errors++;
            emit(c, OP_PUSH);
            emit_imm16(c, (uint16_t)add_constant(c, 0));
    }

    while (current_matches(c, TOK_LBRACKET)) {
        advance(c);
        compile_expr(c);
        consume(c, TOK_RBRACKET, "esperaba ']'");
        emit(c, OP_ARRAY_GET_S);
    }
}

static void compile_expr_prec(Compiler *c, Precedence min_prec) {
    TokenType first = lexer_peek(&c->lexer).type;
    if (first == TOK_MINUS) {
        advance(c);
        compile_expr_prec(c, PREC_UNARY);
        emit(c, OP_NEG);
    } else if (first == TOK_NOT) {
        advance(c);
        compile_expr_prec(c, PREC_UNARY);
        emit(c, OP_NOT);
    } else {
        compile_primary(c);
    }

    for (;;) {
        TokenType op = lexer_peek(&c->lexer).type;
        Precedence prec = binop_precedence(op);
        if (prec == PREC_NONE || prec < min_prec) return;
        advance(c);
        compile_expr_prec(c, (Precedence)(prec + 1));
        emit(c, binop_opcode(op));
    }
}

static void compile_expr(Compiler *c) {
    compile_expr_prec(c, PREC_NONE);
}

static void compile_main(Compiler *c) {
    c->code_len = 0;
    c->local_count = 0;
    c->current_func = NULL;

    while (!current_matches(c, TOK_EOF)) {
        compile_statement(c);
    }
    emit(c, OP_HALT);
    c->bc->main_code_len = c->code_len;
    c->bc->main_num_locals = c->local_count;
    memcpy(c->bc->main_code, c->code, c->code_len);
}

bool compile_source(const char *source, Bytecode *bc) {
    /* Compiler tiene ~20 KB de tablas: va a PSRAM, no al stack de la
     * hebra de shell (16 KB). */
    Compiler *compiler_ptr = tvm_calloc(1, sizeof(Compiler));
    if (compiler_ptr == NULL)
        return false;
    Compiler *compiler = compiler_ptr;
    memset(compiler, 0, sizeof(*compiler));
    compiler->bc = bc;
    compiler->code = bc->main_code;
    compiler->code_len = 0;
    compiler->func_name_count = 0;
    g_c = compiler;
    lexer_init(&compiler->lexer, source);
    strings_init(bc);
    compile_main(compiler);
    g_c = NULL;
    { bool ok = compiler->errors == 0; tvm_free(compiler_ptr); return ok; }
}

void compile_meta(const char *source, Bytecode *bc) {
    (void)source;
    (void)bc;
}
