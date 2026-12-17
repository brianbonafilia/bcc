#include "ir_gen.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "arena.h"
#include "parser.h"

int tmp_count = 0;
int cond_label_count = 0;

TackyVal EmitTacky(Arena* arena, Exp* exp, TackyFunction* tf);
bool EmitTackyBlock(Arena* arena, Block* block, TackyFunction* tf);
void EmitJump(Arena* a, char* label, TackyFunction* tf);
void EmitTackyDeclaration(Arena* a, Declaration* d, TackyFunction* tf);
bool EmitTackyStatement(Arena* a, Statement* s, TackyFunction* tf);
void EmitBreakJump(Arena* a, char* label, TackyFunction* tf);

// Assumes no allocations concurrently.
void AppendInstruction(Arena* arena, TackyFunction* tf,
                       TackyInstruction instr) {
  if (tf->instructions == NULL) {
    tf->instructions = arena_alloc(arena, sizeof(TackyInstructionList));
  }
  LIST_APPEND(arena, tf->instructions, instr);
}

TackyUnaryOp ConvertOp(UnaryOp op) {
  switch (op) {
    case COMPLEMENT:
      return TACKY_COMPLEMENT;
    case NEGATE:
      return TACKY_NEGATE;
    case LOGICAL_NOT:
      return TACKY_L_NOT;
    default:
      fprintf(stderr, "bad unary op found\n");
      exit(2);
  }
}

TackyBinaryOp ConvertBinaryOp(BinaryOp op) {
  switch (op) {
    case ADD:
      return TACKY_ADD;
    case SUBTRACT:
      return TACKY_SUBTRACT;
    case MULTIPLY:
      return TACKY_MULTIPLY;
    case DIVIDE:
      return TACKY_DIVIDE;
    case REMAINDER:
      return TACKY_REMAINDER;
    case OR:
      return TACKY_OR;
    case XOR:
      return TACKY_XOR;
    case AND:
      return TACKY_AND;
    case RIGHT_SHIFT:
      return TACKY_RSHIFT;
    case LEFT_SHIFT:
      return TACKY_LSHIFT;
    case LESS_OR_EQUAL:
      return TACKY_LE_EQUAL;
    case LESS_THAN:
      return TACKY_LESS_THAN;
    case GREATER_THAN:
      return TACKY_GREATER_THAN;
    case GREATER_OR_EQUAL:
      return TACKY_GE_EQUAL;
    case EQUAL:
      return TACKY_EQUAL;
    case NOT_EQUAL:
      return TACKY_NOT_EQUAL;
    default:
      fprintf(stderr, "Unexpected binary op type: %d\n", op);
      exit(1);
  }
}

TackyBinaryOp BinaryAssignmentOp(AssignmentType a) {
  switch (a) {
    case A_MODULO_EQUALS:
      return TACKY_REMAINDER;
    case A_PLUS_EQUALS:
      return TACKY_ADD;
    case A_MULTIPLY_EQUALS:
      return TACKY_MULTIPLY;
    case A_DIVIDE_EQUALS:
      return TACKY_DIVIDE;
    case A_MINUS_EQUALS:
      return TACKY_SUBTRACT;
    case A_AND_EQUALS:
      return TACKY_AND;
    case A_OR_EQUALS:
      return TACKY_OR;
    case A_XOR_EQUALS:
      return TACKY_XOR;
    case A_L_SHIFT_EQUALS:
      return TACKY_LSHIFT;
    case A_R_SHIFT_EQUALS:
      return TACKY_RSHIFT;
    default:
      fprintf(stderr, "Unexpected assignment type\n");
      exit(1);
  }
}

bool ShouldExpandBinary(Exp* exp) {
  assert(exp->type == eBinaryExp);
  switch (exp->binary_exp.op) {
    case LOGICAL_AND:
    case LOGICAL_OR:
      return true;
    default:
      return false;
  }
}

