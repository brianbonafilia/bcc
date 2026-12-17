#include "codegen.h"

#include <string.h>

#include "arena.h"
#include "parser.h"

#define ASM_PADDING 4
#define VAR_SIZE 8
#define DEFAULT_MEM (4096 * 32)

void AppendArmBinary(Arena* arena, ArmFunction* af, TackyInstruction ti);

Operand TackyValToArmVal(TackyVal val) {
  Operand op;
  switch (val.type) {
    case TACKY_CONST:
      op.type = IMM;
      op.imm = val.const_val;
      break;
    case TACKY_VAR:
      op.type = PSEUDO;
      strcpy(op.identifier, val.identifier);
      break;
  }
  return op;
}

UnaryOperator TackyUnaryOpToArm(TackyUnaryOp op) {
  switch (op) {
    case TACKY_COMPLEMENT:
      return NOT;
    case TACKY_NEGATE:
      return NEG;
  }
}

BinaryOperator ToArmBinaryOp(TackyBinaryOp op) {
  switch (op) {
    case TACKY_DIVIDE:
      return A_DIVIDE;
    case TACKY_REMAINDER:
      fprintf(stderr, "Unexpected binary op, remainder found\n");
      exit(2);
    case TACKY_MULTIPLY:
      return A_MULTIPLY;
    case TACKY_SUBTRACT:
      return A_SUBTRACT;
    case TACKY_ADD:
      return A_ADD;
    case TACKY_OR:
      return A_OR;
    case TACKY_XOR:
      return A_XOR;
    case TACKY_AND:
      return A_AND;
    case TACKY_RSHIFT:
      return A_RSHIFT;
    case TACKY_LSHIFT:
      return A_LSHIFT;
      /* behavior on comparitors is a bit odd, might have to consider
       * moving this logic out of here... */
    case TACKY_GE_EQUAL:
    case TACKY_LE_EQUAL:
    case TACKY_LESS_THAN:
    case TACKY_GREATER_THAN:
    case TACKY_EQUAL:
    case TACKY_NOT_EQUAL:
      return A_CMP;
    default:
      fprintf(stderr, "unexpected binary op\n");
      exit(2);
  }
}

void AppendArmUnary(Arena* arena, ArmFunction* af, TackyInstruction ti) {
  // somewhat hacky workaround for ARM missing a logical not instruction
  if (ti.unary.op == TACKY_L_NOT) {
    TackyUnary tu = ti.unary;
    ti.type = TACKY_BINARY;
    ti.binary = (TackyBinary){
        .op = TACKY_EQUAL,
        .left = (TackyVal){.type = TACKY_CONST, .const_val = 0},
        .right = tu.src,
        .dst = tu.dst,
    };
    AppendArmBinary(arena, af, ti);
    return;
  }
  Mov mov;
  mov.src = TackyValToArmVal(ti.unary.src);
  mov.dst = (Operand){.type = REGISTER, .reg = W11};
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV, .mov = mov}));
  ArmUnary unary = (ArmUnary){.op = TackyUnaryOpToArm(ti.unary.op), .reg = W11};
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = UNARY, .unary = unary}));
  mov.src = (Operand){.type = REGISTER, .reg = W11};
  mov.dst = TackyValToArmVal(ti.unary.dst);
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV, .mov = mov}));
}

void AppendArmRemainder(Arena* arena, ArmFunction* af, TackyInstruction ti) {
  Mov mov;
  mov.src = TackyValToArmVal(ti.binary.left);
  mov.dst = (Operand){.type = REGISTER, .reg = W11};
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV, .mov = mov}));
  mov.src = TackyValToArmVal(ti.binary.right);
  mov.dst.reg = W12;
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV, .mov = mov}));
  LIST_APPEND(arena, af->instructions,
              ((Instruction){
                  .type = BINARY,
                  .binary = (ArmBinary){
                      .op = A_DIVIDE, .left = W11, .right = W12, .dst = W13}}));
  LIST_APPEND(
      arena, af->instructions,
      ((Instruction){
          .type = MSUB,
          .msub = (ArmMsub){.dst = W13, .left = W11, .right = W12, .m = W13}}));
  mov.src = (Operand){.type = REGISTER, .reg = W13};
  mov.dst = TackyValToArmVal(ti.binary.dst);
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV, .mov = mov}));
}

