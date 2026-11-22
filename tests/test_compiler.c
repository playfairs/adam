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
  assert(compile_text(
      "fn main() -> i32 { i32 a = 7; i32 b = 3; add a, b; ret a; }", true));
  assert(compile_text("fn main() -> i32 { i32 value; value = 5; ret value; }",
                      true));
  assert(compile_text("fn sum(i32 a, i32 b) -> i32 { add a, b; ret a; } "
                      "fn main() -> i32 { i32 value = sum(7, 3); ret value; }",
                      true));
  assert(compile_text("fn sum(i32 a) -> i32 { ret a; } "
                      "fn main() -> i32 { i32 value = sum(1, 2); ret value; }",
                      false));
  assert(compile_text("fn main() -> i32 { i32 value = 2147483648; ret value; }",
                      false));
  assert(compile_text(
      "fn main() -> i32 { i32 value = 1; div value, 0; ret value; }", false));
  assert(compile_text("fn main() -> i32 { i32 value = missing; ret value; }",
                      false));
  assert(compile_text(
      "fn main() -> i32 { i64 value = 1; i32 value = 2; ret value; }", false));
  assert(compile_text("fn main() -> i32 { i32 value; ret value; }", false));
  assert(compile_text("fn main() -> i32 { i64 value = 1; ret value; }", false));
  assert(compile_text("fn main() -> i32 { i32 value = 1; }", false));
  assert(compile_text("fn main() -> i32 { i32 value = 1 ret value; }", false));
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
