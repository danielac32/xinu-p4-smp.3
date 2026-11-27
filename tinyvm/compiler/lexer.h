#ifndef TINYVM_LEXER_H
#define TINYVM_LEXER_H

#include "../lib/common.h"

void lexer_init(Lexer *lexer, const char *source);
Token lexer_next(Lexer *lexer);
Token lexer_peek(Lexer *lexer);
Token lexer_expect(Lexer *lexer, TokenType type);
const char *token_type_name(TokenType type);

#endif