ArmCC GetArmCC(TackyBinaryOp op) {
  switch (op) {
    case TACKY_GE_EQUAL:
      return B_GE;
    case TACKY_LE_EQUAL:
      return B_LE;
    case TACKY_LESS_THAN:
      return B_L;
    case TACKY_GREATER_THAN:
      return B_G;
    case TACKY_EQUAL:
      return B_E;
    case TACKY_NOT_EQUAL:
      return B_NE;
    default:
      fprintf(stderr, "Invalid op for GetArmCC\n");
      exit(2);
  }
}

void AppendArmBinary(Arena* arena, ArmFunction* af, TackyInstruction ti) {
  if (ti.binary.op == TACKY_REMAINDER) {
    AppendArmRemainder(arena, af, ti);
    return;
  }
  Mov mov;
  mov.src = TackyValToArmVal(ti.binary.left);
  mov.dst = (Operand){.type = REGISTER, .reg = W11};
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV, .mov = mov}));
  mov.src = TackyValToArmVal(ti.binary.right);
  mov.dst.reg = W12;
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV, .mov = mov}));
  LIST_APPEND(
      arena, af->instructions,
      ((Instruction){.type = BINARY,
                     .binary = (ArmBinary){.op = ToArmBinaryOp(ti.binary.op),
                                           .left = W11,
                                           .right = W12,
                                           .dst = W12}}));
  /* For comparing operations, move results instructions to W12 */
  if (af->instructions->items[af->instructions->length - 1].binary.op ==
      A_CMP) {
    LIST_APPEND(arena, af->instructions,
                ((Instruction){.type = SET_CC,
                               .set_cc = (SetCC){
                                   .reg = W12,
                                   .cc = GetArmCC(ti.binary.op),
                               }}));
  }
  mov.src = (Operand){.type = REGISTER, .reg = W12};
  mov.dst = TackyValToArmVal(ti.binary.dst);
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV, .mov = mov}));
}

void AppendTackyJmp(Arena* arena, ArmFunction* af, TackyInstruction ti) {
  Instruction instr = (Instruction){
      .type = CMP_BRANCH,
  };
  switch (ti.type) {
    case TACKY_JMP:
      instr.type = BRANCH;
      instr.branch.cc = B_NO_CC;
      strcpy(instr.branch.label, ti.jump_cond.target);
      LIST_APPEND(arena, af->instructions, instr);
      return;
    case TACKY_JMP_Z:
      instr.cmp_branch = (CompareBranch){
          .branch =
              (Branch){
                  .cc = B_Z,
              },
          .reg = W13,
      };
      strcpy(instr.cmp_branch.branch.label, ti.jump_cond.target);
      break;
    case TACKY_JMP_NZ:
      instr.cmp_branch = (CompareBranch){
          .branch =
              (Branch){
                  .cc = B_NZ,
              },
          .reg = W13,
      };
      strcpy(instr.cmp_branch.branch.label, ti.jump_cond.target);
      break;
    default:
      fprintf(stderr, "unexpected jmp operation\n");
      exit(2);
  }
  // notably we throw the cmp val into a work register.
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV,
                             .mov = (Mov){
                                 .src = TackyValToArmVal(ti.jump_cond.val),
                                 .dst =
                                     (Operand){
                                         .type = REGISTER,
                                         .reg = W13,
                                     },
                             }}));
  LIST_APPEND(arena, af->instructions, instr);
}

