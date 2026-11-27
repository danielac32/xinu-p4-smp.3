#include "lexer.h"
#include <stdlib.h>
#include "../lib/strings_tinyvm.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
static char lexer_peek_char(Lexer *lexer) {
    return *lexer->current;
}

static char lexer_peek_next(Lexer *lexer) {
    if (lexer->current[1] == '\0') return '\0';
    return lexer->current[1];
}

static char lexer_advance(Lexer *lexer) {
    char c = *lexer->current++;
    if (c == '\n') lexer->line++;
    return c;
}

static bool is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

void lexer_init(Lexer *lexer, const char *source) {
    lexer->source = source;
    lexer->current = source;
    lexer->line = 1;
    lexer->has_peek = false;
}

static Token make_token(Lexer *lexer, TokenType type, const char *start) {
    Token token;
    token.type = type;
    token.start = start;
    token.length = (int)(lexer->current - start);
    token.line = lexer->line;
    token.is_float = false;
    token.value.number = 0;
    return token;
}

static Token error_token(Lexer *lexer, const char *start, const char *message) {
    Token token;
    token.type = TOK_ERROR;
    token.start = start;
    token.length = (int)strlen(message);
    token.line = lexer->line;
    token.value.number = 0;
    return token;
}

static void skip_whitespace(Lexer *lexer) {
    for (;;) {
        char c = lexer_peek_char(lexer);
        switch (c) {
            case ' ':
            case '\r':
            case '\t':
            case '\n':
                lexer_advance(lexer);
                break;
            case '#':
                while (lexer_peek_char(lexer) != '\n' && lexer_peek_char(lexer) != '\0') {
                    lexer_advance(lexer);
                }
                break;
            default:
                return;
        }
    }
}

static TokenType identifier_type(const char *start, int length) {
    if (length == 3 && strncmp(start, "var", 3) == 0) return TOK_VAR;
    if (length == 4 && strncmp(start, "func", 4) == 0) return TOK_FUNC;
    if (length == 6 && strncmp(start, "return", 6) == 0) return TOK_RETURN;
    if (length == 2 && strncmp(start, "if", 2) == 0) return TOK_IF;
    if (length == 4 && strncmp(start, "else", 4) == 0) return TOK_ELSE;
    if (length == 6 && strncmp(start, "elseif", 6) == 0) return TOK_ELSEIF;
    if (length == 5 && strncmp(start, "while", 5) == 0) return TOK_WHILE;
    if (length == 3 && strncmp(start, "for", 3) == 0) return TOK_FOR;
    if (length == 5 && strncmp(start, "break", 5) == 0) return TOK_BREAK;
    if (length == 8 && strncmp(start, "continue", 8) == 0) return TOK_CONTINUE;
    if (length == 5 && strncmp(start, "print", 5) == 0) return TOK_PRINT;
    if (length == 8 && strncmp(start, "hostcall", 8) == 0) return TOK_HOSTCALL;
    if (length == 3 && strncmp(start, "len", 3) == 0) return TOK_LEN;
    if (length == 4 && strncmp(start, "true", 4) == 0) return TOK_TRUE;
    if (length == 5 && strncmp(start, "false", 5) == 0) return TOK_FALSE;
    return TOK_IDENT;
}

static Token identifier(Lexer *lexer) {
    const char *start = lexer->current;
    while (is_alpha(lexer_peek_char(lexer)) || is_digit(lexer_peek_char(lexer))) {
        lexer_advance(lexer);
    }
    int length = (int)(lexer->current - start);
    return make_token(lexer, identifier_type(start, length), start);
}

