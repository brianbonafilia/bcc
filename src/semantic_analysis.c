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

void ResolveBlock(IdentifierMap* map, Block* block);
void AddBlockGotoLabels(IdentifierMap* map, Block* block);
void CheckBlockGotoLabels(IdentifierMap* map, Block* block);
void LabelBlock(Block* block, char* continue_label, char* break_label);
void GatherSwitchCases(Block* block, SwitchStatement* curr);
void TypeCheckBlock(Block* b, SymbolTable* t);
void TypeCheckDeclaration(Declaration* dec, SymbolTable* t);
uint32_t Hash(const char* key);

SymbolTable* MakeSymbolTable() {
  SymbolTable* table = (SymbolTable*)calloc(1, sizeof(SymbolTable));
  table->map = (SymbolKeyVal*)calloc(default_capacity, sizeof(SymbolKeyVal));
  table->load_factor = 0.75;
  table->capacity = default_capacity;
  return table;
}

// TODO: probably could use a macro for our hash table implementations
SymbolKeyVal* SymbolTableGet(SymbolTable* t, char* key) {
  uint32_t h = Hash(key);
  // Utilize power of two sizing, so we can use capacity as a size mask instead
  // of having to do a modulo.
  uint32_t i = h & (t->capacity - 1);
  while (t->map[i].key != NULL) {
    if (strcmp(t->map[i].key, key) == 0) {
      return &t->map[i];
    }
    i = (i + 1) & (t->capacity - 1);
  }
  // Return NULL if not found.
  return NULL;
}

void SymbolTableResize(SymbolTable* t) {
  t->capacity <<= 1;
  // Temporarily reset size... this allows us to reuse the MapPut function which
  // will recount.
  t->size = 0;
  SymbolKeyVal* temp_list = t->map;
  t->map = calloc(t->capacity, sizeof(SymbolKeyVal));
  for (int i = 0; i < t->capacity >> 1; ++i) {
    if (temp_list[i].key != NULL) {
      SymbolTablePut(t, temp_list[i]);
    }
  }
  free(temp_list);
}

void SymbolTablePut(SymbolTable* t, SymbolKeyVal key_val) {
  if (t->size / (double)t->capacity > t->load_factor) {
    SymbolTableResize(t);
  }
  uint32_t h = Hash(key_val.key);
  // Utilize power of two sizing, so we can use capacity as a size mask instead
  // of having to do a modulo.
  uint32_t i = h & (t->capacity - 1);
  while (t->map[i].key != NULL) {
    if (strcmp(t->map[i].key, key_val.key) == 0) {
      t->map[i] = key_val;
      return;
    }
    i = (i + 1) & (t->capacity - 1);
  }
  t->map[i] = key_val;
  t->size++;
}

void FreeSymbolTable(SymbolTable* t) {
  free(t->map);
  free(t);
}

// Lazy copying of variable map, probably ideal when smaller number
// of variables. A direct memcpy seems like it could be ideal
// at some size. Worth thinking about later.
IdentifierMap* CopyIdentifierMap(IdentifierMap* m) {
  IdentifierMap* copy = (IdentifierMap*)calloc(1, sizeof(IdentifierMap));
  copy->identifier_map =
      (IdentifierKeyVal*)calloc(m->capacity, sizeof(IdentifierKeyVal));
  copy->load_factor = 0.75;
  copy->capacity = m->capacity;
  for (int i = 0; i < m->capacity; ++i) {
    if (m->identifier_map[i].key != NULL) {
      copy->identifier_map[i] = (IdentifierKeyVal){
          .key = m->identifier_map[i].key,
          .val = m->identifier_map[i].val,
          .from_current_scope = false,
          .has_external_linkage = m->identifier_map[i].has_external_linkage};
    }
  }
  return copy;
}