void AppendTackyCopy(Arena* arena, ArmFunction* af, TackyCopy copy) {
  // have to write to a temp register first to ensure we write to
  // stack correctly.
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV,
                             .mov = (Mov){.src = TackyValToArmVal(copy.src),
                                          .dst = (Operand){
                                              .reg = W13,
                                          }}}));
  LIST_APPEND(arena, af->instructions,
              ((Instruction){.type = MOV,
                             .mov = (Mov){
                                 .src =
                                     (Operand){
                                         .reg = W13,
                                     },
                                 .dst = TackyValToArmVal(copy.dst),
                             }}));
}

void AppendTackyLabel(Arena* arena, ArmFunction* af, labelStr label) {
  Instruction i = (Instruction){
      .type = LABEL,
  };
  strcpy(i.label.identifier, label);
  LIST_APPEND(arena, af->instructions, i);
}

void AppendTackyFunCall(Arena* a, ArmFunction* af, TackyFunCall fun_call) {
  Register* regs = (Register[]){W0, W1, W2, W3, W4, W5, W6, W7};
  for (int i = 0; i < fun_call.args->length; ++i) {
    if (i < 8) {
      LIST_APPEND(
          a, af->instructions,
          ((Instruction){.type = MOV,
                         .mov = (Mov){
                             .src = TackyValToArmVal(fun_call.args->items[i]),
                             .dst = (Operand){.type = REGISTER, .reg = regs[i]},
                         }}));
      continue;
    }
    LIST_APPEND(
        a, af->instructions,
        ((Instruction){
            .type = MOV,
            .mov =
                (Mov){.src = TackyValToArmVal(fun_call.args->items[i]),
                      .dst = (Operand){
                          .type = MEM,
                          .mem = (Mem){.base = SP, .offset = (i - 8) * 4}}}}));
  }

  Instruction c = {.type = CALL, .call = {}};
  c.call.identifier = arena_alloc(a, strlen(fun_call.identifier) + 1);
  sprintf(c.call.identifier, "%s", fun_call.identifier);
  LIST_APPEND(a, af->instructions, c);
  Operand dst = TackyValToArmVal(fun_call.dst);
  Instruction mv_res = {
      .type = MOV, .mov = {.src = {.type = REGISTER, .reg = W0}, .dst = dst}};
  LIST_APPEND(a, af->instructions, mv_res);
}

void AppendArmInstruction(Arena* arena, ArmFunction* arm_func,
                          TackyInstruction t_instr) {
  switch (t_instr.type) {
    case TACKY_RETURN: {
      Mov mov;
      mov.src = TackyValToArmVal(t_instr.return_val);
      mov.dst = (Operand){.type = REGISTER, .reg = W0};
      LIST_APPEND(arena, arm_func->instructions,
                  ((Instruction){.type = MOV, .mov = mov}));
      LIST_APPEND(arena, arm_func->instructions,
                  ((Instruction){.type = DEALLOC_STACK}));
      LIST_APPEND(arena, arm_func->instructions,
                  ((Instruction){.type = EPILOGUE}));
      LIST_APPEND(arena, arm_func->instructions, ((Instruction){.type = RET}));
      return;
    }
    case TACKY_UNARY:
      AppendArmUnary(arena, arm_func, t_instr);
      return;
    case TACKY_BINARY:
      AppendArmBinary(arena, arm_func, t_instr);
      return;
    case TACKY_COPY:
      AppendTackyCopy(arena, arm_func, t_instr.copy);
      return;
    case TACKY_JMP_Z:
    case TACKY_JMP_NZ:
    case TACKY_JMP:
      AppendTackyJmp(arena, arm_func, t_instr);
      return;
    case TACKY_LABEL:
      AppendTackyLabel(arena, arm_func, t_instr.label);
      return;
    case TACKY_FUN_CALL:
      AppendTackyFunCall(arena, arm_func, t_instr.fun);
      return;
    default:
      fprintf(stderr, "unexpected tacky instruction conversion to ARM\n");
      exit(2);
  }
}

