#ifndef ADAM_LEXER_H
#define ADAM_LEXER_H

#include "adam/core.h"

typedef enum {
  ADAM_TOKEN_EOF,
  ADAM_TOKEN_IDENTIFIER,
  ADAM_TOKEN_INTEGER,
  ADAM_TOKEN_FN,
  ADAM_TOKEN_RET,
  ADAM_TOKEN_I32,
  ADAM_TOKEN_I64,
  ADAM_TOKEN_LPAREN,
  ADAM_TOKEN_RPAREN,
  ADAM_TOKEN_LBRACE,
  ADAM_TOKEN_RBRACE,
  ADAM_TOKEN_COMMA,
  ADAM_TOKEN_SEMICOLON,
  ADAM_TOKEN_ARROW,
  ADAM_TOKEN_EQUAL,
  ADAM_TOKEN_PLUS,
  ADAM_TOKEN_MINUS,
  ADAM_TOKEN_STAR,
  ADAM_TOKEN_SLASH,
  ADAM_TOKEN_INVALID
} AdamTokenKind;

typedef struct {
  AdamTokenKind kind;
  const char *text;
  size_t length;
  uint64_t integer;
  AdamLocation location;
} AdamToken;

typedef struct {
  AdamToken *items;
  size_t count;
  size_t capacity;
} AdamTokenArray;

bool adam_lex(AdamSource *source, AdamTokenArray *tokens);
void adam_tokens_destroy(AdamTokenArray *tokens);

#endif
