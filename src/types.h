//
// Created by Brian Bonafilia on 1/1/27.
//

#ifndef BCC_SRC_TYPES_H_
#define BCC_SRC_TYPES_H_

#include <stdbool.h>

#include "arena.h"

typedef struct Type Type;

DECL_LIST(TypeList, Type*);

typedef struct {
  int num_params;
  TypeList* params;
  Type* ret;
  bool is_defined;
} FunctionSymbol;

typedef enum { S_INT, S_LONG, S_FUN } SymbolType;

struct Type {
  SymbolType s_type;
  union {
    FunctionSymbol fun;
  };
};

#endif  // BCC_SRC_TYPES_H_
