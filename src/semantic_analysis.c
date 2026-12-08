//
// Created by Brian Bonafilia on 5/25/26.
//
#include "semantic_analysis.h"

#include <stdlib.h>
#include <string.h>

#include "parser.h"

#define DEFAULT_CASE_CAPACITY 32

const int default_capacity = 32;
int variable_count = 0;
int label_count = 0;
int case_count = 0;

void ResolveBlock(VariableMap* map, Block* block);
void AddBlockGotoLabels(VariableMap* map, Block* block);
void CheckBlockGotoLabels(VariableMap* map, Block* block);
void LabelBlock(Block* block, char* continue_label, char* break_label);
void GatherSwitchCases(Block* block, SwitchStatement* curr);

// Lazy copying of variable map, probably ideal when smaller number
// of variables. A direct memcpy seems like it could be ideal
// at some size. Worth thinking about later.
VariableMap* CopyVariableMap(VariableMap* m) {
  VariableMap* copy = (VariableMap*)calloc(1, sizeof(VariableMap));
  copy->variablesMap =
      (VariableKeyVal*)calloc(m->capacity, sizeof(VariableKeyVal));
  copy->load_factor = 0.75;
  copy->capacity = m->capacity;
  for (int i = 0; i < m->capacity; ++i) {
    if (m->variablesMap[i].key != NULL) {
      copy->variablesMap[i] = (VariableKeyVal){.key = m->variablesMap[i].key,
                                               .val = m->variablesMap[i].val,
                                               .from_current_block = false};
    }
  }
  return copy;
}

VariableMap* MakeVariableMap() {
  VariableMap* m = (VariableMap*)calloc(1, sizeof(VariableMap));
  m->variablesMap =
      (VariableKeyVal*)calloc(default_capacity, sizeof(VariableKeyVal));
  m->load_factor = 0.75;
  m->capacity = default_capacity;
  return m;
}

// Uses fnv-1a hashing algorithm.
uint32_t Hash(const char* key) {
  uint32_t hash = 0x811c9dc5;
  for (int i = 0; key[i]; ++i) {
    hash ^= (uint32_t)key[i];
    hash *= 0x01000193;
  }
  return hash;
}

VariableKeyVal* VariableMapGet(VariableMap* m, char* key) {
  uint32_t h = Hash(key);
  // Utilize power of two sizing, so we can use capacity as a size mask instead
  // of having to do a modulo.
  uint32_t i = h & (m->capacity - 1);
  while (m->variablesMap[i].key != NULL) {
    if (strcmp(m->variablesMap[i].key, key) == 0) {
      return &m->variablesMap[i];
    }
    i = (i + 1) & (m->capacity - 1);
  }
  // Return NULL if not found.
  return NULL;
}

void VariableMapResize(VariableMap* m) {
  m->capacity <<= 1;
  // Temporarily reset size... this allows us to reuse the MapPut function which
  // will recount.
  m->size = 0;
  VariableKeyVal* temp_list = m->variablesMap;
  m->variablesMap = calloc(m->capacity, sizeof(VariableKeyVal));
  for (int i = 0; i < m->capacity >> 1; ++i) {
    VariableMapPut(m, temp_list[i].key, temp_list[i].val);
  }
  free(temp_list);
  return;
}

void VariableMapPut(VariableMap* m, char* key, char* val) {
  if (m->size / (double)m->capacity > m->load_factor) {
    VariableMapResize(m);
  }
  uint32_t h = Hash(key);
  // Utilize power of two sizing, so we can use capacity as a size mask instead
  // of having to do a modulo.
  uint32_t i = h & (m->capacity - 1);
  while (m->variablesMap[i].key != NULL) {
    if (strcmp(m->variablesMap[i].key, key) == 0) {
      m->variablesMap[i].val = val;
      return;
    }
    i = (i + 1) & (m->capacity - 1);
  }
  m->variablesMap[i].key = key;
  m->variablesMap[i].val = val;
  m->variablesMap[i].from_current_block = true;
  m->size++;
}