static Token number(Lexer *lexer) {
    const char *start = lexer->current;
    int32_t value = 0;
    if (lexer_peek_char(lexer) == '0' && (lexer_peek_next(lexer) == 'x' || lexer_peek_next(lexer) == 'X')) {
        lexer_advance(lexer);
        lexer_advance(lexer);
        while (isxdigit((unsigned char)lexer_peek_char(lexer))) {
            char c = lexer_advance(lexer);
            int digit;
            if (c >= '0' && c <= '9') digit = c - '0';
            else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
            else digit = c - 'A' + 10;
            value = value * 16 + digit;
        }
    } else {
        while (isdigit((unsigned char)lexer_peek_char(lexer))) {
            value = value * 10 + (lexer_advance(lexer) - '0');
        }
        if (lexer_peek_char(lexer) == '.' && isdigit((unsigned char)lexer_peek_next(lexer))) {
            lexer_advance(lexer);
            int32_t frac = 0;
            int32_t div = 1;
            while (isdigit((unsigned char)lexer_peek_char(lexer))) {
                frac = frac * 10 + (lexer_advance(lexer) - '0');
                div *= 10;
            }
            Token token = make_token(lexer, TOK_NUMBER, start);
            token.is_float = true;
            token.value.number_f = (double)value + (double)frac / (double)div;
            return token;
        }
    }
    Token token = make_token(lexer, TOK_NUMBER, start);
    token.value.number = value;
    return token;
}

static Token string(Lexer *lexer) {
    const char *start = lexer->current;
    lexer_advance(lexer);
    int len = 0;
    while (lexer_peek_char(lexer) != '"' && lexer_peek_char(lexer) != '\0') {
        char c = lexer_advance(lexer);
        if (c == '\\') {
            char esc = lexer_advance(lexer);
            switch (esc) {
                case 'n': lexer->current_token.str[len++] = '\n'; break;
                case 't': lexer->current_token.str[len++] = '\t'; break;
                case 'r': lexer->current_token.str[len++] = '\r'; break;
                case '\\': lexer->current_token.str[len++] = '\\'; break;
                case '"': lexer->current_token.str[len++] = '"'; break;
                case '0': lexer->current_token.str[len++] = '\0'; break;
                default: lexer->current_token.str[len++] = esc; break;
            }
        } else {
            lexer->current_token.str[len++] = c;
        }
    }
    if (lexer_peek_char(lexer) != '"') {
        return error_token(lexer, start, "Unterminated string");
    }
    lexer_advance(lexer);
    lexer->current_token.str[len] = '\0';
    Token token = make_token(lexer, TOK_STRING, start);
    token.str_len = len;
    memcpy(token.str, lexer->current_token.str, len + 1);
    token.value.number = len;
    return token;
}

static TokenType operator_type(Lexer *lexer) {
    switch (lexer_peek_char(lexer)) {
        case '+': lexer_advance(lexer); return TOK_PLUS;
        case '-': lexer_advance(lexer); return TOK_MINUS;
        case '*': lexer_advance(lexer); return TOK_STAR;
        case '/': lexer_advance(lexer); return TOK_SLASH;
        case '%': lexer_advance(lexer); return TOK_PERCENT;
        case '=':
            lexer_advance(lexer);
            if (lexer_peek_char(lexer) == '=') { lexer_advance(lexer); return TOK_EQ; }
            return TOK_ASSIGN;
        case '!':
            lexer_advance(lexer);
            if (lexer_peek_char(lexer) == '=') { lexer_advance(lexer); return TOK_NEQ; }
            return TOK_NOT;
        case '<':
            lexer_advance(lexer);
            if (lexer_peek_char(lexer) == '=') { lexer_advance(lexer); return TOK_LEQ; }
            return TOK_LT;
        case '>':
            lexer_advance(lexer);
            if (lexer_peek_char(lexer) == '=') { lexer_advance(lexer); return TOK_GEQ; }
            return TOK_GT;
        case '&':
            lexer_advance(lexer);
            if (lexer_peek_char(lexer) == '&') { lexer_advance(lexer); return TOK_AND; }
            return TOK_ERROR;
        case '|':
            lexer_advance(lexer);
            if (lexer_peek_char(lexer) == '|') { lexer_advance(lexer); return TOK_OR; }
            return TOK_ERROR;
        case '(': lexer_advance(lexer); return TOK_LPAREN;
        case ')': lexer_advance(lexer); return TOK_RPAREN;
        case '{': lexer_advance(lexer); return TOK_LBRACE;
        case '}': lexer_advance(lexer); return TOK_RBRACE;
        case '[': lexer_advance(lexer); return TOK_LBRACKET;
        case ']': lexer_advance(lexer); return TOK_RBRACKET;
        case ',': lexer_advance(lexer); return TOK_COMMA;
        case ';': lexer_advance(lexer); return TOK_SEMICOLON;
        case ':': lexer_advance(lexer); return TOK_COLON;
        default: return TOK_ERROR;
    }
}