ArmFunction* ToArmFunctionFromTacky(Arena* arena, TackyFunction* tacky_fun) {
  ArmFunction* arm_fun;
  arm_fun = arena_alloc(arena, sizeof(ArmFunction));
  arm_fun->name = tacky_fun->identifier;
  arm_fun->instructions = arena_alloc(arena, sizeof(InstructionList));
  Register* regs = (Register[]){W0, W1, W2, W3, W4, W5, W6, W7};
  for (int i = 0; i < tacky_fun->params->length; ++i) {
    Instruction n;
    if (i < 8) {
      n = (Instruction){.type = MOV,
                        .mov = {.src =
                                    {
                                        .type = REGISTER,
                                        .reg = regs[i],
                                    },
                                .dst = {
                                    .type = PSEUDO,
                                }}};
    } else {
      n = (Instruction){.type = MOV,
                        .mov = {.src = {.type = MEM,
                                        .mem =
                                            {
                                                .base = X29,
                                                .offset = 16 + 4 * (i - 8),
                                            }},
                                .dst = {
                                    .type = PSEUDO,
                                }}};
    }
    sprintf(n.mov.dst.identifier, "%s", tacky_fun->params->items[i]);
    LIST_APPEND(arena, arm_fun->instructions, n);
  }
  for (int i = 0; i < tacky_fun->instructions->length; ++i) {
    AppendArmInstruction(arena, arm_fun, tacky_fun->instructions->items[i]);
  }
  return arm_fun;
}

ArmProgram* TranslateTacky(Arena* arena, TackyProgram* tacky_program) {
  ArmProgram* arm_program = arena_alloc(arena, sizeof(ArmProgram));
  arm_program->functions = arena_alloc(arena, sizeof(ArmFunctionList));
  for (int i = 0; i < tacky_program->functions->length; ++i) {
    LIST_APPEND(
        arena, arm_program->functions,
        ToArmFunctionFromTacky(arena, tacky_program->functions->items[i]));
  }
  return arm_program;
}

int GetVarNum(Arena* scratch, char** identifiers, int* size, char* match) {
  for (int i = 0; i < *size; ++i) {
    if (strcmp(identifiers[i], match) == 0) {
      return i + 1;
    }
  }
  if (*size == 100) {
    fprintf(stderr, "too many variables in a function");
    exit(2);
  }
  char* copy = arena_alloc(scratch, sizeof(char) * strlen(match) + 1);
  identifiers[(*size)++] = strcpy(copy, match);
  return *size;
}

void ReplaceFunctionPseudoRegisters(Arena* scratch, char** identifiers,
                                    int* size, ArmFunction* fun) {
  for (int i = 0; i < fun->instructions->length; ++i) {
    Instruction* instruction = fun->instructions->items + i;
    if (instruction->type == MOV) {
      if (instruction->mov.src.type == PSEUDO) {
        int pos = GetVarNum(scratch, identifiers, size,
                            instruction->mov.src.identifier);
        instruction->mov.src =
            (Operand){.type = MEM, .mem = (Mem){.base = X29, -pos * 4}};
      }
      if (instruction->mov.dst.type == PSEUDO) {
        int pos = GetVarNum(scratch, identifiers, size,
                            instruction->mov.dst.identifier);
        instruction->mov.dst =
            (Operand){.type = MEM, .mem = (Mem){.base = X29, -pos * 4}};
      }
    }
  }
}

int ReplacePseudoRegisters(Arena* scratch, ArmFunction* fun) {
  char** identifiers = arena_alloc(scratch, sizeof(char*) * 100);
  int size = 0;
  ReplaceFunctionPseudoRegisters(scratch, identifiers, &size, fun);
  return size;
}

int max(int a, int b) {
  if (a > b) {
    return a;
  }
  return b;
}

