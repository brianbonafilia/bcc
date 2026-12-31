/**
 * Assembly AST
 * program = Program(function_definition)
 * top_level = Function(identifier_name, bool global, instruction* instructions)
 *           | StaticVariable(identifier name, bool global, int init)
 * instruction = Mov(operand src, operand dst)
 *              | Unary(unary_operator, operand)
 *              | AllocateStack(int)
 *              | Ret
 * unary_operator = Neg | Not
 * operand = Imm(int) | Reg(reg) | Pseudo(identifier) | Stack(int)
 * reg = W0 | W10
 */
#ifndef BCC_SRC_CODEGEN_H_
#define BCC_SRC_CODEGEN_H_

#include "arena.h"
#include "ir_gen.h"
#include "parser.h"

typedef enum {
  // The default initial mov
  MOV,
  // Store register in mem
  STR,
  // load from mem to register
  LDR,
  STP,  // Store pair
  LDP,  // Load pair
  PROLOGUE,
  EPILOGUE,
  RET,
  UNARY,
  BINARY,
  MSUB,
  ALLOC_STACK,
  DEALLOC_STACK,
  BRANCH,
  SET_CC,
  LABEL,
  CMP,
  CMP_BRANCH,
  CALL
} InstructionType;

typedef enum {
  W0,
  W1,
  W2,
  W3,
  W4,
  W5,
  W6,
  W7,
  W10,
  W11,
  W12,
  W13,
  X16,  // scratch register for data reads.
  X29,  // base pointer
  X30,  // link register
  SP
} Register;

typedef enum { REGISTER, IMM, PSEUDO, MEM, DATA } OperandType;

typedef enum { OFFSET_UNDEFINED, OFFSET_PAGE, OFFSET_INT} OffsetType;

// Represent memory access for now as register plus offset.
typedef struct {
  Register base;
  OffsetType offset_type;
  union {
    int offset;
    char* identifier;
  };
} Mem;

typedef struct {
  OperandType type;
  union {
    // immediate value
    int imm;
    // variable name, 31 char max as per C lang.
    char* identifier;
    // use a register and base to represent a memory addr.
    Mem mem;
    // self explanatory :)
    Register reg;
  };
} Operand;

typedef struct {
  Operand src;
  Operand dst;
} Mov;

typedef enum {
  NOT,
  NEG,
} UnaryOperator;

// remainder excluded, to be done in three steps...
// Divide -> multiply -> subtract
typedef enum {
  A_ADD,
  A_SUBTRACT,
  A_DIVIDE,
  A_MULTIPLY,
  A_OR,
  A_XOR,
  A_AND,
  A_RSHIFT,
  A_LSHIFT,
  A_CMP,
} BinaryOperator;

// no DST as we just output to input register.
typedef struct {
  UnaryOperator op;
  Register reg;
} ArmUnary;

// no dst register, outputs to right register.
typedef struct {
  BinaryOperator op;
  Register left;
  Register right;
  Register dst;
} ArmBinary;

typedef struct {
  // the Minuend
  Register left;
  // the Subtrahend
  Register right;
  // multiplies the subtrahend
  Register m;
  Register dst;
} ArmMsub;

typedef struct {
  int size;
} AllocStack;

typedef enum {
  // equal , not equal, greater, greater equal...
  B_E,
  B_NE,
  B_G,
  B_GE,
  B_L,
  B_LE,
  B_Z,
  B_NZ,
  B_NO_CC
} ArmCC;

typedef struct {
  ArmCC cc;
  labelStr label;
} Branch;

typedef struct {
  Branch branch;
  Register reg;
} CompareBranch;

typedef struct {
  ArmCC cc;
  Register reg;
} SetCC;

typedef struct {
  labelStr identifier;
} ArmLabel;

typedef struct {
  char* identifier;
  int num_stack_args;
} Call;

typedef struct {
  InstructionType type;
  union {
    Mov mov;
    ArmUnary unary;
    ArmBinary binary;
    ArmMsub msub;
    AllocStack alloc_stack;
    Call call;
    Branch branch;
    CompareBranch cmp_branch;
    ArmLabel label;
    SetCC set_cc;
  };
} Instruction;

DECL_LIST(InstructionList, Instruction);

typedef struct {
  char* name;
  bool global;
  InstructionList* instructions;
} ArmFunction;

typedef struct {
  char* identifier;
  bool global;
  int init;
} ArmStaticVar;

typedef enum {
  ARM_FUNC_DEF,
  ARM_STATIC_VAR_DEF,
} ArmTopLevelType;

typedef struct {
  ArmTopLevelType type;
  union {
    ArmFunction* fun;
    ArmStaticVar* static_var;
  };
} ArmTopLevelDef;

DECL_LIST(ArmTopLevelList, ArmTopLevelDef*);

typedef struct {
  ArmTopLevelList* top_level_list;
} ArmProgram;

ArmProgram* TranslateTacky(Arena* arena, TackyProgram* tacky_program);
// returns number of local variables.
int ReplacePseudoRegisters(Arena* scratch, SymbolTable* st, ArmFunction* fun);
void InstructionFixUp(Arena* arena, SymbolTable* st, ArmProgram* program);
void WriteArmAssembly(ArmProgram* program, char* s_file, bool elf);
char* GetCcStr(ArmCC cc);
char* GetRegisterStr(Register reg);
char* ToUnaryOpStr(UnaryOperator op);
char* ToBinaryOpStr(BinaryOperator op);
#endif  // BCC_SRC_CODEGEN_H_