void AssignIfJmpLabel(IfJumpType t, char* dst) {
  switch (t) {
    case I_JMP_ELSE:
      snprintf(dst, 20, "else_%d", cond_label_count++);
      return;
    case I_JMP_END:
      snprintf(dst, 20, "end_%d", cond_label_count++);
      return;
    default:
      fprintf(stderr, "unexpected if jmp type\n");
      exit(1);
  }
}

void AssignLabel(BinaryOp op, char* dst) {
  switch (op) {
    case LOGICAL_AND:
      snprintf(dst, 20, "false_%d", cond_label_count++);
      return;
    case LOGICAL_OR:
      snprintf(dst, 20, "true_%d", cond_label_count++);
      return;
    default:
      fprintf(stderr, "bad label op code\n");
      exit(2);
  }
}

void BuildBinaryJmp(BinaryOp op, TackyInstruction* jmp) {
  if (op == LOGICAL_AND) {
    jmp->type = TACKY_JMP_Z;
    return;
  }
  if (op == LOGICAL_OR) {
    jmp->type = TACKY_JMP_NZ;
    return;
  }
  fprintf(stderr, "unexpected jmp op call\n");
  exit(2);
}

// this is for logical AND and OR, in which we need to potentially
// short circuit.
TackyVal ExpandBinaryExp(Arena* arena, BinaryExp exp, TackyFunction* tf) {
  // evaluate the expression on left and jump to end if false.
  TackyInstruction jmp;
  BuildBinaryJmp(exp.op, &jmp);
  jmp.jump_cond.val = EmitTacky(arena, exp.left, tf);
  AssignLabel(exp.op, jmp.jump_cond.target);
  AppendInstruction(arena, tf, jmp);
  // do the same for the right. reusing jmp.
  jmp.jump_cond.val = EmitTacky(arena, exp.right, tf);
  AppendInstruction(arena, tf, jmp);
  // if we make it this far, mark as true if AND false if OR. and jump to end
  TackyInstruction copy = {
      .type = TACKY_COPY,
      .copy = (TackyCopy){.src =
                              (TackyVal){
                                  .type = TACKY_CONST,
                                  .const_val = exp.op == LOGICAL_AND ? 1 : 0,
                              },
                          .dst = (TackyVal){
                              .type = TACKY_VAR,
                          }}};
  sprintf(copy.copy.dst.identifier, "tmp.%d", tmp_count++);
  AppendInstruction(arena, tf, copy);
  TackyInstruction endJump;
  endJump.type = TACKY_JMP;
  snprintf(endJump.jump_cond.target, 20, "end_%d", cond_label_count++);
  AppendInstruction(arena, tf, endJump);

  TackyInstruction label;
  label.type = TACKY_LABEL;
  strcpy(label.label, jmp.label);
  AppendInstruction(arena, tf, label);
  // for the fail case mark as result as zero.
  copy.copy.src.const_val = exp.op == LOGICAL_AND ? 0 : 1;
  AppendInstruction(arena, tf, copy);
  strcpy(label.label, endJump.label);
  AppendInstruction(arena, tf, label);
  return copy.copy.dst;
}

TackyVal EmitUnaryAssignment(Arena* a, Exp* exp, TackyFunction* tf) {
  TackyVal src = EmitTacky(a, exp->unary_exp.exp, tf);
  TackyBinaryOp op;
  switch (exp->unary_exp.op_type) {
    case PRE_INCREMENT:
      op = TACKY_ADD;
      break;
    case PRE_DECREMENT:
      op = TACKY_SUBTRACT;
      break;
    default:
      fprintf(stderr, "unexpected unary assignment op\n");
      exit(1);
  }
  // Add or subtract one, then throw it back into the src.
  TackyInstruction instr = {.type = TACKY_BINARY,
                            .binary = (TackyBinary){.op = op,
                                                    .left = src,
                                                    .right =
                                                        (TackyVal){
                                                            .type = TACKY_CONST,
                                                            .const_val = 1,
                                                        },
                                                    .dst = src}};
  AppendInstruction(a, tf, instr);
  return src;
}

