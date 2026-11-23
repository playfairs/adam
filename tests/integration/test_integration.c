#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int run(char *const arguments[]) {
  pid_t child = fork();
  if (child < 0)
    return -1;
  if (child == 0) {
    execv(arguments[0], arguments);
    _exit(127);
  }
  int status;
  while (waitpid(child, &status, 0) < 0) {
    if (errno != EINTR)
      return -1;
  }
  if (WIFEXITED(status))
    return WEXITSTATUS(status);
  if (WIFSIGNALED(status))
    return 128 + WTERMSIG(status);
  return -1;
}

int main(int argc, char **argv) {
  bool use_default_output = argc == 5 && strcmp(argv[4], "default") == 0;
  if (argc != 4 && !use_default_output)
    return 2;
  char output_template[] = "/tmp/adam-integration-XXXXXX";
  char *default_output = NULL;
  char *output = output_template;
  if (use_default_output) {
    size_t source_length = strlen(argv[2]);
    size_t extension_length =
        source_length >= 5 && strcmp(argv[2] + source_length - 5, ".atom") == 0
            ? 5
        : source_length >= 4 && strcmp(argv[2] + source_length - 4, ".atm") == 0
            ? 4
            : 0;
    if (extension_length == 0)
      return 2;
    default_output = strdup(argv[2]);
    if (default_output == NULL)
      return 2;
    default_output[source_length - extension_length] = '\0';
    output = default_output;
  } else {
    int fd = mkstemp(output_template);
    if (fd < 0)
      return 2;
    close(fd);
    unlink(output_template);
  }
  char *build_with_output[] = {argv[1], "build", argv[2], "-o", output, NULL};
  char *build_default_output[] = {argv[1], "build", argv[2], NULL};
  if (run(use_default_output ? build_default_output : build_with_output) != 0) {
    unlink(output);
    free(default_output);
    return 1;
  }
  char *execute[] = {output, NULL};
  int result = run(execute);
  int unlink_result = unlink(output);
  free(default_output);
  if (unlink_result != 0)
    return 2;
  if (strcmp(argv[3], "trap") == 0)
    return result == 128 + SIGTRAP ? 0 : 1;
  return result == atoi(argv[3]) ? 0 : 1;
}