// Since you cannot mov between to stack addresses, use a scratch register as
// an intermediary. Also add the instruction to allocate stack and deallocate
// stack.
void UpdateInstructions(Arena* arena, ArmFunction* func, int num_local_vars) {
  InstructionList* next_list_instr =
      arena_alloc(arena, sizeof(InstructionList));
  LIST_APPEND(arena, next_list_instr, ((Instruction){.type = PROLOGUE}));
  LIST_APPEND(arena, next_list_instr, (Instruction){});
  for (int i = 0; i < func->instructions->length; ++i) {
    Instruction next = func->instructions->items[i];
    if (next.type == MOV && next.mov.src.type == MEM &&
        next.mov.dst.type == MEM) {
      next.type = LDR;
      Instruction after;
      after.type = STR;
      after.mov.src = (Operand){.type = REGISTER, .reg = W10};
      after.mov.dst = next.mov.dst;
      next.mov.dst = (Operand){.type = REGISTER, .reg = W10};
      LIST_APPEND(arena, next_list_instr, next);
      LIST_APPEND(arena, next_list_instr, after);
    } else if (next.type == MOV) {
      if (next.mov.src.type == MEM) {
        next.type = LDR;
      } else if (next.mov.dst.type == MEM) {
        if (next.mov.src.type == IMM) {
          next.type = LDR;
          Instruction after;
          after.type = STR;
          after.mov.src = (Operand){.type = REGISTER, .reg = W10};
          after.mov.dst = next.mov.dst;
          next.mov.dst = (Operand){.type = REGISTER, .reg = W10};
          LIST_APPEND(arena, next_list_instr, next);
          LIST_APPEND(arena, next_list_instr, after);
          continue;
        }
        next.type = STR;
      } else if (next.mov.src.type == IMM) {
        // TODO: actually check if it can fit a move...
        next.type = LDR;
      }
      LIST_APPEND(arena, next_list_instr, next);
    } else {
      LIST_APPEND(arena, next_list_instr, next);
    }
  }
  next_list_instr->items[1] = (Instruction){
      .type = ALLOC_STACK, .alloc_stack = (AllocStack){.size = num_local_vars}};

  // epilogue
  for (int i = 0; i < next_list_instr->length; ++i) {
    if (next_list_instr->items[i].type == DEALLOC_STACK) {
      next_list_instr->items[i].alloc_stack = (AllocStack){
          .size = num_local_vars,
      };
    }
  }
  func->instructions = next_list_instr;
}

void InstructionFixUp(Arena* arena, ArmProgram* arm_program) {
  Arena scratch = allocate_arena(DEFAULT_MEM);
  for (int i = 0; i < arm_program->functions->length; ++i) {
    // scratch.next_ptr += 10;
    int num_local_vars =
        ReplacePseudoRegisters(&scratch, arm_program->functions->items[i]);
    UpdateInstructions(arena, arm_program->functions->items[i], num_local_vars);
  }
  arena_release(&scratch);
}

char* GetRegisterStr(Register reg) {
  switch (reg) {
    case W0:
      return "W0";
    case W11:
      return "W11";
    case W12:
      return "W12";
    case W13:
      return "W13";
    case W10:
      return "W10";
    case X29:
      return "X29";
    case SP:
      return "SP";
    default:
      fprintf(stderr, "unexpected register?, crashing \n");
      exit(2);
  }
}

void WriteRegister(Register reg, FILE* asm_f) {
  switch (reg) {
    case W0:
      fprintf(asm_f, "W0");
      return;
    case W1:
      fprintf(asm_f, "W1");
      return;
    case W2:
      fprintf(asm_f, "W2");
      return;
    case W3:
      fprintf(asm_f, "W3");
      return;
    case W4:
      fprintf(asm_f, "W4");
      return;
    case W5:
      fprintf(asm_f, "W5");
      return;
    case W6:
      fprintf(asm_f, "W6");
      return;
    case W7:
      fprintf(asm_f, "W7");
      return;
    case W11:
      fprintf(asm_f, "W11");
      return;
    case W12:
      fprintf(asm_f, "W12");
      return;
    case W13:
      fprintf(asm_f, "W13");
      return;
    case W10:
      fprintf(asm_f, "W10");
      return;
    case X29:
      fprintf(asm_f, "X29");
      return;
    case SP:
      fprintf(asm_f, "SP");
      return;
  }
}