TackyVal EmitPostfixAssignment(Arena* a, Exp* exp, TackyFunction* tf) {
  TackyVal src = EmitTacky(a, exp->post_fix.exp, tf);
  TackyBinaryOp op;
  switch (exp->post_fix.op) {
    case POST_INCREMENT:
      op = TACKY_ADD;
      break;
    case POST_DECREMENT:
      op = TACKY_SUBTRACT;
      break;
    default:
      fprintf(stderr, "unexpected unary assignment op\n");
      exit(1);
  }
  TackyVal dst = {.type = TACKY_VAR};
  sprintf(dst.identifier, "tmp.%d", tmp_count++);
  TackyInstruction copy_instr = {.type = TACKY_COPY,
                                 .copy = (TackyCopy){
                                     .src = src,
                                     .dst = dst,
                                 }};
  AppendInstruction(a, tf, copy_instr);
  // Add or subtract one, then throw it back into the src.
  TackyInstruction instr = {.type = TACKY_BINARY,
                            .binary = (TackyBinary){.op = op,
                                                    .left = src,
                                                    .right =
                                                        (TackyVal){
                                                            .type = TACKY_CONST,
                                                            .const_val = 1,
                                                        },
                                                    .dst = src}};
  AppendInstruction(a, tf, instr);
  return dst;
}