void FreeMap(VariableMap* m) {
  free(m->variablesMap);
  free(m);
}

char* AssignName(char* dst, char* name) {
  sprintf(dst, "%s.%d", name, variable_count++);
  return dst;
}

char* AssignGotoLabel(char* dst, char* name) {
  sprintf(dst, "L%s%d", name, label_count);
  return dst;
}

char* AssignCaseLabel(char* dst) {
  sprintf(dst, "C.%d", case_count++);
  return dst;
}

void ResolveDeclaration(VariableMap* m, Declaration* dec) {
  VariableKeyVal* v = VariableMapGet(m, dec->identifier);
  if (v == NULL || !v->from_current_block) {
    // TODO: something better here.
    v = malloc(sizeof(VariableKeyVal));
    v->val = malloc(sizeof(char) * 50);
    VariableMapPut(m, dec->identifier, AssignName(v->val, dec->identifier));
  } else {
    fprintf(stderr, "Redefining variable: %s", dec->identifier);
    exit(2);
  }
  if (dec->init != NULL) {
    ResolveExp(m, dec->init);
  }
  dec->identifier = v->val;
}

void ResolveMaybeExp(VariableMap* m, Exp* e) {
  if (e == NULL) {
    return;
  }
  ResolveExp(m, e);
}

void ResolveForInit(VariableMap* m, ForInit* init) {
  if (init->type == FI_DECLARATION) {
    return ResolveDeclaration(m, init->dec);
  }
  return ResolveMaybeExp(m, init->exp);
}

void ResolveStatement(VariableMap* m, Statement* statement) {
  switch (statement->type) {
    case S_WHILE:
    case S_DO_WHILE: {
      ResolveExp(m, statement->s_while->cond);
      ResolveStatement(m, statement->s_while->body);
      return;
    }
    case S_FOR: {
      VariableMap* copy = CopyVariableMap(m);
      ResolveForInit(copy, statement->s_for->for_init);
      ResolveMaybeExp(copy, statement->s_for->cond);
      ResolveMaybeExp(copy, statement->s_for->post);
      ResolveStatement(copy, statement->s_for->body);
      FreeMap(copy);
      return;
    }
    case S_BLOCK: {
      VariableMap* copy = CopyVariableMap(m);
      ResolveBlock(copy, statement->block);
      FreeMap(copy);
      return;
    }
    case S_IF:
      ResolveExp(m, statement->if_statement->cond);
      ResolveStatement(m, statement->if_statement->statement);
      if (statement->if_statement->has_else) {
        ResolveStatement(m, statement->if_statement->else_statement);
      }
      return;
    case S_SWITCH:
      ResolveExp(m, statement->s_switch->cond);
      ResolveStatement(m, statement->s_switch->body);
      return;
    case S_DEFAULT:
      ResolveStatement(m, statement->s_default->statement);
      return;
    case S_CASE:
      ResolveExp(m, statement->s_case->cond);
      ResolveStatement(m, statement->s_case->statement);
      return;
    case S_GOTO_LABEL:
      ResolveStatement(m, statement->goto_label->statement);
      return;
    case S_GOTO:
      return;
    case S_RETURN:
    case S_EXP:
      ResolveExp(m, statement->exp);
      return;
    case S_CONTINUE:
    case S_BREAK:
    case S_NULL:
      return;
  }
}

