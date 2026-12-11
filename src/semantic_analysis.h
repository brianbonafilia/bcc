//
// Created by Brian Bonafilia on 5/25/26.
//

#ifndef BCC_SRC_SEMANTIC_ANALYSIS_H_
#define BCC_SRC_SEMANTIC_ANALYSIS_H_

#include "parser.h"

/**
 * We use a symbol table to track type and transform the AST. Types are defined
 * as follows below
 *
 * type = Int | FunType(int param_count)
 *
 */

typedef struct {
  int num_params;
  bool is_defined;
} FunctionSymbol;

typedef enum {
  S_INT,
  S_FUN
} SymbolType;

typedef struct {
  SymbolType s_type;
  union {
    FunctionSymbol fun;
  };
} Type;

typedef struct {
  char* key;
  Type type;
} SymbolKeyVal;

typedef struct {
  SymbolKeyVal* map;
  int size;
  int capacity;
  double load_factor;
} SymbolTable;

SymbolTable* MakeSymbolTable();
void FreeSymbolTable(SymbolTable* t);

SymbolKeyVal* SymbolTableGet(SymbolTable* t, char* key);
void SymbolTablePut(SymbolTable* t, SymbolKeyVal key_val);

typedef struct {
  char* key;
  char* val;
  bool has_external_linkage;
  bool from_current_block;
} IdentifierKeyVal;

typedef struct {
  // array of keyVals, subject to address change.
  IdentifierKeyVal* identifier_map;
  int size;
  int capacity;
  double load_factor;
} IdentifierMap;

IdentifierMap* MakeIdentifierMap();
IdentifierMap* CopyIdentifierMap(IdentifierMap* m);

// Gets a variable from the hash map, if no variable found, returns NULL.
IdentifierKeyVal* IdentifierMapGet(IdentifierMap* m, char* key);
void IdentifierMapPut(IdentifierMap* m, char* key, char* val, bool from_block,
                      bool has_ext_linkage);
void FreeMap(IdentifierMap* m);

void AnalyzeSemantics(Program* program);
void AddLoopLabeling(Program* program);
SymbolTable* TypeCheckProgram(Program* program);
void ResolveDeclaration(IdentifierMap* m, Declaration* dec);
void ResolveStatement(IdentifierMap* m, Statement* statement);
void ResolveExp(IdentifierMap* m, Exp* exp);

#endif  // BCC_SRC_SEMANTIC_ANALYSIS_H_