TackyVal EmitTacky(Arena* arena, Exp* exp, TackyFunction* tf) {
  switch (exp->type) {
    case eConst: {
      TackyVal const_val = {.type = TACKY_CONST, .const_val = exp->const_val};
      return const_val;
    }
    case eConditional: {
      TackyVal c = EmitTacky(arena, exp->conditional_exp.cond, tf);
      TackyInstruction t_instr = {.type = TACKY_JMP_Z,
                                  .jump_cond = (JumpCond){
                                      .val = c,
                                  }};
      AssignIfJmpLabel(I_JMP_ELSE, t_instr.jump_cond.target);
      AppendInstruction(arena, tf, t_instr);
      char* else_label = strdup(t_instr.jump_cond.target);
      TackyVal if_val = EmitTacky(arena, exp->conditional_exp.left, tf);
      TackyVal result = {.type = TACKY_VAR};
      sprintf(result.identifier, "tmp.%d", tmp_count++);
      t_instr =
          (TackyInstruction){.type = TACKY_COPY,
                             .copy = (TackyCopy){.src = if_val, .dst = result}};
      AppendInstruction(arena, tf, t_instr);
      t_instr = (TackyInstruction){
          .type = TACKY_JMP,
      };
      AssignIfJmpLabel(I_JMP_END, t_instr.label);
      char* end_label = strdup(t_instr.label);
      AppendInstruction(arena, tf, t_instr);
      t_instr = (TackyInstruction){.type = TACKY_LABEL};
      snprintf(t_instr.label, 20, "%s", else_label);
      AppendInstruction(arena, tf, t_instr);
      TackyVal else_val = EmitTacky(arena, exp->conditional_exp.right, tf);
      t_instr = (TackyInstruction){
          .type = TACKY_COPY,
          .copy = (TackyCopy){.src = else_val, .dst = result}};
      AppendInstruction(arena, tf, t_instr);
      t_instr = (TackyInstruction){.type = TACKY_LABEL};
      snprintf(t_instr.label, 20, "%s", end_label);
      AppendInstruction(arena, tf, t_instr);
      free(end_label);
      free(else_label);
      return result;
    }
    case eUnaryExp: {
      if (IsUnaryAssignment(exp->unary_exp.op_type)) {
        return EmitUnaryAssignment(arena, exp, tf);
      }
      TackyVal src = EmitTacky(arena, exp->unary_exp.exp, tf);
      TackyVal dst = {.type = TACKY_VAR};
      sprintf(dst.identifier, "tmp.%d", tmp_count++);
      TackyUnaryOp op = ConvertOp(exp->unary_exp.op_type);
      TackyInstruction t_instr = {.type = TACKY_UNARY,
                                  .unary.op = op,
                                  .unary.src = src,
                                  .unary.dst = dst};
      AppendInstruction(arena, tf, t_instr);
      return dst;
    }
    case ePostFix:
      return EmitPostfixAssignment(arena, exp, tf);
    case eBinaryExp: {
      if (ShouldExpandBinary(exp)) {
        return ExpandBinaryExp(arena, exp->binary_exp, tf);
      }
      TackyVal left = EmitTacky(arena, exp->binary_exp.left, tf);
      TackyVal right = EmitTacky(arena, exp->binary_exp.right, tf);
      TackyVal dst = {.type = TACKY_VAR};
      sprintf(dst.identifier, "tmp.%d", tmp_count++);
      TackyBinaryOp op = ConvertBinaryOp(exp->binary_exp.op);
      TackyInstruction t_instr = {
          .type = TACKY_BINARY,
          .binary.op = op,
          .binary.left = left,
          .binary.right = right,
          .binary.dst = dst,
      };
      AppendInstruction(arena, tf, t_instr);
      return dst;
    }
    case eAssignment: {
      TackyVal right = EmitTacky(arena, exp->assignment.right, tf);
      TackyVal dst = {.type = TACKY_VAR};
      sprintf(dst.identifier, "%s", exp->assignment.left->identifier);
      TackyInstruction t_instr;
      if (exp->assignment.type == A_EQUALS) {
        t_instr = (TackyInstruction){
            .type = TACKY_COPY,
            .copy.src = right,
            .copy.dst = dst,
        };
      } else {
        TackyBinaryOp op = BinaryAssignmentOp(exp->assignment.type);
        t_instr = (TackyInstruction){
            .type = TACKY_BINARY,
            .binary.op = op,
            .binary.left = dst,
            .binary.right = right,
            .binary.dst = dst,
        };
      }
      AppendInstruction(arena, tf, t_instr);
      return dst;
    }
    case eVar: {
      TackyVal dst = {.type = TACKY_VAR};
      sprintf(dst.identifier, "%s", exp->identifier);
      return dst;
    }
    case eFunCall: {
      TackyInstruction t_instr = {
          .type = TACKY_FUN_CALL,
      };
      t_instr.fun.args = arena_alloc(arena, sizeof(TackyValList*));
      for (int i = 0; i < exp->fun_call.args->length; ++i) {
        LIST_APPEND(arena, t_instr.fun.args,
                    EmitTacky(arena, exp->fun_call.args->items[i], tf));
      }
      TackyVal dst = {.type = TACKY_VAR};
      sprintf(dst.identifier, "tmp.%d", tmp_count++);
      t_instr.fun.dst = dst;
      t_instr.fun.identifier =
          arena_alloc(arena, strlen(exp->fun_call.name) + 1);
      strcpy(t_instr.fun.identifier, exp->fun_call.name);
      AppendInstruction(arena, tf, t_instr);
      return dst;
    }
  }
}

void EmitStartLoopLabel(Arena* a, char* label, TackyFunction* tf) {
  TackyInstruction t_label = {
      .type = TACKY_LABEL,
  };
  snprintf(t_label.label, 20, "%s", label);
  AppendInstruction(a, tf, t_label);
}

void EmitContinueLoopLabel(Arena* a, char* label, TackyFunction* tf) {
  TackyInstruction t_label = {
      .type = TACKY_LABEL,
  };
  snprintf(t_label.label, 20, "c_%s", label);
  AppendInstruction(a, tf, t_label);
}

