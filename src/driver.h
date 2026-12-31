#ifndef BCC_SRC_DRIVER_H
#define BCC_SRC_DRIVER_H

#include <stdbool.h>

typedef enum { LEX, PARSE, VALIDATE, TACKY, CODEGEN, FULL } Mode;

void Compile(char* file_name, const char* out_file, Mode mode,
             bool compile_only, bool assembly_only, bool elf);

#endif  // BCC_SRC_DRIVER_H
