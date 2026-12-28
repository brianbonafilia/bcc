#include "driver.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "arena.h"
#include "codegen.h"
#include "lexer.h"
#include "parser.h"
#include "pretty_print.h"
#include "semantic_analysis.h"

#define PREPROCESSED_EXTENSION 'i'
#define ASSEMBLY_EXTENSION 'S'

// 32 pages, will mess with this eventually.
#define DEFAULT_MEM (4096 * 32)

void ChangeFileExtension(char* out_file, char extension) {
  while (*out_file != '\0') {
    ++out_file;
  }
  --out_file;
  *out_file = extension;
}

void RemoveFileExtension(char* out_file) {
  while (*out_file != '\0') {
    ++out_file;
  }
  out_file -= 2;
  *out_file = '\0';
}

char* AddFileExtension(char* out_file, char* file_ext) {
  char* ret = malloc(strlen(out_file) + strlen(file_ext) + 1);
  int i = 0;
  while (*out_file != '\0') {
    ret[i++] = *(out_file++);
  }
  while (*file_ext != '\0') {
    ret[i++] = *(file_ext++);
  }
  return ret;
}

void Preprocess(const char* file_name) {
  int rc = fork();
  char* file_name_copy = strdup(file_name);
  char* outfile = strdup(file_name);
  // Swap the file `extension type to .i from .c
  ChangeFileExtension(outfile, PREPROCESSED_EXTENSION);
  if (rc < 0) {
    fprintf(stderr, "Failed to preprocess the file");
    exit(2);
  }
  if (rc == 0) {
    char* argv[] = {"gcc", "-E", "-P", file_name_copy, "-o", outfile, NULL};
    execvp("/usr/bin/gcc", argv);
  } else {
    wait(&rc);
  }
  free(file_name_copy);
  free(outfile);
}

void CleanTemporaryFiles(char* file_name) {
  ChangeFileExtension(file_name, PREPROCESSED_EXTENSION);
  remove(file_name);
  ChangeFileExtension(file_name, ASSEMBLY_EXTENSION);
  remove(file_name);
}

// Replace with actual compiler implementation eventually
void InternalCompile(char* file_name, Mode mode) {
  FILE* fp = fopen(file_name, "r");
  // Phase 1: Lexing
  TokenList token_list = Lex(fp);
  Token last_token = token_list.tokens[token_list.length - 1];
  if (last_token.type != tEof) {
    fprintf(stderr, "Failed to compile, got last token type %s and val %s",
        TokenTypeStr(last_token.type), last_token.value);
    exit(2);
  }
  if (mode == LEX) {
    exit(0);
  }
  // Phase 2: Parsing
  Arena arena = allocate_arena(DEFAULT_MEM);
  Program* program = ParseTokens(&arena, token_list);
  free(token_list.tokens);
  if (mode == PARSE) {
    PrettyPrintAST(program);
    exit(0);
  }
  // Phases 3: Semantic Analysis
  AnalyzeSemantics(program);
  AddLoopLabeling(program);
  SymbolTable* symbol_table = TypeCheckProgram(program);
  if (mode == VALIDATE) {
    exit(0);
  }
  // Phase 4: IR GEN
  TackyProgram* tacky_program = EmitTackyProgram(&arena, symbol_table, program);
  PrettyPrintTacky(tacky_program);
  if (mode == TACKY) {
    exit(0);
  }

  // Phase 4: Assembly Generation
  ArmProgram* arm_program = TranslateTacky(&arena, tacky_program);
  PrettyPrintAssemblyAST(arm_program);
  InstructionFixUp(&arena, symbol_table, arm_program);
  if (mode == CODEGEN) {
    exit(0);
  }
  PrettyPrintAssemblyAST(arm_program);
  char* s_file = strdup(file_name);
  ChangeFileExtension(s_file, ASSEMBLY_EXTENSION);
  WriteArmAssembly(arm_program, s_file);
}

void AssembleAndLink(
    char* file_name, const char* output_file, bool compile_only) {
  int rc = fork();
  char* file_name_copy = strdup(file_name);
  char* outfile;
  if (output_file == NULL) {
    char* f = strdup(file_name);
    RemoveFileExtension(f);
    outfile = f;
  } else {
    outfile = strdup(output_file);
  }
  if (rc < 0) {
    fprintf(stderr, "Failed to assemble and link the file\n");
    exit(2);
  }
  if (rc == 0) {
    if (compile_only) {
      char* tmp = AddFileExtension(outfile, ".o");
      free(outfile);
      outfile = tmp;
    }
    char** argv =
        compile_only
            ? (char*[]){"gcc", "-c", file_name_copy, "-o", outfile, NULL}
            : (char*[]){"gcc", file_name_copy, "-o", outfile, NULL};

    execvp("/usr/bin/gcc", argv);
  } else {
    wait(&rc);
  }
  free(file_name_copy);
  free(outfile);
}

void Compile(char* file_name, const char* output_file, Mode mode,
    bool compile_only, bool assembly_only) {
  Preprocess(file_name);
  ChangeFileExtension(file_name, PREPROCESSED_EXTENSION);
  InternalCompile(file_name, mode);
  ChangeFileExtension(file_name, ASSEMBLY_EXTENSION);
  if (assembly_only) {
    return;
  }
  AssembleAndLink(file_name, output_file, compile_only);
  // CleanTemporaryFiles(file_name);
}