void EmitBreakLoopLabel(Arena* a, char* label, TackyFunction* tf) {
  TackyInstruction t_label = {
      .type = TACKY_LABEL,
  };
  snprintf(t_label.label, 20, "b_%s", label);
  AppendInstruction(a, tf, t_label);
}

void EmitJumpLoopCond(Arena* a, TackyInstrType t, TackyVal c, char* label,
                      TackyFunction* tf) {
  TackyInstruction t_instr = {.type = t,
                              .jump_cond = (JumpCond){
                                  .val = c,
                              }};
  snprintf(t_instr.jump_cond.target, 20, "%s", label);
  AppendInstruction(a, tf, t_instr);
}

void EmitJump(Arena* a, char* label, TackyFunction* tf) {
  TackyInstruction t_instr = {
      .type = TACKY_JMP,
  };
  snprintf(t_instr.label, 20, "%s", label);
  AppendInstruction(a, tf, t_instr);
}

void EmitTackySwitch(Arena* a, SwitchStatement* sw, TackyFunction* tf) {
  TackyVal cond = EmitTacky(a, sw->cond, tf);
  // TODO: since we only have ints let's work with that to start
  TackyVal dst = {.type = TACKY_VAR};
  sprintf(dst.identifier, "tmp.%d", tmp_count++);
  for (int i = 0; i < sw->cases->size; ++i) {
    TackyInstruction t_instr = {
        .type = TACKY_BINARY,
        .binary.op = TACKY_EQUAL,
        .binary.left = cond,
        .binary.right = (TackyVal){.type = TACKY_CONST,
                                   .const_val = sw->cases->list[i].val},
        .binary.dst = dst,
    };
    AppendInstruction(a, tf, t_instr);
    TackyInstruction t_jmp = {.type = TACKY_JMP_NZ,
                              .jump_cond = (JumpCond){.val = dst}};
    sprintf(t_jmp.jump_cond.target, "%s", sw->cases->list[i].label);
    AppendInstruction(a, tf, t_jmp);
  }
  if (sw->cases->has_default) {
    TackyInstruction t_jmp = {.type = TACKY_JMP,
                              .jump_cond = (JumpCond){.val = dst}};
    sprintf(t_jmp.jump_cond.target, "%s", sw->cases->default_label);
    AppendInstruction(a, tf, t_jmp);
  }
  EmitBreakJump(a, sw->identifier, tf);
  EmitTackyStatement(a, sw->body, tf);
  EmitBreakLoopLabel(a, sw->identifier, tf);
}

TackyVal EmitMaybeExp(Arena* a, Exp* exp, TackyFunction* tf) {
  if (exp != NULL) {
    return EmitTacky(a, exp, tf);
  }
  return (TackyVal){};
}

void EmitForInit(Arena* a, ForInit* for_init, TackyFunction* tf) {
  if (for_init->type == FI_EXP) {
    EmitMaybeExp(a, for_init->exp, tf);
    return;
  }
  EmitTackyDeclaration(a, for_init->dec, tf);
}

void EmitTackyForLoop(Arena* a, For* f, TackyFunction* tf) {
  EmitForInit(a, f->for_init, tf);
  EmitStartLoopLabel(a, f->identifier, tf);
  TackyVal v = EmitMaybeExp(a, f->cond, tf);
  char break_label[20];
  snprintf(break_label, 20, "b_%s", f->identifier);
  // no jumping out of loop if no cond is set.
  if (v.type != TACKY_NULL) {
    EmitJumpLoopCond(a, TACKY_JMP_Z, v, break_label, tf);
  }
  EmitTackyStatement(a, f->body, tf);
  EmitContinueLoopLabel(a, f->identifier, tf);
  EmitMaybeExp(a, f->post, tf);
  EmitJump(a, f->identifier, tf);
  EmitBreakLoopLabel(a, f->identifier, tf);
}

