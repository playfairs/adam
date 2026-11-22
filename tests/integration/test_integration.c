#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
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
  if (argc != 4)
    return 2;
  char output[] = "/tmp/adam-integration-XXXXXX";
  int fd = mkstemp(output);
  if (fd < 0)
    return 2;
  close(fd);
  unlink(output);
  char *build[] = {argv[1], "build", argv[2], "-o", output, NULL};
  if (run(build) != 0) {
    unlink(output);
    return 1;
  }
  char *execute[] = {output, NULL};
  int result = run(execute);
  if (unlink(output) != 0)
    return 2;
  if (strcmp(argv[3], "trap") == 0)
    return result == 128 + SIGTRAP ? 0 : 1;
  return result == atoi(argv[3]) ? 0 : 1;
}
