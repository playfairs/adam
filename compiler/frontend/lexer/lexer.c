#include "adam/lexer.h"

#include "adam/diagnostics.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  AdamSource *source;
  AdamTokenArray *tokens;
  size_t offset;
  unsigned line;
  unsigned column;
} Lexer;

static AdamLocation location(const Lexer *lexer) {
  AdamLocation result = {lexer->offset, lexer->line, lexer->column};
  return result;
}

static char current(const Lexer *lexer) {
  return lexer->offset < lexer->source->length
             ? lexer->source->text[lexer->offset]
             : '\0';
}

static char advance(Lexer *lexer) {
  char value = current(lexer);
  if (lexer->offset < lexer->source->length) {
    lexer->offset++;
    if (value == '\n') {
      lexer->line++;
      lexer->column = 1;
    } else {
      lexer->column++;
    }
  }
  return value;
}

static bool push_token(Lexer *lexer, AdamToken token) {
  if (lexer->tokens->count == lexer->tokens->capacity) {
    size_t capacity =
        lexer->tokens->capacity == 0 ? 32 : lexer->tokens->capacity * 2;
    AdamToken *items = realloc(lexer->tokens->items, capacity * sizeof(*items));
    if (items == NULL) {
      adam_internal_error("lexer", "unable to allocate token buffer");
      return false;
    }
    lexer->tokens->items = items;
    lexer->tokens->capacity = capacity;
  }
  lexer->tokens->items[lexer->tokens->count++] = token;
  return true;
}

static AdamTokenKind keyword(const char *text, size_t length) {
  if (length == 2 && memcmp(text, "fn", 2) == 0)
    return ADAM_TOKEN_FN;
  if (length == 3 && memcmp(text, "let", 3) == 0)
    return ADAM_TOKEN_LET;
  if (length == 3 && memcmp(text, "mut", 3) == 0)
    return ADAM_TOKEN_MUT;
  if (length == 3 && memcmp(text, "ret", 3) == 0)
    return ADAM_TOKEN_RET;
  if (length == 6 && memcmp(text, "return", 6) == 0)
    return ADAM_TOKEN_RET;
  if (length == 2 && memcmp(text, "i8", 2) == 0)
    return ADAM_TOKEN_I8;
  if (length == 3 && memcmp(text, "i16", 3) == 0)
    return ADAM_TOKEN_I16;
  if (length == 3 && memcmp(text, "i32", 3) == 0)
    return ADAM_TOKEN_I32;
  if (length == 3 && memcmp(text, "i64", 3) == 0)
    return ADAM_TOKEN_I64;
  if (length == 2 && memcmp(text, "u8", 2) == 0)
    return ADAM_TOKEN_U8;
  if (length == 3 && memcmp(text, "u16", 3) == 0)
    return ADAM_TOKEN_U16;
  if (length == 3 && memcmp(text, "u32", 3) == 0)
    return ADAM_TOKEN_U32;
  if (length == 3 && memcmp(text, "u64", 3) == 0)
    return ADAM_TOKEN_U64;
  if (length == 4 && memcmp(text, "bool", 4) == 0)
    return ADAM_TOKEN_BOOL;
  if (length == 4 && memcmp(text, "void", 4) == 0)
    return ADAM_TOKEN_VOID;
  if (length == 4 && memcmp(text, "true", 4) == 0)
    return ADAM_TOKEN_TRUE;
  if (length == 5 && memcmp(text, "false", 5) == 0)
    return ADAM_TOKEN_FALSE;
  if (length == 2 && memcmp(text, "if", 2) == 0)
    return ADAM_TOKEN_IF;
  if (length == 4 && memcmp(text, "else", 4) == 0)
    return ADAM_TOKEN_ELSE;
  if (length == 5 && memcmp(text, "while", 5) == 0)
    return ADAM_TOKEN_WHILE;
  if (length == 5 && memcmp(text, "break", 5) == 0)
    return ADAM_TOKEN_BREAK;
  if (length == 8 && memcmp(text, "continue", 8) == 0)
    return ADAM_TOKEN_CONTINUE;
  return ADAM_TOKEN_IDENTIFIER;
}

static bool scan_identifier(Lexer *lexer) {
  AdamLocation start = location(lexer);
  size_t offset = lexer->offset;
  while (isalnum((unsigned char)current(lexer)) || current(lexer) == '_') {
    advance(lexer);
  }
  AdamToken token = {0};
  token.text = lexer->source->text + offset;
  token.length = lexer->offset - offset;
  token.location = start;
  token.kind = keyword(token.text, token.length);
  return push_token(lexer, token);
}

static bool scan_integer(Lexer *lexer) {
  AdamLocation start = location(lexer);
  size_t offset = lexer->offset;
  while (isdigit((unsigned char)current(lexer))) {
    advance(lexer);
  }
  size_t length = lexer->offset - offset;
  char *digits = adam_copy_string(lexer->source->text + offset, length);
  if (digits == NULL) {
    adam_internal_error("lexer", "unable to allocate integer literal");
    return false;
  }
  errno = 0;
  char *end = NULL;
  unsigned long long value = strtoull(digits, &end, 10);
  bool valid = errno != ERANGE && *end == '\0';
  free(digits);
  if (!valid) {
    adam_diagnostic(lexer->source, start, "lexical error",
                    "integer literal is outside the u64 range");
    return false;
  }
  AdamToken token = {0};
  token.kind = ADAM_TOKEN_INTEGER;
  token.text = lexer->source->text + offset;
  token.length = length;
  token.integer = (uint64_t)value;
  token.location = start;
  return push_token(lexer, token);
}