IdentifierMap* MakeIdentifierMap() {
  IdentifierMap* m = (IdentifierMap*)calloc(1, sizeof(IdentifierMap));
  m->identifier_map =
      (IdentifierKeyVal*)calloc(default_capacity, sizeof(IdentifierKeyVal));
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

IdentifierKeyVal* IdentifierMapGet(IdentifierMap* m, char* key) {
  uint32_t h = Hash(key);
  // Utilize power of two sizing, so we can use capacity as a size mask instead
  // of having to do a modulo.
  uint32_t i = h & (m->capacity - 1);
  while (m->identifier_map[i].key != NULL) {
    if (strcmp(m->identifier_map[i].key, key) == 0) {
      return &m->identifier_map[i];
    }
    i = (i + 1) & (m->capacity - 1);
  }
  // Return NULL if not found.
  return NULL;
}

void IdentifierMapResize(IdentifierMap* m) {
  m->capacity <<= 1;
  // Temporarily reset size... this allows us to reuse the MapPut function which
  // will recount.
  m->size = 0;
  IdentifierKeyVal* temp_list = m->identifier_map;
  m->identifier_map = calloc(m->capacity, sizeof(IdentifierKeyVal));
  for (int i = 0; i < m->capacity >> 1; ++i) {
    if (temp_list[i].key != NULL) {
      IdentifierMapPut(m, temp_list[i].key, temp_list[i].val,
          temp_list[i].from_current_scope, temp_list[i].has_external_linkage);
    }
  }
  free(temp_list);
  return;
}

void IdentifierMapPut(IdentifierMap* m, char* key, char* val, bool from_block,
    bool has_ext_linkage) {
  if (m->size / (double)m->capacity > m->load_factor) {
    IdentifierMapResize(m);
  }
  uint32_t h = Hash(key);
  // Utilize power of two sizing, so we can use capacity as a size mask instead
  // of having to do a modulo.
  uint32_t i = h & (m->capacity - 1);
  while (m->identifier_map[i].key != NULL) {
    if (strcmp(m->identifier_map[i].key, key) == 0) {
      m->identifier_map[i].val = val;
      m->identifier_map[i].from_current_scope = from_block;
      m->identifier_map[i].has_external_linkage = has_ext_linkage;
      return;
    }
    i = (i + 1) & (m->capacity - 1);
  }
  m->identifier_map[i].key = key;
  m->identifier_map[i].val = val;
  m->identifier_map[i].from_current_scope = from_block;
  m->identifier_map[i].has_external_linkage = has_ext_linkage;
  m->size++;
}

void FreeMap(IdentifierMap* m) {
  free(m->identifier_map);
  free(m);
}

char* AssignName(char* dst, char* name) {
  sprintf(dst, "%s.%d", name, variable_count++);
  return dst;
}

char* AssignGotoLabel(char* dst, char* name) {
  sprintf(dst, "L%s%d", name, label_count++);
  return dst;
}

char* AssignCaseLabel(char* dst) {
  sprintf(dst, "C.%d", case_count++);
  return dst;
}

void ResolveLocalVariableDeclaration(IdentifierMap* m, Declaration* dec) {
  IdentifierKeyVal* v = IdentifierMapGet(m, dec->identifier);
  if (v != NULL) {
    if (v->from_current_scope &&
        !(v->has_external_linkage && dec->storage_class == EXTERN)) {
      fprintf(stderr, "Redefining variable: %s", dec->identifier);
      exit(2);
    }
  }
  if (dec->storage_class == EXTERN) {
    IdentifierMapPut(m, dec->identifier, dec->identifier, /*from_block=*/true,
        /*has_ext_linkage=*/true);
    return;
  }

  // TODO: something better here.
  v = malloc(sizeof(IdentifierKeyVal));
  v->val = malloc(50);
  IdentifierMapPut(m, dec->identifier, AssignName(v->val, dec->identifier),
      /*from_block=*/true, /*has_ext_linkage=*/false);

  if (dec->init != NULL) {
    ResolveExp(m, dec->init);
  }
  dec->identifier = v->val;
}

char* ResolveParam(IdentifierMap* m, char* param) {
  IdentifierKeyVal* v = IdentifierMapGet(m, param);
  if (v == NULL || !v->from_current_scope) {
    char* val = malloc(sizeof(char) * 50);
    IdentifierMapPut(m, param, AssignName(val, param),
        /*from_block=*/true, /*has_ext_linkage=*/false);
    return val;
  }
  fprintf(stderr, "Redefining variable: %s", param);
  exit(2);
}

void ResolveFunctionDeclaration(IdentifierMap* m, Declaration* dec) {
  IdentifierKeyVal* v = IdentifierMapGet(m, dec->fun->name);
  if (v != NULL && v->from_current_scope && !v->has_external_linkage) {
    fprintf(stderr, "Duplicate declaration\n");
    exit(1);
  }

  IdentifierMapPut(m, dec->fun->name, dec->fun->name, /*from_block=*/true,
      /*has_ext_linkage*/ true);

  IdentifierMap* inner_map = CopyIdentifierMap(m);
  for (int i = 0; i < dec->fun->params->length; ++i) {
    dec->fun->params->items[i] =
        ResolveParam(inner_map, dec->fun->params->items[i]);
  }
  if (dec->fun->body != NULL) {
    ResolveBlock(inner_map, dec->fun->body);
  }
  FreeMap(inner_map);
}

void ResolveFileDeclaration(IdentifierMap* m, Declaration* dec) {
  switch (dec->kind) {
    case D_VARIABLE_DECL:
      IdentifierMapPut(m, dec->identifier, dec->identifier, true, true);
      return;
    case D_FUNCTION_DECL:
      ResolveFunctionDeclaration(m, dec);
      return;
  }
}

void ResolveBlockDeclaration(IdentifierMap* m, Declaration* dec) {
  switch (dec->kind) {
    case D_VARIABLE_DECL:
      ResolveLocalVariableDeclaration(m, dec);
      return;
    case D_FUNCTION_DECL:
      if (dec->fun->body != NULL || dec->storage_class == STATIC) {
        fprintf(stderr, "local function declarations should not be defined\n");
        exit(1);
      }
      ResolveFunctionDeclaration(m, dec);
      return;
    default:
      fprintf(stderr, "Unknown declaration kind\n");
      exit(1);
  }
}

void ResolveMaybeExp(IdentifierMap* m, Exp* e) {
  if (e == NULL) {
    return;
  }
  ResolveExp(m, e);
}

void ResolveForInit(IdentifierMap* m, ForInit* init) {
  if (init->kind == FI_DECLARATION) {
    return ResolveBlockDeclaration(m, init->dec);
  }
  return ResolveMaybeExp(m, init->exp);
}

void ResolveStatement(IdentifierMap* m, Statement* statement) {
  switch (statement->kind) {
    case S_WHILE:
    case S_DO_WHILE: {
      ResolveExp(m, statement->s_while->cond);
      ResolveStatement(m, statement->s_while->body);
      return;
    }
    case S_FOR: {
      IdentifierMap* copy = CopyIdentifierMap(m);
      ResolveForInit(copy, statement->s_for->for_init);
      ResolveMaybeExp(copy, statement->s_for->cond);
      ResolveMaybeExp(copy, statement->s_for->post);
      ResolveStatement(copy, statement->s_for->body);
      FreeMap(copy);
      return;
    }
    case S_BLOCK: {
      IdentifierMap* copy = CopyIdentifierMap(m);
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

void ResolveExp(IdentifierMap* m, Exp* exp) {
  switch (exp->kind) {
    case eAssignment:
      if (exp->assignment.left->kind != eVar) {
        fprintf(stderr, "Invalid lvalue\n");
        exit(2);
      }
      ResolveExp(m, exp->assignment.left);
      ResolveExp(m, exp->assignment.right);
      return;
    case eFunCall: {
      IdentifierKeyVal* v = IdentifierMapGet(m, exp->fun_call.name);
      if (v == NULL) {
        fprintf(stderr, "Undeclared function: %s", exp->fun_call.name);
        exit(1);
      }
      exp->fun_call.name = v->val;
      for (int i = 0; i < exp->fun_call.args->length; ++i) {
        ResolveExp(m, exp->fun_call.args->items[i]);
      }
      return;
    }
    case eVar: {
      IdentifierKeyVal* v = IdentifierMapGet(m, exp->identifier);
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
      if (exp->post_fix.exp->kind != eVar) {
        fprintf(stderr, "expected lvalue\n");
        exit(1);
      }
      ResolveExp(m, exp->post_fix.exp);
      return;
    case eUnaryExp:
      if (IsUnaryAssignment(exp->unary_exp.op_kind)) {
        if (exp->unary_exp.exp->kind != eVar) {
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
      fprintf(stderr, "unknown expression kind\n");
      exit(1);
  }
}

void AddStatementGotoLabels(IdentifierMap* m, Statement* s) {
  switch (s->kind) {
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
      IdentifierKeyVal* got = IdentifierMapGet(m, s->goto_label->identifier);
      if (got != NULL) {
        fprintf(stderr, "repeated goto label in the same function: %s\n",
            s->goto_label->identifier);
        exit(1);
      }
      char* v = malloc(sizeof(char) * 50);
      // To prevent name collisions with top_levels we will fiddle with the label
      // name. This is because function and labels can have the same name.
      IdentifierMapPut(m, s->goto_label->identifier,
          AssignGotoLabel(v, s->goto_label->identifier),
          /* unused values*/ true, true);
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

void CheckStatementGotoLabels(IdentifierMap* m, Statement* s) {
  switch (s->kind) {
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
      IdentifierKeyVal* got = IdentifierMapGet(m, s->label_identifier);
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

void AddBlockGotoLabels(IdentifierMap* map, Block* block) {
  for (int i = 0; i < block->list->length; ++i) {
    BlockItem* item = block->list->items[i];
    if (item->kind == B_STATEMENT) {
      AddStatementGotoLabels(map, item->statement);
    }
  }
}

void CheckBlockGotoLabels(IdentifierMap* map, Block* block) {
  for (int i = 0; i < block->list->length; ++i) {
    BlockItem* item = block->list->items[i];
    if (item->kind == B_STATEMENT) {
      CheckStatementGotoLabels(map, item->statement);
    }
  }
}

void ValidateFunctionGotoLables(Function* f) {
  IdentifierMap* m = MakeIdentifierMap();
  // check for duplicate labels
  if (f->body == NULL) {
    return;
  }
  AddBlockGotoLabels(m, f->body);
  // validate that goto jumps are to existing labels.
  CheckBlockGotoLabels(m, f->body);
}

void ValidateGotoLabels(Declaration* dec) {
  switch (dec->kind) {
    case D_FUNCTION_DECL:
      ValidateFunctionGotoLables(dec->fun);
  }
}

void ResolveBlock(IdentifierMap* map, Block* block) {
  for (int i = 0; i < block->list->length; ++i) {
    BlockItem* item = block->list->items[i];
    switch (item->kind) {
      case B_DECLARATION:
        ResolveBlockDeclaration(map, item->declaration);
        break;
      case B_STATEMENT:
        ResolveStatement(map, item->statement);
        break;
    }
  }
}

void ResolveIdentifiers(Declaration* d, IdentifierMap* m) {
  ResolveFileDeclaration(m, d);
}

void AnalyzeSemantics(Program* program) {
  IdentifierMap* map = MakeIdentifierMap();
  for (int i = 0; i < program->declarations->length; ++i) {
    ResolveIdentifiers(program->declarations->items[i], map);
    ValidateGotoLabels(program->declarations->items[i]);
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
  switch (s->kind) {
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
        LabelStatement(
            s->if_statement->else_statement, continue_label, break_label);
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
    if (block->list->items[i]->kind == B_STATEMENT) {
      LabelStatement(
          block->list->items[i]->statement, continue_label, break_label);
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
  switch (s->kind) {
    case S_DEFAULT:
      if (curr == NULL) {
        fprintf(stderr, "default statement outside of switch\n");
        exit(1);
      }
      s->s_default->identifier = malloc(50);
      AddCase(
          curr->cases, (Case){.is_default = true,
                           .label = AssignCaseLabel(s->s_default->identifier)});
      GatherSwitchCaseFromStatement(s->s_default->statement, curr);
      return;
    case S_CASE:
      // TODO: consider evaluating expressions to see if they end as constants
      // not really needed for our toy compiler at the moment.
      if (s->s_case->cond->kind != eConst) {
        fprintf(stderr, "non-const case value\n");
        exit(1);
      }
      if (curr == NULL) {
        fprintf(stderr, "case statement found outside of a switch block\n");
        exit(1);
      }
      s->s_case->identifier = malloc(50);
      AddCase(
          curr->cases, (Case){.val = s->s_case->cond->const_val.i_val,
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
    if (block->list->items[i]->kind == B_STATEMENT) {
      GatherSwitchCaseFromStatement(block->list->items[i]->statement, curr);
    }
  }
}

void AddLoopLabeling(Program* program) {
  for (int i = 0; i < program->declarations->length; ++i) {
    if (program->declarations->items[i]->kind == D_VARIABLE_DECL) {
      continue;
    }
    if (program->declarations->items[i]->fun->body != NULL) {
      LabelBlock(program->declarations->items[i]->fun->body, NULL, NULL);
      GatherSwitchCases(program->declarations->items[i]->fun->body, NULL);
    }
  }
}

void TypeCheckExp(Exp* exp, SymbolTable* t) {
  switch (exp->kind) {
    case eFunCall: {
      SymbolKeyVal* sym = SymbolTableGet(t, exp->fun_call.name);
      if (sym->type.s_type == S_INT) {
        fprintf(stderr, "Variable used as a function\n");
        exit(1);
      }
      if (sym->type.fun.num_params != exp->fun_call.args->length) {
        fprintf(stderr, "Incorrect number of arguments\n");
        exit(1);
      }
      for (int i = 0; i < exp->fun_call.args->length; ++i) {
        TypeCheckExp(exp->fun_call.args->items[i], t);
      }
      break;
    }
    case eVar: {
      SymbolKeyVal* v = SymbolTableGet(t, exp->identifier);
      if (v == NULL) {
        fprintf(stderr, "Symbol not found\n");
        exit(1);
      }
      if (v->type.s_type != S_INT) {
        fprintf(stderr, "Symbol has incorrect kind for var\n");
        exit(1);
      }
      break;
    }
    case eConditional:
      TypeCheckExp(exp->conditional_exp.right, t);
      TypeCheckExp(exp->conditional_exp.left, t);
      TypeCheckExp(exp->conditional_exp.cond, t);
      break;
    case ePostFix:
      TypeCheckExp(exp->post_fix.exp, t);
      break;
    case eAssignment:
      TypeCheckExp(exp->assignment.left, t);
      TypeCheckExp(exp->assignment.right, t);
      break;
    case eUnaryExp:
      TypeCheckExp(exp->unary_exp.exp, t);
      break;
    case eBinaryExp:
      TypeCheckExp(exp->binary_exp.right, t);
      TypeCheckExp(exp->binary_exp.left, t);
      break;
    case eConst:
      break;
  }
}

void TypeCheckMaybeExp(Exp* e, SymbolTable* t) {
  if (e == NULL) return;
  TypeCheckExp(e, t);
}

void TypeCheckFileScopeVariableDeclaration(Declaration* dec, SymbolTable* t) {
  InitValue init_v;
  if (dec->init == NULL) {
    if (dec->storage_class == EXTERN) {
      init_v.type = INIT_NO_VALUE;
    } else {
      init_v.type = INIT_TENTATIVE;
    }
  } else if (dec->init->kind == eConst) {
    init_v = (InitValue){.type = INIT_WITH_VALUE, .val = dec->init->const_val.i_val};
  } else {
    fprintf(stderr, "Non-const initializer for a file-scope variable\n");
    exit(1);
  }

  bool global = dec->storage_class != STATIC;
  SymbolKeyVal* v = SymbolTableGet(t, dec->identifier);
  if (v != NULL) {
    if (v->type.s_type != S_INT) {
      fprintf(stderr, "Function redeclared as a int\n");
      exit(1);
    }
    // Extern takes the previous declaration kind for file scope vars.
    if (dec->storage_class == EXTERN) {
      global = v->attrs.static_attr.global;
    } else if (v->attrs.static_attr.global != global) {
      fprintf(stderr, "Conflicting file scope variable linage\n");
      exit(1);
    }

    if (v->attrs.static_attr.init.type == INIT_WITH_VALUE) {
      if (init_v.type == INIT_WITH_VALUE) {
        fprintf(stderr, "Conflicting file scope variable definitions\n");
        exit(1);
      } else {
        init_v = v->attrs.static_attr.init;
      }
    } else if (init_v.type != INIT_WITH_VALUE &&
               v->attrs.static_attr.init.type == INIT_TENTATIVE) {
      init_v.type = INIT_TENTATIVE;
    }
  }
  IdentifierAttrs attrs = {
      .type = ATTR_STATIC, .static_attr = (StaticAttr){.init = init_v, .global = global}};
  SymbolTablePut(t, (SymbolKeyVal){
                        .key = dec->identifier,
                        .type = {.s_type = S_INT},
                        .attrs = attrs,
                    });
}

void TypeCheckLocalVarDecl(Declaration* dec, SymbolTable* t) {
  SymbolKeyVal* v = SymbolTableGet(t, dec->identifier);
  if (dec->storage_class == EXTERN) {
    if (dec->init != NULL) {
      fprintf(stderr, "Initialization on local extern variable: %s\n",
          dec->identifier);
      exit(1);
    }
    if (v != NULL && v->type.s_type != S_INT) {
      fprintf(
          stderr, "Function %s redeclared as a variable\n", dec->identifier);
      exit(1);
    }
    if (v == NULL) {
      SymbolTablePut(t, (SymbolKeyVal){.key = dec->identifier,
                            .type =
                                (Type){
                                    .s_type = S_INT,
                                },
                            .attrs = {.type = ATTR_STATIC,
                                .static_attr = (StaticAttr){
                                    .init = { .type = INIT_NO_VALUE }, .global = true}}});
    }
  } else if (dec->storage_class == STATIC) {
    InitValue init;
    if (dec->init == NULL) {
      init.val = 0;
    } else if (dec->init->kind == eConst) {
      init.type = INIT_WITH_VALUE;
      init.val = dec->init->const_val.i_val;
    } else {
      fprintf(stderr, "Static variable %s initialized with no constant value\n",
          dec->identifier);
      exit(1);
    }
    SymbolTablePut(t, (SymbolKeyVal){.key = dec->identifier,
                          .type =
                              {
                                  .s_type = S_INT,
                              },
                          .attrs = {.type = ATTR_STATIC,
                              .static_attr = (StaticAttr){
                                  .init = init,
                                  .global = false,
                              }}});
  } else {
    SymbolTablePut(t, (SymbolKeyVal){.key = dec->identifier,
                          .type = (Type){.s_type = S_INT},
                          .attrs = {
                              .type = ATTR_LOCAL,
                          }});
    if (dec->init != NULL) {
      TypeCheckExp(dec->init, t);
    }
  }
};

void TypeCheckFunDecl(Declaration* dec, SymbolTable* t) {
  FunctionSymbol f = {.num_params = dec->fun->params->length};
  bool has_body = dec->fun->body != NULL;
  bool already_defined = false;
  bool global = dec->storage_class != STATIC;

  SymbolKeyVal* v = SymbolTableGet(t, dec->fun->name);
  if (v != NULL) {
    if (v->type.s_type != S_FUN || v->type.fun.num_params != f.num_params) {
      fprintf(
          stderr, "Incompatible function declaration of %s\n", dec->fun->name);
      exit(1);
    }
    already_defined = v->type.fun.is_defined;
    if (already_defined && has_body) {
      fprintf(stderr, "Function \"%s\" is defined multiple times\n",
          dec->fun->name);
      exit(1);
    }

    if (v->attrs.fun_attr.global && dec->storage_class == STATIC) {
      fprintf(stderr,
          "Static function declaration follows non-static declaration %s\n",
          dec->identifier);
      exit(1);
    }
    global = v->attrs.fun_attr.global;
  }
  f.is_defined = already_defined || has_body;
  IdentifierAttrs attrs = {.fun_attr = (FunAttr){
                               .global = global,
                               .defined = f.is_defined,
                           }};
  SymbolTablePut(t, (SymbolKeyVal){
                        .key = dec->fun->name,
                        .type =
                            (Type){
                                .fun = f,
                                .s_type = S_FUN,
                            },
                        .attrs = attrs,
                    });

  if (has_body) {
    for (int i = 0; i < dec->fun->params->length; ++i) {
      SymbolTablePut(t, (SymbolKeyVal){.key = dec->fun->params->items[i],
                            .type = {.s_type = S_INT}});
    }
    TypeCheckBlock(dec->fun->body, t);
  }
}

void TypeCheckForInit(ForInit* fi, SymbolTable* t) {
  if (fi->kind == FI_EXP) {
    TypeCheckMaybeExp(fi->exp, t);
    return;
  }
  TypeCheckDeclaration(fi->dec, t);
}

void TypeCheckStatement(Statement* s, SymbolTable* t) {
  switch (s->kind) {
    case S_SWITCH:
      TypeCheckExp(s->s_switch->cond, t);
      TypeCheckStatement(s->s_switch->body, t);
      break;
    case S_CASE:
      TypeCheckExp(s->s_case->cond, t);
      TypeCheckStatement(s->s_case->statement, t);
      break;
    case S_DEFAULT:
      TypeCheckStatement(s->s_default->statement, t);
      break;
    case S_GOTO_LABEL:
      TypeCheckStatement(s->goto_label->statement, t);
      break;
    case S_IF:
      TypeCheckStatement(s->if_statement->statement, t);
      TypeCheckExp(s->if_statement->cond, t);
      if (s->if_statement->has_else) {
        TypeCheckStatement(s->if_statement->else_statement, t);
      }
      break;
    case S_FOR:
      if (s->s_for->for_init->kind == FI_DECLARATION &&
          s->s_for->for_init->dec->storage_class != STORAGE_CLASS_UNDEFINED) {
        fprintf(stderr,
            "For loop initializer cannot use storage class specifier\n");
        exit(1);
      }
      TypeCheckForInit(s->s_for->for_init, t);
      TypeCheckMaybeExp(s->s_for->cond, t);
      TypeCheckMaybeExp(s->s_for->post, t);
      TypeCheckStatement(s->s_for->body, t);
      break;
    case S_DO_WHILE:
    case S_WHILE:
      TypeCheckExp(s->s_while->cond, t);
      TypeCheckStatement(s->s_while->body, t);
      break;
    case S_BLOCK:
      TypeCheckBlock(s->block, t);
      break;
    case S_EXP:
      TypeCheckExp(s->exp, t);
      break;
    case S_RETURN:
      TypeCheckExp(s->exp, t);
      break;
    default:
      break;
  }
}

void TypeCheckDeclaration(Declaration* dec, SymbolTable* t) {
  switch (dec->kind) {
    case D_VARIABLE_DECL:
      TypeCheckLocalVarDecl(dec, t);
      break;
    case D_FUNCTION_DECL:
      TypeCheckFunDecl(dec, t);
      break;
  }
}

void TypeCheckBlock(Block* b, SymbolTable* t) {
  for (int i = 0; i < b->list->length; ++i) {
    switch (b->list->items[i]->kind) {
      case B_STATEMENT:
        TypeCheckStatement(b->list->items[i]->statement, t);
        break;
      case B_DECLARATION:
        TypeCheckDeclaration(b->list->items[i]->declaration, t);
        break;
    }
  }
}

SymbolTable* TypeCheckProgram(Program* program) {
  SymbolTable* t = MakeSymbolTable();
  for (int i = 0; i < program->declarations->length; ++i) {
    switch (program->declarations->items[i]->kind) {
      case D_FUNCTION_DECL:
        TypeCheckFunDecl(program->declarations->items[i], t);
        break;
      case D_VARIABLE_DECL:
        TypeCheckFileScopeVariableDeclaration(
            program->declarations->items[i], t);
        break;
    }
  }
  return t;
}
