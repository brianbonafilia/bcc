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
 * identifier_attrs = FunAttr(bool defined, bool global)
 *                  | StaticAttr(initial_value init, bool global)
 *                  | LocalAttr
 * initial_value = Tentative | Initial(int) | NoInitializer
 *
 * type = Int | FunType(int param_count)
 *
 */

typedef struct {
  int num_params;
  bool is_defined;
} FunctionSymbol;

typedef enum { S_INT, S_FUN } SymbolType;

typedef enum {
  ATTR_FUN,
  ATTR_STATIC,
  ATTR_LOCAL,
} AttrType;

typedef enum { INIT_TENTATIVE, INIT_WITH_VALUE, INIT_NO_VALUE } InitValueType;

typedef struct {
  InitValueType type;
  int val;
} InitValue;

typedef struct {
  bool defined;
  bool global;
} FunAttr;

typedef struct {
  InitValue init;
  bool global;
} StaticAttr;

typedef struct {
  AttrType type;
  union {
    FunAttr fun_attr;
    StaticAttr static_attr;
  };
} IdentifierAttrs;

typedef struct {
  SymbolType s_type;
  union {
    FunctionSymbol fun;
  };
} Type;

typedef struct {
  char* key;
  Type type;
  IdentifierAttrs attrs;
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
  bool from_current_scope;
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
void ResolveBlockDeclaration(IdentifierMap* m, Declaration* dec);
void ResolveStatement(IdentifierMap* m, Statement* statement);
void ResolveExp(IdentifierMap* m, Exp* exp);

#endif  // BCC_SRC_SEMANTIC_ANALYSIS_H_
