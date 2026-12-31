#include <getopt.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver.h"

#define MIN_ARGUMENTS 2

int main(int argc, char** argv) {
  // Make stdout line-buffered (flushes on every '\n') or unbuffered (_IONBF)
  setvbuf(stdout, NULL, _IOLBF, 0);
  // Make stderr line-buffered (flushes on every '\n') or unbuffered (_IONBF)
  setvbuf(stderr, NULL, _IOLBF, 0);
  if (argc < MIN_ARGUMENTS) {
    fprintf(stderr,
            "Incorrect number of arguments, got %d, expected "
            "at least %d\n",
            argc, MIN_ARGUMENTS);
    exit(1);
  }

  Mode mode = FULL;
  bool compile_only = false;
  bool assembly_only = false;
  bool elf = false;
  const char* output_file = NULL;
  char* input_file = NULL;

  for (int i = 0; i < argc - 1; ++i) {
    char* opt = argv[1 + i];
    if (opt[0] != '-') {
      input_file = opt;
    } else if (strcmp(opt, "-c") == 0) {
      compile_only = true;
    } else if (strcmp(opt, "-S") == 0) {
      assembly_only = true;
    } else if (strcmp(opt, "-o") == 0) {
      output_file = argv[1 + ++i];
    } else if (strcmp(opt, "--elf") == 0) {
      elf = true;
    } else if (strcmp(opt, "--lex") == 0) {
        mode = LEX;
    } else if (strcmp(opt, "--parse") == 0) {
      mode = PARSE;
    } else if (strcmp(opt, "--validate") == 0) {
      mode = VALIDATE;
    } else if (strcmp(opt, "--tacky") == 0) {
      mode = TACKY;
    } else if (strcmp(opt, "--codegen") == 0) {
      mode = CODEGEN;
    } else {
      fprintf(stderr, "Invalid option not know: %s", opt);
      exit(1);
    }
  }

  if (input_file == NULL) {
    fprintf(stderr, "input file required\n");
    exit(1);
  }

  Compile(input_file, output_file, mode, compile_only, assembly_only, elf);
  return 0;
}
