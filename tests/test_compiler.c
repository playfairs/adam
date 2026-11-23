#include "adam/air.h"
#include "adam/codegen.h"
#include "adam/lexer.h"
#include "adam/parser.h"
#include "adam/semantic.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

static bool compile_text(const char *text, bool expect_valid) {
  AdamSource source = {"test.atm", text, strlen(text), false};
  AdamTokenArray tokens = {0};
  AdamProgram program = {0};
  bool valid = adam_lex(&source, &tokens) &&
               adam_parse(&source, &tokens, &program) &&
               adam_analyze(&source, &program);
  if (valid && expect_valid) {
    AdamAirProgram air = {0};
    valid = adam_lower_to_air(&program, &air);
    assert(air.function_count > 0);
    if (valid) {
      adam_program_destroy(&program);
      char *assembly = NULL;
      valid = adam_generate_arm64(&air, &assembly);
      assert(valid);
      assert(strstr(assembly, ".globl _main") != NULL);
      free(assembly);
    }
    adam_air_destroy(&air);
  }
  adam_program_destroy(&program);
  adam_tokens_destroy(&tokens);
  return valid == expect_valid;
}

int main(void) {
  assert(compile_text("fn add(i32 a, i32 b) -> i32 { return a + b; } "
                      "fn main() -> i32 { return add(2, 3); }",
                      true));
  assert(compile_text("fn add(left: i32, right: i32) -> i32 { "
                      "return left + right; } "
                      "fn main() -> i32 { let result = add(2, 3); "
                      "let mut value: i32 = result; value += 2; "
                      "value -= 1; value *= 2; value /= 2; return value; }",
                      true));
  assert(compile_text("fn increment(mut value: i32) -> i32 { "
                      "value += 1; return value; } "
                      "fn main() -> i32 { return increment(1); }",
                      true));
  assert(compile_text("fn increment(value: i32) -> i32 { "
                      "value += 1; return value; } "
                      "fn main() -> i32 { return increment(1); }",
                      false));
  assert(compile_text("fn main() -> i32 { let mut value: i32; "
                      "value = 7; return value; }",
                      true));
  assert(compile_text("fn wide() -> i64 { let value = 1 + 2; return value; } "
                      "fn main() -> i32 { return 0; }",
                      true));
  assert(compile_text(
      "fn main() -> i32 { i32 a = 7; i32 b = 3; return a + b; }", true));
  assert(compile_text("fn sum(i32 a, i32 b) -> i32 { return a + b; } "
                      "fn main() -> i32 { i32 value = (10 + 5) * 2 / 3; "
                      "value = value + sum(5, 5) - 10; return value; }",
                      true));
  assert(compile_text("fn main() -> i32 { i32 value = -(2 + 3) * -2; "
                      "return value; }",
                      true));
  assert(compile_text("fn main() -> i32 { i32 value = 10; "
                      "if (true && 1 < 2) { i32 value = 3; } "
                      "return value; }",
                      true));
  assert(compile_text("fn main() -> i32 { i8 small = -128; "
                      "u16 medium = 65535; "
                      "u64 large = 18446744073709551615; "
                      "if (small < 0 && medium > 1 && large > 0) { "
                      "return 1; } else { return 0; } }",
                      true));
  assert(compile_text("fn idle() -> void { return; } "
                      "fn main() -> i32 { idle(); return 0; }",
                      true));
  assert(compile_text("fn main() -> i32 { i32 value = 7; "
                      "i32* pointer = &value; "
                      "*pointer = *pointer + 3; return *pointer; }",
                      true));
  assert(compile_text("fn main() -> i32 { let mut value: i32 = 1; "
                      "let pointer: i32* = &value; "
                      "*pointer = *pointer + 3; return *pointer; }",
                      true));
  assert(compile_text("fn main() -> i32 { i32 value; "
                      "i32* pointer = &value; return 0; }",
                      false));
  assert(compile_text("fn main() -> i32 { let value: i32 = 1; "
                      "value = 2; return value; }",
                      false));
  assert(compile_text("fn main() -> i32 { let value: i32 = 1; "
                      "value += 2; return value; }",
                      false));
  assert(compile_text("fn main() -> i32 { let value: i32 = 1; "
                      "let pointer: i32* = &value; return 0; }",
                      false));
  assert(compile_text("fn main() -> i32 { let value: i32; return 0; }",
                      false));
  assert(compile_text("fn main() -> i32 { let mut value; return 0; }",
                      false));
  assert(compile_text("fn main() -> i32 { let mut value: i32; "
                      "value += 1; return 0; }",
                      false));
  assert(compile_text("fn main() -> i32 { i32 value = 1; "
                      "return *value; }",
                      false));
  assert(compile_text("fn main() -> i32 { i32 value = 0; "
                      "while (value < 3) { value = value + 1; } "
                      "return value; }",
                      true));
  assert(compile_text(
      "fn main() -> i32 { i32 value; value = 5; return value; }", true));
  assert(
      compile_text("fn sum(i32 a, i32 b) -> i32 { return a + b; } "
                   "fn main() -> i32 { i32 value = sum(7, 3); return value; }",
                   true));
  assert(
      compile_text("fn sum(i32 a) -> i32 { return a; } "
                   "fn main() -> i32 { i32 value = sum(1, 2); return value; }",
                   false));
  assert(compile_text(
      "fn main() -> i32 { i32 value = 2147483648; return value; }", false));
  assert(compile_text("fn main() -> i32 { i8 value = 128; return 0; }", false));
  assert(compile_text("fn main() -> i32 { u8 value = 256; return 0; }", false));
  assert(compile_text("fn main() -> i32 { u8 value = -1; return 0; }", false));
  assert(compile_text("fn main() -> i32 { u64 value = 18446744073709551616; "
                      "return 0; }",
                      false));
  assert(compile_text("fn idle() -> void { return 1; } "
                      "fn main() -> i32 { return 0; }",
                      false));
  assert(compile_text("fn main() -> i32 { i32 value = 1; "
                      "u32* pointer = &value; return 0; }",
                      false));
  assert(compile_text("fn main() -> i32 { i32 value = 1; "
                      "i32* pointer = &value; return *pointer + 1; }",
                      true));
  assert(compile_text("fn main() -> i32 { i32 value = 1 / 0; return value; }",
                      false));
  assert(compile_text("fn main() -> i32 { i32 value = missing; return value; }",
                      false));
  assert(compile_text(
      "fn main() -> i32 { i64 value = 1; i32 value = 2; return value; }",
      false));
  assert(compile_text("fn main() -> i32 { i32 value; return value; }", false));
  assert(
      compile_text("fn main() -> i32 { i64 value = 1; return value; }", false));
  assert(compile_text("fn main() -> i32 { i32 value = 1; }", false));
  assert(
      compile_text("fn main() -> i32 { i32 value = 1 return value; }", false));
  assert(compile_text("fn main() -> i32 { i32 value = 1 + 2147483648; "
                      "return value; }",
                      false));
  assert(compile_text("fn main() -> i32 { if (1) { return 1; } "
                      "return 0; }",
                      false));
  assert(compile_text("fn main() -> i32 { break; return 0; }", false));
  assert(compile_text("fn main() -> i32 { if (true) { i32 value = 1; } "
                      "return value; }",
                      false));
  {
    const char text[] = {'f', 'n', ' ', 'm', 'a', 'i', 'n', '(', ')',  ' ', '-',
                         '>', ' ', 'i', '3', '2', ' ', '{', '}', '\0', 'x'};
    AdamSource source = {"test.atm", text, sizeof(text), false};
    AdamTokenArray tokens = {0};
    assert(!adam_lex(&source, &tokens));
    adam_tokens_destroy(&tokens);
  }
  return 0;
}