static bool scan_punctuation(Lexer *lexer) {
  AdamLocation start = location(lexer);
  char value = advance(lexer);
  AdamTokenKind kind;
  switch (value) {
  case '(':
    kind = ADAM_TOKEN_LPAREN;
    break;
  case ')':
    kind = ADAM_TOKEN_RPAREN;
    break;
  case '{':
    kind = ADAM_TOKEN_LBRACE;
    break;
  case '}':
    kind = ADAM_TOKEN_RBRACE;
    break;
  case ',':
    kind = ADAM_TOKEN_COMMA;
    break;
  case ';':
    kind = ADAM_TOKEN_SEMICOLON;
    break;
  case ':':
    kind = ADAM_TOKEN_COLON;
    break;
  case '=':
    if (current(lexer) == '=') {
      advance(lexer);
      kind = ADAM_TOKEN_EQUAL_EQUAL;
    } else {
      kind = ADAM_TOKEN_EQUAL;
    }
    break;
  case '!':
    if (current(lexer) == '=') {
      advance(lexer);
      kind = ADAM_TOKEN_BANG_EQUAL;
    } else {
      kind = ADAM_TOKEN_BANG;
    }
    break;
  case '<':
    if (current(lexer) == '=') {
      advance(lexer);
      kind = ADAM_TOKEN_LESS_EQUAL;
    } else {
      kind = ADAM_TOKEN_LESS;
    }
    break;
  case '>':
    if (current(lexer) == '=') {
      advance(lexer);
      kind = ADAM_TOKEN_GREATER_EQUAL;
    } else {
      kind = ADAM_TOKEN_GREATER;
    }
    break;
  case '&':
    if (current(lexer) == '&') {
      advance(lexer);
      kind = ADAM_TOKEN_AND_AND;
    } else {
      kind = ADAM_TOKEN_AMPERSAND;
    }
    break;
  case '|':
    if (current(lexer) != '|') {
      adam_diagnostic(lexer->source, start, "lexical error",
                      "expected '|' after '|'");
      return false;
    }
    advance(lexer);
    kind = ADAM_TOKEN_OR_OR;
    break;
  case '+':
    if (current(lexer) == '=') {
      advance(lexer);
      kind = ADAM_TOKEN_PLUS_EQUAL;
    } else {
      kind = ADAM_TOKEN_PLUS;
    }
    break;
  case '-':
    if (current(lexer) == '>') {
      advance(lexer);
      kind = ADAM_TOKEN_ARROW;
    } else if (current(lexer) == '=') {
      advance(lexer);
      kind = ADAM_TOKEN_MINUS_EQUAL;
    } else {
      kind = ADAM_TOKEN_MINUS;
    }
    break;
  case '*':
    if (current(lexer) == '=') {
      advance(lexer);
      kind = ADAM_TOKEN_STAR_EQUAL;
    } else {
      kind = ADAM_TOKEN_STAR;
    }
    break;
  case '/':
    if (current(lexer) == '=') {
      advance(lexer);
      kind = ADAM_TOKEN_SLASH_EQUAL;
    } else {
      kind = ADAM_TOKEN_SLASH;
    }
    break;
  default:
    if (value == '\0') {
      adam_diagnostic(lexer->source, start, "lexical error",
                      "invalid NUL byte");
    } else {
      adam_diagnostic(lexer->source, start, "lexical error",
                      "invalid character '%c'", value);
    }
    return false;
  }
  AdamToken token = {0};
  token.kind = kind;
  token.text = lexer->source->text + start.offset;
  token.length = lexer->offset - start.offset;
  token.location = start;
  return push_token(lexer, token);
}

bool adam_lex(AdamSource *source, AdamTokenArray *tokens) {
  Lexer lexer = {source, tokens, 0, 1, 1};
  while (lexer.offset < source->length) {
    if (isspace((unsigned char)current(&lexer))) {
      advance(&lexer);
      continue;
    }
    if (isalpha((unsigned char)current(&lexer)) || current(&lexer) == '_') {
      if (!scan_identifier(&lexer))
        return false;
    } else if (isdigit((unsigned char)current(&lexer))) {
      if (!scan_integer(&lexer))
        return false;
    } else if (!scan_punctuation(&lexer)) {
      return false;
    }
  }
  AdamToken eof = {0};
  eof.kind = ADAM_TOKEN_EOF;
  eof.location = location(&lexer);
  return push_token(&lexer, eof);
}

void adam_tokens_destroy(AdamTokenArray *tokens) {
  free(tokens->items);
  tokens->items = NULL;
  tokens->count = 0;
  tokens->capacity = 0;
}