void WriteOperand(Operand op, FILE* asm_f) {
  switch (op.type) {
    case REGISTER:
      WriteRegister(op.reg, asm_f);
      return;
    case IMM:
      // TODO: add precise handling for ARM constants
      fprintf(asm_f, "=%d", op.imm);
      return;
    case MEM:
      fprintf(asm_f, "[");
      WriteRegister(op.mem.base, asm_f);
      fprintf(asm_f, ", #%d]", op.mem.offset);
      return;
  }
}

void WriteTwoOperands(Operand src, Operand dst, FILE* f) {
  WriteOperand(dst, f);
  fprintf(f, ",    ");
  WriteOperand(src, f);
  fprintf(f, "\n");
}

int RoundStackSize(int size) {
  if (size % 2 == 1) {
    ++size;
  }
  return size;
}

char* ToUnaryOpStr(UnaryOperator op) {
  switch (op) {
    case NEG:
      return "NEG";
    case NOT:
      return "MVN";
  }
}

void WriteUnary(ArmUnary unary, FILE* asm_f) {
  fprintf(asm_f, "%*s%s  %s,  %s", ASM_PADDING, "", ToUnaryOpStr(unary.op),
          GetRegisterStr(unary.reg), GetRegisterStr(unary.reg));
}

char* ToBinaryOpStr(BinaryOperator op) {
  switch (op) {
    case A_ADD:
      return "ADD";
    case A_SUBTRACT:
      return "SUB";
    case A_DIVIDE:
      return "SDIV";
    case A_MULTIPLY:
      return "MUL";
    case A_OR:
      return "ORR";
    case A_XOR:
      return "EOR";
    case A_AND:
      return "AND";
    case A_LSHIFT:
      return "LSL";
    case A_RSHIFT:
      return "ASR";
    case A_CMP:
      return "CMP";
    default:
      fprintf(stderr, "unexpected arm binary op\n");
      exit(2);
  }
}

void WriteBinary(ArmBinary binary, FILE* asm_f) {
  char cmp_reg[20];
  // no destination needed for CMP, so only add the destination
  // for non-CMP operations.
  if (binary.op != A_CMP) {
    strncpy(cmp_reg, GetRegisterStr(binary.dst), 16);
    strcat(cmp_reg, ",  ");
  }
  fprintf(asm_f, "%*s%s  %s%s,  %s", ASM_PADDING, "", ToBinaryOpStr(binary.op),
          cmp_reg, GetRegisterStr(binary.left), GetRegisterStr(binary.right));
}

void WriteMsub(ArmMsub msub, FILE* asm_f) {
  fprintf(asm_f, "%*sMSUB  %s,  %s,  %s,  %s", ASM_PADDING, "",
          GetRegisterStr(msub.dst), GetRegisterStr(msub.right),
          GetRegisterStr(msub.m), GetRegisterStr(msub.left));
}

char* GetCcStr(ArmCC cc) {
  switch (cc) {
    case B_G:
      return "GT";
    case B_GE:
      return "GE";
    case B_E:
      return "EQ";
    case B_L:
      return "LT";
    case B_LE:
      return "LE";
    case B_NE:
      return "NE";
    case B_Z:
      return "EQ";
    case B_NZ:
      return "NE";
    case B_NO_CC:
      return "";
    default:
      fprintf(stderr, "unexpected CC, can't translate\n");
      exit(2);
  }
}

void WriteArmSetCC(FILE* asm_f, SetCC set_cc) {
  fprintf(asm_f, "%*sCSET %s, %s\n", ASM_PADDING, "",
          GetRegisterStr(set_cc.reg), GetCcStr(set_cc.cc));
}

void WriteArmBranch(FILE* asm_f, Branch branch) {
  if (branch.cc == B_NO_CC) {
    fprintf(asm_f, "%*sB _%s\n", ASM_PADDING, "", branch.label);
    return;
  }
  fprintf(asm_f, "%*sB.%s _%s\n", ASM_PADDING, "", GetCcStr(branch.cc),
          branch.label);
}