void ResolveExp(VariableMap* m, Exp* exp) {
  switch (exp->type) {
    case eAssignment:
      if (exp->assignment.left->type != eVar) {
        fprintf(stderr, "Invalid lvalue\n");
        exit(2);
      }
      ResolveExp(m, exp->assignment.left);
      ResolveExp(m, exp->assignment.right);
      return;
    case eVar: {
      VariableKeyVal* v = VariableMapGet(m, exp->identifier);
      if (v == NULL) {
        fprintf(stderr, "Undeclared variable! %s\n", exp->identifier);
        exit(2);
      }
      exp->identifier = v->val;
      return;
    }
    case eBinaryExp:
      ResolveExp(m, exp->binary_exp.left);
      ResolveExp(m, exp->binary_exp.right);
      return;
    case ePostFix:
      // TODO: eventually we will have postfix operators which
      // behave differently.
      if (exp->post_fix.exp->type != eVar) {
        fprintf(stderr, "expected lvalue\n");
        exit(1);
      }
      ResolveExp(m, exp->post_fix.exp);
      return;
    case eUnaryExp:
      if (IsUnaryAssignment(exp->unary_exp.op_type)) {
        if (exp->unary_exp.exp->type != eVar) {
          fprintf(stderr, "expected lvalue\n");
          exit(1);
        }
      }
      ResolveExp(m, exp->unary_exp.exp);
      return;
    case eConditional:
      ResolveExp(m, exp->conditional_exp.left);
      ResolveExp(m, exp->conditional_exp.cond);
      ResolveExp(m, exp->conditional_exp.right);
      return;
    case eConst:
      return;
    default:
      fprintf(stderr, "unknown expression type\n");
      exit(1);
  }
}

void AddStatementGotoLabels(VariableMap* m, Statement* s) {
  switch (s->type) {
    case S_FOR:
      AddStatementGotoLabels(m, s->s_for->body);
      return;
    case S_WHILE:
    case S_DO_WHILE:
      AddStatementGotoLabels(m, s->s_while->body);
      return;
    case S_IF: {
      AddStatementGotoLabels(m, s->if_statement->statement);
      if (s->if_statement->has_else) {
        AddStatementGotoLabels(m, s->if_statement->else_statement);
      }
      break;
    }
    case S_GOTO_LABEL: {
      VariableKeyVal* got = VariableMapGet(m, s->goto_label->identifier);
      if (got != NULL) {
        fprintf(stderr, "repeated goto label in the same function: %s\n",
                s->goto_label->identifier);
        exit(1);
      }
      char* v = malloc(sizeof(char) * 50);
      // To prevent name collisions with functions we will fiddle with the label
      // name. This is because function and labels can have the same name.
      VariableMapPut(m, s->goto_label->identifier,
                     AssignGotoLabel(v, s->goto_label->identifier));
      s->goto_label->identifier = v;
      AddStatementGotoLabels(m, s->goto_label->statement);
      break;
    }
    case S_SWITCH:
      AddStatementGotoLabels(m, s->s_switch->body);
      return;
    case S_CASE:
      AddStatementGotoLabels(m, s->s_case->statement);
      return;
    case S_DEFAULT:
      AddStatementGotoLabels(m, s->s_default->statement);
      return;
    case S_BLOCK:
      AddBlockGotoLabels(m, s->block);
      break;
  }
}

void CheckStatementGotoLabels(VariableMap* m, Statement* s) {
  switch (s->type) {
    case S_FOR:
      CheckStatementGotoLabels(m, s->s_for->body);
      return;
    case S_WHILE:
    case S_DO_WHILE:
      CheckStatementGotoLabels(m, s->s_while->body);
      return;
    case S_BLOCK:
      CheckBlockGotoLabels(m, s->block);
      break;
    case S_IF:
      CheckStatementGotoLabels(m, s->if_statement->statement);
      if (s->if_statement->has_else) {
        CheckStatementGotoLabels(m, s->if_statement->else_statement);
      }
      break;
    case S_GOTO_LABEL:
      CheckStatementGotoLabels(m, s->goto_label->statement);
      break;
    case S_GOTO: {
      VariableKeyVal* got = VariableMapGet(m, s->label_identifier);
      if (got == NULL) {
        fprintf(stderr, "unknown jump label: %s\n", s->label_identifier);
        exit(1);
      }
      s->label_identifier = got->val;
      break;
    }
    case S_SWITCH:
      CheckStatementGotoLabels(m, s->s_switch->body);
      return;
    case S_DEFAULT:
      CheckStatementGotoLabels(m, s->s_default->statement);
      return;
    case S_CASE:
      CheckStatementGotoLabels(m, s->s_case->statement);
      return;
  }
}