void EmitTackyWhile(Arena* a, While* w, TackyFunction* tf) {
  EmitContinueLoopLabel(a, w->identifier, tf);
  TackyVal v = EmitTacky(a, w->cond, tf);
  char break_label[20];
  snprintf(break_label, 20, "b_%s", w->identifier);
  EmitJumpLoopCond(a, TACKY_JMP_Z, v, break_label, tf);
  EmitTackyStatement(a, w->body, tf);
  char cont_label[20];
  snprintf(cont_label, 20, "c_%s", w->identifier);
  EmitJump(a, cont_label, tf);
  EmitBreakLoopLabel(a, w->identifier, tf);
}

void EmitTackyDoWhile(Arena* a, While* w, TackyFunction* tf) {
  EmitStartLoopLabel(a, w->identifier, tf);
  EmitTackyStatement(a, w->body, tf);
  EmitContinueLoopLabel(a, w->identifier, tf);
  TackyVal v = EmitTacky(a, w->cond, tf);
  EmitJumpLoopCond(a, TACKY_JMP_NZ, v, w->identifier, tf);
  EmitBreakLoopLabel(a, w->identifier, tf);
}

void EmitBreakJump(Arena* a, char* label, TackyFunction* tf) {
  char b_label[20];
  snprintf(b_label, 20, "b_%s", label);
  EmitJump(a, b_label, tf);
}

// EmitTackyStatement emits tacky code, and returns true if the statement is a
// return statement.
bool EmitTackyStatement(Arena* a, Statement* s, TackyFunction* tf) {
  switch (s->type) {
    case S_DO_WHILE:
      EmitTackyDoWhile(a, s->s_while, tf);
      return false;
    case S_WHILE:
      EmitTackyWhile(a, s->s_while, tf);
      return false;
    case S_FOR:
      EmitTackyForLoop(a, s->s_for, tf);
      return false;
    case S_SWITCH:
      EmitTackySwitch(a, s->s_switch, tf);
      return false;
    case S_CONTINUE: {
      char label[20];
      snprintf(label, 20, "c_%s", s->label_identifier);
      EmitJump(a, label, tf);
      return false;
    }
    case S_BREAK:
      EmitBreakJump(a, s->label_identifier, tf);
      return false;
    case S_BLOCK:
      return EmitTackyBlock(a, s->block, tf);
    case S_NULL:
      return false;
    case S_IF: {
      TackyVal c = EmitTacky(a, s->if_statement->cond, tf);
      TackyInstruction t_instr = {.type = TACKY_JMP_Z,
                                  .jump_cond = (JumpCond){
                                      .val = c,
                                  }};
      if (s->if_statement->has_else) {
        AssignIfJmpLabel(I_JMP_ELSE, t_instr.label);
        TackyInstruction t_jmp = {.type = TACKY_JMP};
        AssignIfJmpLabel(I_JMP_END, t_jmp.label);
        AppendInstruction(a, tf, t_instr);
        EmitTackyStatement(a, s->if_statement->statement, tf);
        AppendInstruction(a, tf, t_jmp);
        TackyInstruction t_label = {
            .type = TACKY_LABEL,
        };
        snprintf(t_label.label, 20, "%s", t_instr.label);
        AppendInstruction(a, tf, t_label);
        EmitTackyStatement(a, s->if_statement->else_statement, tf);
        // reuse label instr for end label
        snprintf(t_label.label, 20, "%s", t_jmp.label);
        AppendInstruction(a, tf, t_label);
        return false;
      }
      AssignIfJmpLabel(I_JMP_END, t_instr.label);
      AppendInstruction(a, tf, t_instr);
      EmitTackyStatement(a, s->if_statement->statement, tf);
      TackyInstruction t_label = {
          .type = TACKY_LABEL,
      };
      snprintf(t_label.label, 20, "%s", t_instr.label);
      AppendInstruction(a, tf, t_label);
      return false;
    }
    case S_GOTO: {
      TackyInstruction t_jmp = {
          .type = TACKY_JMP,
      };
      snprintf(t_jmp.label, 20, "%s", s->label_identifier);
      AppendInstruction(a, tf, t_jmp);
      return false;
    }
    case S_GOTO_LABEL: {
      TackyInstruction t_label = {
          .type = TACKY_LABEL,
      };
      snprintf(t_label.label, 20, "%s", s->goto_label->identifier);
      AppendInstruction(a, tf, t_label);
      return EmitTackyStatement(a, s->goto_label->statement, tf);
    }
    case S_DEFAULT: {
      TackyInstruction t_label = {
          .type = TACKY_LABEL,
      };
      snprintf(t_label.label, 20, "%s", s->s_default->identifier);
      AppendInstruction(a, tf, t_label);
      return EmitTackyStatement(a, s->s_default->statement, tf);
    }
    case S_CASE: {
      TackyInstruction t_label = {
          .type = TACKY_LABEL,
      };
      snprintf(t_label.label, 20, "%s", s->s_case->identifier);
      AppendInstruction(a, tf, t_label);
      return EmitTackyStatement(a, s->s_case->statement, tf);
    }
    case S_EXP:
      EmitTacky(a, s->exp, tf);
      return false;
    case S_RETURN: {
      TackyVal src = EmitTacky(a, s->exp, tf);
      TackyInstruction return_instr = {.type = TACKY_RETURN, .return_val = src};
      AppendInstruction(a, tf, return_instr);
      return true;
    }
    default:
      fprintf(stderr, "unexpected statement type\n");
      exit(1);
  }
}