char* GetBranchCcStr(ArmCC arm_cc) {
  switch (arm_cc) {
    case B_Z:
      return "Z";
    case B_NZ:
      return "NZ";
  }
  fprintf(stderr, "Invalid Branch Condition code\n");
  exit(2);
}

void WriteCmpBranch(FILE* asm_f, CompareBranch c_branch) {
  fprintf(asm_f, "%*sCB%s  %s, _%s \n", ASM_PADDING, "",
          GetBranchCcStr(c_branch.branch.cc), GetRegisterStr(c_branch.reg),
          c_branch.branch.label);
}

void WriteInstruction(Instruction* instruction, FILE* asm_f) {
  switch (instruction->type) {
    case ALLOC_STACK:
      fprintf(asm_f, "%*sSUB  sp, sp, #%d\n", ASM_PADDING, "",
              RoundStackSize(instruction->alloc_stack.size) * VAR_SIZE);
      return;
    case DEALLOC_STACK:
      fprintf(asm_f, "%*sADD  sp, sp, #%d\n", ASM_PADDING, "",
              RoundStackSize(instruction->alloc_stack.size) * VAR_SIZE);
      return;
    case MOV:
      fprintf(asm_f, "%*sMOV  ", ASM_PADDING, "");
      WriteTwoOperands(instruction->mov.src, instruction->mov.dst, asm_f);
      return;
    case LDR:
      fprintf(asm_f, "%*sLDR  ", ASM_PADDING, "");
      WriteTwoOperands(instruction->mov.src, instruction->mov.dst, asm_f);
      return;
    case STR:
      fprintf(asm_f, "%*sSTR  ", ASM_PADDING, "");
      WriteTwoOperands(instruction->mov.dst, instruction->mov.src, asm_f);
      return;
    case UNARY:
      WriteUnary(instruction->unary, asm_f);
      fprintf(asm_f, "\n");
      return;
    case BINARY:
      WriteBinary(instruction->binary, asm_f);
      fprintf(asm_f, "\n");
      return;
    case MSUB:
      WriteMsub(instruction->msub, asm_f);
      fprintf(asm_f, "\n");
      return;
    case RET:
      fprintf(asm_f, "%*sRET\n", ASM_PADDING, "");
      return;
    case SET_CC:
      WriteArmSetCC(asm_f, instruction->set_cc);
      return;
    case BRANCH:
      WriteArmBranch(asm_f, instruction->branch);
      return;
    case LABEL:
      fprintf(asm_f, "_%s:\n", instruction->label.identifier);
      return;
    case CMP_BRANCH:
      WriteCmpBranch(asm_f, instruction->cmp_branch);
      return;
    case CALL:
      fprintf(asm_f, "%*sBL _%s\n", ASM_PADDING, "", instruction->call.identifier);
      return;
    case EPILOGUE:
      fprintf(asm_f, "%*sLDP x29, x30, [sp], #16\n", ASM_PADDING, "");
      return;
    case PROLOGUE:
      fprintf(asm_f, "%*sSTP x29, x30, [sp, #-16]!\n", ASM_PADDING, "");
      fprintf(asm_f, "%*sMOV  x29, sp\n", ASM_PADDING, "");
      return;
    default:
      fprintf(stderr, "failed to write instruction, unknown translation\n");
      exit(2);
  }
}

void WriteFunctionDef(ArmFunction* function, FILE* asm_f) {
  fprintf(asm_f, "        .globl _%s\n", function->name);
  fprintf(asm_f, "_%s:\n", function->name);
  for (int i = 0; i < function->instructions->length; ++i) {
    WriteInstruction(&function->instructions->items[i], asm_f);
  }
}

void WriteArmAssembly(ArmProgram* program, char* s_file) {
  FILE* asm_f = fopen(s_file, "w");
  for (int i = 0; i < program->functions->length; ++i) {
    WriteFunctionDef(program->functions->items[i], asm_f);
  }
  fclose(asm_f);
}