void AddBlockGotoLabels(VariableMap* map, Block* block) {
  for (int i = 0; i < block->list->length; ++i) {
    BlockItem* item = block->list->items[i];
    if (item->type == B_STATEMENT) {
      AddStatementGotoLabels(map, item->statement);
    }
  }
}

void CheckBlockGotoLabels(VariableMap* map, Block* block) {
  for (int i = 0; i < block->list->length; ++i) {
    BlockItem* item = block->list->items[i];
    if (item->type == B_STATEMENT) {
      CheckStatementGotoLabels(map, item->statement);
    }
  }
}

void ValidateGotoLabels(Function* f) {
  VariableMap* map = MakeVariableMap();
  // check for duplicate labels
  AddBlockGotoLabels(map, f->body);
  // validate that goto jumps are to existing labels.
  CheckBlockGotoLabels(map, f->body);
}

void ResolveBlock(VariableMap* map, Block* block) {
  for (int i = 0; i < block->list->length; ++i) {
    BlockItem* item = block->list->items[i];
    switch (item->type) {
      case B_DECLARATION:
        ResolveDeclaration(map, item->declaration);
        break;
      case B_STATEMENT:
        ResolveStatement(map, item->statement);
        break;
    }
  }
}

void ResolveDeclarations(Function* f) {
  VariableMap* map = MakeVariableMap();
  ResolveBlock(map, f->body);
  FreeMap(map);
}

void AnalyzeSemantics(Program* program) {
  for (int i = 0; i < program->function_declarations->length; ++i) {
    ResolveDeclarations(program->function_declarations->items[i]->fun);
    ValidateGotoLabels(program->function_declarations->items[i]->fun);
  }
}

int loop_count = 0;

char* NewSwitchLabel() {
  char* label = (char*)malloc(10);
  snprintf(label, 10, "switch.%d", loop_count++);
  return label;
}

char* NewLoopLabel() {
  char* label = (char*)malloc(sizeof(char) * 10);
  snprintf(label, 10, "loop%d", loop_count++);
  return label;
}

void LabelStatement(Statement* s, char* continue_label, char* break_label) {
  switch (s->type) {
    case S_BREAK:
      if (break_label == NULL) {
        fprintf(stderr, "break statement outside of loop or switch\n");
        exit(1);
      }
      s->label_identifier = break_label;
      return;
    case S_CONTINUE:
      if (continue_label == NULL) {
        fprintf(stderr, "continue statement outside of loop\n");
        exit(1);
      }
      s->label_identifier = continue_label;
      return;
    case S_DO_WHILE:
    case S_WHILE: {
      char* new_label = NewLoopLabel();
      LabelStatement(s->s_while->body, new_label, new_label);
      s->s_while->identifier = new_label;
      return;
    }
    case S_FOR: {
      char* new_label = NewLoopLabel();
      LabelStatement(s->s_for->body, new_label, new_label);
      s->s_for->identifier = new_label;
      return;
    }
    case S_SWITCH: {
      char* new_label = NewSwitchLabel();
      LabelStatement(s->s_switch->body, continue_label, new_label);
      s->s_switch->identifier = new_label;
      return;
    }
    case S_DEFAULT:
      LabelStatement(s->s_default->statement, continue_label, break_label);
      return;
    case S_CASE:
      LabelStatement(s->s_case->statement, continue_label, break_label);
      return;
    case S_IF:
      LabelStatement(s->if_statement->statement, continue_label, break_label);
      if (s->if_statement->has_else) {
        LabelStatement(s->if_statement->else_statement, continue_label,
                       break_label);
      }
      return;
    case S_BLOCK:
      LabelBlock(s->block, continue_label, break_label);
      return;
    case S_GOTO_LABEL:
      LabelStatement(s->goto_label->statement, continue_label, break_label);
      return;
  }
}

void LabelBlock(Block* block, char* continue_label, char* break_label) {
  for (int i = 0; i < block->list->length; ++i) {
    if (block->list->items[i]->type == B_STATEMENT) {
      LabelStatement(block->list->items[i]->statement, continue_label,
                     break_label);
    }
  }
}