void EmitTackyDeclaration(Arena* a, Declaration* d, TackyFunction* tf) {
  if (d->type == D_FUNCTION_DECL || d->init == NULL) {
    return;
  }
  TackyVal v = EmitTacky(a, d->init, tf);
  TackyVal dst = {.type = TACKY_VAR};
  sprintf(dst.identifier, "%s", d->identifier);
  TackyInstruction t_instr = {
      .type = TACKY_COPY,
      .copy.src = v,
      .copy.dst = dst,
  };
  AppendInstruction(a, tf, t_instr);
}

bool EmitTackyBlock(Arena* arena, Block* block, TackyFunction* tf) {
  bool return_last = false;
  for (int i = 0; i < block->list->length; ++i) {
    return_last = false;
    BlockItem* item = block->list->items[i];
    switch (item->type) {
      case B_DECLARATION:
        EmitTackyDeclaration(arena, item->declaration, tf);
        break;
      case B_STATEMENT:
        return_last = EmitTackyStatement(arena, item->statement, tf);
        break;
    }
  }
  return return_last;
}

TackyFunction* EmitTackyFunction(Arena* arena, Function* func) {
  TackyFunction* tf = arena_alloc(arena, sizeof(TackyFunction));
  tf->identifier = func->name;
  tf->params = func->params;
  // If a function doesn't end with a return statement, we will help out by
  // simply returning 0.
  if (!EmitTackyBlock(arena, func->body, tf)) {
    TackyInstruction ret = {
        .type = TACKY_RETURN,
        .return_val = (TackyVal){.type = TACKY_CONST, .const_val = 0},
    };
    AppendInstruction(arena, tf, ret);
  }
  return tf;
}

TackyProgram* EmitTackyProgram(Arena* arena, Program* program) {
  TackyProgram* pgrm = arena_alloc(arena, sizeof(TackyProgram));
  pgrm->functions = arena_alloc(arena, sizeof(TackyFunctionList));
  for (int i = 0; i < program->function_declarations->length; ++i) {
    if (program->function_declarations->items[i]->fun->body != NULL) {
      LIST_APPEND(arena, pgrm->functions,
                  EmitTackyFunction(
                      arena, program->function_declarations->items[i]->fun));
    }
  }
  return pgrm;
}
