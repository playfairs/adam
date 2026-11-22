#define _POSIX_C_SOURCE 200809L

#include "adam/air.h"
#include "adam/codegen.h"
#include "adam/diagnostics.h"
#include "adam/lexer.h"
#include "adam/parser.h"
#include "adam/semantic.h"

#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void print_help(void) {
  puts("Adam: The Atomic Compiler");
  puts("Usage:");
  puts("  adam build <source.atm> [-o <output>]");
  puts("  adam emit-asm <source.atm>");
  puts("  adam check <source.atm>");
  puts("  adam --version");
  puts("  adam --help");
}

static char *read_file(const char *filename, size_t *length) {
  FILE *file = fopen(filename, "rb");
  if (file == NULL) {
    fprintf(stderr, "adam: cannot open '%s': %s\n", filename, strerror(errno));
    return NULL;
  }
  if (fseek(file, 0, SEEK_END) != 0) {
    fprintf(stderr, "adam: cannot seek '%s': %s\n", filename, strerror(errno));
    fclose(file);
    return NULL;
  }
  long file_size = ftell(file);
  if (file_size < 0 || fseek(file, 0, SEEK_SET) != 0) {
    fprintf(stderr, "adam: cannot determine size of '%s'\n", filename);
    fclose(file);
    return NULL;
  }
  char *text = malloc((size_t)file_size + 1);
  if (text == NULL) {
    fprintf(stderr, "adam: cannot allocate source buffer\n");
    fclose(file);
    return NULL;
  }
  size_t read_size = fread(text, 1, (size_t)file_size, file);
  if (read_size != (size_t)file_size || ferror(file)) {
    fprintf(stderr, "adam: cannot read '%s'\n", filename);
    free(text);
    fclose(file);
    return NULL;
  }
  fclose(file);
  text[read_size] = '\0';
  *length = read_size;
  return text;
}

static bool has_atm_extension(const char *filename) {
  size_t length = strlen(filename);
  return length >= 4 && strcmp(filename + length - 4, ".atm") == 0;
}

static bool compile_source(const char *filename, bool generate_assembly,
                           char **assembly_text) {
  size_t length = 0;
  char *text = read_file(filename, &length);
  if (text == NULL)
    return false;
  AdamSource source = {filename, text, length, false};
  AdamTokenArray tokens = {0};
  AdamProgram program = {0};
  AdamAirProgram air = {0};
  bool valid = adam_lex(&source, &tokens) &&
               adam_parse(&source, &tokens, &program) &&
               adam_analyze(&source, &program);
  if (valid && generate_assembly) {
    valid = adam_lower_to_air(&program, &air) &&
            adam_generate_arm64(&air, assembly_text);
  }
  adam_air_destroy(&air);
  adam_program_destroy(&program);
  adam_tokens_destroy(&tokens);
  free(text);
  return valid;
}

static char *default_output(const char *source) {
  char *output = strdup(source);
  if (output == NULL)
    return NULL;
  size_t length = strlen(output);
  if (length >= 4 && strcmp(output + length - 4, ".atm") == 0)
    output[length - 4] = '\0';
  return output;
}

static bool write_all(int fd, const char *text, size_t length) {
  size_t offset = 0;
  while (offset < length) {
    ssize_t written = write(fd, text + offset, length - offset);
    if (written < 0 && errno == EINTR)
      continue;
    if (written <= 0)
      return false;
    offset += (size_t)written;
  }
  return true;
}

static int run_clang(const char *assembly_path, const char *output_path) {
  char *arguments[] = {"clang",
                       "-Qunused-arguments",
                       "-arch",
                       "arm64",
                       "-x",
                       "assembler",
                       (char *)assembly_path,
                       "-o",
                       (char *)output_path,
                       NULL};
  pid_t child;
  int result = posix_spawnp(&child, "clang", NULL, NULL, arguments, environ);
  if (result != 0) {
    fprintf(stderr, "adam: cannot start clang: %s\n", strerror(result));
    return 1;
  }
  int status;
  while (waitpid(child, &status, 0) < 0) {
    if (errno != EINTR) {
      fprintf(stderr, "adam: cannot wait for clang: %s\n", strerror(errno));
      return 1;
    }
  }
  if (WIFEXITED(status))
    return WEXITSTATUS(status);
  if (WIFSIGNALED(status)) {
    fprintf(stderr, "adam: clang terminated by signal %d\n", WTERMSIG(status));
  }
  return 1;
}

static int build_executable(const char *source, const char *output) {
#if !defined(__aarch64__)
  (void)source;
  (void)output;
  fprintf(
      stderr,
      "adam: native executable generation currently requires Apple ARM64\n");
  return 1;
#else
  char *assembly = NULL;
  if (!compile_source(source, true, &assembly))
    return 1;
  char template[] = "/tmp/adam-assembly-XXXXXX";
  int fd = mkstemp(template);
  if (fd < 0) {
    fprintf(stderr, "adam: cannot create temporary assembly file: %s\n",
            strerror(errno));
    free(assembly);
    return 1;
  }
  bool written = write_all(fd, assembly, strlen(assembly));
  int close_result = close(fd);
  free(assembly);
  if (!written || close_result != 0) {
    fprintf(stderr, "adam: cannot write temporary assembly file\n");
    unlink(template);
    return 1;
  }
  int result = run_clang(template, output);
  if (unlink(template) != 0) {
    fprintf(stderr, "adam: cannot remove temporary file '%s': %s\n", template,
            strerror(errno));
    if (result == 0)
      result = 1;
  }
  return result;
#endif
}

int main(int argc, char **argv) {
  if (argc == 2 && strcmp(argv[1], "--help") == 0) {
    print_help();
    return 0;
  }
  if (argc == 2 && strcmp(argv[1], "--version") == 0) {
    puts("adam 0.1.0");
    return 0;
  }
  if (argc < 3) {
    print_help();
    return 2;
  }
  const char *command = argv[1];
  const char *source = argv[2];
  if (!has_atm_extension(source)) {
    fprintf(stderr, "adam: source file must use the .atm extension\n");
    return 2;
  }
  if (strcmp(command, "check") == 0 && argc == 3) {
    return compile_source(source, false, NULL) ? 0 : 1;
  }
  if (strcmp(command, "emit-asm") == 0 && argc == 3) {
#if !defined(__aarch64__)
    fprintf(
        stderr,
        "adam: ARM64 assembly generation is available only on ARM64 hosts\n");
    return 1;
#else
    char *assembly = NULL;
    if (!compile_source(source, true, &assembly))
      return 1;
    fputs(assembly, stdout);
    free(assembly);
    return ferror(stdout) ? 1 : 0;
#endif
  }
  if (strcmp(command, "build") == 0 && (argc == 3 || argc == 5)) {
    const char *output = NULL;
    if (argc == 5) {
      if (strcmp(argv[3], "-o") != 0 || argv[4][0] == '\0') {
        fprintf(stderr, "adam: expected '-o <output>'\n");
        return 2;
      }
      output = argv[4];
    } else {
      output = default_output(source);
      if (output == NULL) {
        fprintf(stderr, "adam: cannot allocate output path\n");
        return 1;
      }
    }
    int result = build_executable(source, output);
    if (argc == 3)
      free((char *)output);
    return result;
  }
  fprintf(stderr, "adam: invalid command or arguments\n");
  print_help();
  return 2;
}