CaseList* AddCase(CaseList* list, Case c) {
  if (c.is_default && list->has_default) {
    fprintf(stderr, "duplicate default cases found in switch statement\n");
    exit(1);
  }
  if (c.is_default) {
    list->has_default = true;
    list->default_label = c.label;
    return list;
  }
  for (int i = 0; i < list->size; ++i) {
    if (!c.is_default && list->list[i].val == c.val) {
      fprintf(stderr, "duplicate cases found in switch statement\n");
      exit(1);
    }
  }
  if (list->size == list->capacity) {
    Case* new = malloc(sizeof(Case) * list->capacity * 2);
    memcpy(new, list->list, list->size * sizeof(Case));
    free(list->list);
    list->list = new;
    list->capacity *= 2;
  }
  list->list[(list->size)++] = c;
  return list;
}

CaseList* InitCaseList() {
  CaseList* list = (CaseList*)malloc(sizeof(CaseList));
  list->list = malloc(sizeof(Case) * DEFAULT_CASE_CAPACITY);
  list->capacity = DEFAULT_CASE_CAPACITY;
  list->size = 0;
  return list;
}

void FreeCaseList(CaseList* list) {
  free(list->list);
  free(list);
}

void GatherSwitchCaseFromStatement(Statement* s, SwitchStatement* curr) {
  switch (s->type) {
    case S_DEFAULT:
      if (curr == NULL) {
        fprintf(stderr, "default statement outside of switch\n");
        exit(1);
      }
      s->s_default->identifier = malloc(50);
      AddCase(curr->cases,
              (Case){.is_default = true,
                     .label = AssignCaseLabel(s->s_default->identifier)});
      GatherSwitchCaseFromStatement(s->s_default->statement, curr);
      return;
    case S_CASE:
      // TODO: consider evaluating expressions to see if they end as constants
      // not really needed for our toy compiler at the moment.
      if (s->s_case->cond->type != eConst) {
        fprintf(stderr, "non-const case value\n");
        exit(1);
      }
      if (curr == NULL) {
        fprintf(stderr, "case statement found outside of a switch block\n");
        exit(1);
      }
      s->s_case->identifier = malloc(50);
      AddCase(curr->cases,
              (Case){.val = s->s_case->cond->const_val,
                     .label = AssignCaseLabel(s->s_case->identifier)});
      GatherSwitchCaseFromStatement(s->s_case->statement, curr);
      return;
    case S_SWITCH: {
      s->s_switch->cases = InitCaseList();
      GatherSwitchCaseFromStatement(s->s_switch->body, s->s_switch);
      return;
    }
    case S_BLOCK:
      GatherSwitchCases(s->block, curr);
      return;
    case S_WHILE:
    case S_DO_WHILE:
      GatherSwitchCaseFromStatement(s->s_while->body, curr);
      return;
    case S_FOR:
      GatherSwitchCaseFromStatement(s->s_for->body, curr);
      return;
    case S_IF:
      GatherSwitchCaseFromStatement(s->if_statement->statement, curr);
      if (s->if_statement->has_else) {
        GatherSwitchCaseFromStatement(s->if_statement->else_statement, curr);
      }
      return;
    case S_GOTO_LABEL:
      GatherSwitchCaseFromStatement(s->goto_label->statement, curr);
      return;
  }
}

void GatherSwitchCases(Block* block, SwitchStatement* curr) {
  for (int i = 0; i < block->list->length; ++i) {
    if (block->list->items[i]->type == B_STATEMENT) {
      GatherSwitchCaseFromStatement(block->list->items[i]->statement, curr);
    }
  }
}

void AddLoopLabeling(Program* program) {
  for (int i = 0; program->function_declarations->length; ++i) {
    LabelBlock(program->function_declarations->items[i]->fun->body, NULL, NULL);
    GatherSwitchCases(program->function_declarations->items[i]->fun->body,
                      NULL);
  }
}
