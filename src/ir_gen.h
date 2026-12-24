#ifndef BCC_SRC_IR_GEN_H
#define BCC_SRC_IR_GEN_H

/*
 * Intermediate Representation generation
 *
 * TAC (three address code)
 *
 * Generally this is two source operands and a destination
 *
 * AST definition
 *  program = (top_level*)
 *  top_level = function_definition(identifier, identifier* params, instruction* body)
 *            | StaticVariable(identifier, bool global, int init)
 *  instruction = Return(val)
 *    | Unary(unary_operator, val src, val dst)
 *    | Binary(binary_operator, val left, val right, val dst)
 *    | Copy(val src, val dst)
 *    | Jump(identifier target)
 *    | JumpIfZero(val condition, identifier target)
 *    | JumpIfNotZero(val condition, identifier target)
 *    | Label(identifier)
 *    | FunCall(identifier fun_name, val* args, val dst)
 *  val = Constant(int) | Var(identifier)
 *  unary_operator = Complement | Negate | NOT
 *  binary_operator = Add | Subtract | Multiply | Divide | Remainder
 *      | GreaterThan | GreaterOrEqual | LessThan | LessOrEqual
 *      | Equal | NotEqual
 */

#include "arena.h"
#include "parser.h"
#include "semantic_analysis.h"

typedef struct TackyInstruction TackyInstruction;
typedef struct TackyTopLevel TackyTopLevel;

typedef enum { TACKY_NULL, TACKY_CONST, TACKY_VAR } TackyValType;

typedef enum {
  TACKY_COMPLEMENT,
  TACKY_NEGATE,
  TACKY_L_NOT,
} TackyUnaryOp;

typedef enum {
  TACKY_ADD,
  TACKY_SUBTRACT,
  TACKY_MULTIPLY,
  TACKY_DIVIDE,
  TACKY_REMAINDER,
  TACKY_OR,
  TACKY_AND,
  TACKY_XOR,
  TACKY_RSHIFT,
  TACKY_LSHIFT,
  TACKY_EQUAL,
  TACKY_NOT_EQUAL,
  TACKY_GREATER_THAN,
  TACKY_GE_EQUAL,
  TACKY_LESS_THAN,
  TACKY_LE_EQUAL,
} TackyBinaryOp;

typedef struct {
  TackyValType type;
  union {
    int const_val;
    char identifier[32];
  };
} TackyVal;

typedef struct {
  TackyUnaryOp op;
  TackyVal src;
  TackyVal dst;
} TackyUnary;

typedef char labelStr[20];

typedef struct {
  TackyBinaryOp op;
  TackyVal left;
  TackyVal right;
  TackyVal dst;
} TackyBinary;

typedef struct {
  labelStr target;
  TackyVal val;
} JumpCond;

typedef enum {
  TACKY_RETURN,
  TACKY_UNARY,
  TACKY_BINARY,
  TACKY_COPY,
  TACKY_JMP,
  TACKY_JMP_Z,
  TACKY_JMP_NZ,
  TACKY_LABEL,
  TACKY_FUN_CALL,
} TackyInstrType;

typedef struct {
  TackyVal src;
  TackyVal dst;
} TackyCopy;

typedef struct {
  char* identifier;
  bool global;
  int init;
} TackyStaticVariable;

typedef enum {
  TOP_LEVEL_FUNC,
  TOP_LEVEL_VAR,
} TopLevelType;

DECL_LIST(TackyInstructionList, TackyInstruction);

typedef struct {
  TackyInstructionList* instructions;
  char* identifier;
  bool global;
  ParamList* params;
} TackyFunction;

struct TackyTopLevel {
  TopLevelType type;
  union {
    TackyFunction* fun;
    TackyStaticVariable stat_var;
  };
};

DECL_LIST(TackyValList, TackyVal);

typedef struct {
  char* identifier;
  TackyValList* args;
  TackyVal dst;
} TackyFunCall;

DECL_LIST(TackyTopLevelList, TackyTopLevel);

struct TackyInstruction {
  TackyInstrType type;
  union {
    TackyVal return_val;
    TackyUnary unary;
    TackyBinary binary;
    JumpCond jump_cond;
    labelStr label;
    TackyCopy copy;
    TackyFunCall fun;
  };
};

typedef struct {
  TackyTopLevelList* top_levels;
} TackyProgram;

TackyProgram* EmitTackyProgram(Arena* arena, SymbolTable* t, Program* program);

#endif  // BCC_SRC_IR_GEN_H