Token lexer_next(Lexer *lexer) {
    if (lexer->has_peek) {
        Token token = lexer->peek_token;
        lexer->has_peek = false;
        return token;
    }
    skip_whitespace(lexer);
    const char *start = lexer->current;
    char c = lexer_peek_char(lexer);
    if (c == '\0') return make_token(lexer, TOK_EOF, start);
    if (is_alpha(c)) return identifier(lexer);
    if (is_digit(c)) return number(lexer);
    if (c == '"') return string(lexer);
    return make_token(lexer, operator_type(lexer), start);
}

Token lexer_peek(Lexer *lexer) {
    if (!lexer->has_peek) {
        lexer->peek_token = lexer_next(lexer);
        lexer->has_peek = true;
    }
    return lexer->peek_token;
}

Token lexer_expect(Lexer *lexer, TokenType type) {
    Token token = lexer_next(lexer);
    if (token.type != type) {
        fprintf(stderr, "Error en linea %d: se esperaba '%s', se encontro '%s'\n",
                token.line, token_type_name(type), token_type_name(token.type));
        token.type = TOK_ERROR;
    }
    return token;
}

const char *token_type_name(TokenType type) {
    switch (type) {
        case TOK_ERROR: return "error";
        case TOK_EOF: return "fin-de-archivo";
        case TOK_NUMBER: return "numero";
        case TOK_STRING: return "cadena";
        case TOK_IDENT: return "identificador";
        case TOK_VAR: return "'var'";
        case TOK_FUNC: return "'func'";
        case TOK_RETURN: return "'return'";
        case TOK_IF: return "'if'";
        case TOK_ELSE: return "'else'";
        case TOK_ELSEIF: return "'elseif'";
        case TOK_WHILE: return "'while'";
        case TOK_FOR: return "'for'";
        case TOK_BREAK: return "'break'";
        case TOK_CONTINUE: return "'continue'";
        case TOK_PRINT: return "'print'";
        case TOK_LEN: return "'len'";
        case TOK_TRUE: return "'true'";
        case TOK_FALSE: return "'false'";
        case TOK_PLUS: return "'+'";
        case TOK_MINUS: return "'-'";
        case TOK_STAR: return "'*'";
        case TOK_SLASH: return "'/'";
        case TOK_PERCENT: return "'%'";
        case TOK_ASSIGN: return "'='";
        case TOK_EQ: return "'=='";
        case TOK_NEQ: return "'!='";
        case TOK_LT: return "'<'";
        case TOK_GT: return "'>'";
        case TOK_LEQ: return "'<='";
        case TOK_GEQ: return "'>='";
        case TOK_AND: return "'&&'";
        case TOK_OR: return "'||'";
        case TOK_NOT: return "'!'";
        case TOK_LPAREN: return "'('";
        case TOK_RPAREN: return "')'";
        case TOK_LBRACE: return "'{'";
        case TOK_RBRACE: return "'}'";
        case TOK_LBRACKET: return "'['";
        case TOK_RBRACKET: return "']'";
        case TOK_COMMA: return "','";
        case TOK_SEMICOLON: return "';'";
        default: return "desconocido";
    }
}
