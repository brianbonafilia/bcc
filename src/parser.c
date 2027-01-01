#include "parser.h"

#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <string.h>

#include "arena.h"
#include "lexer.h"

Block* ParseBlock(Arena* arena, TokenList* list);
Exp* ParseFactor(Arena* arena, TokenList* list);
Exp* ParseExp(Arena* arena, TokenList* list, int min_precedence);
BlockItem* ParseBlockItem(Arena* arena, TokenList* list);
Declaration* ParseDeclaration(Arena* arena, TokenList* list);
Type ParseTypes(Arena* arena, TokenArenaList* tokens);
bool IsSpecifier(TokenKind t);
bool IsTypeSpecifier(TokenKind t);

bool IsUnaryAssignment(UnaryOp op) {
  switch (op) {
    case PRE_INCREMENT:
    case PRE_DECREMENT:
      return true;
    default:
      return false;
  }
}

void ExpectTokenType(Token token, TokenKind type) {
  if (token.kind != type) {
    fprintf(stderr, "Expected kind %s but got kind %s\n", TokenTypeStr(type),
        TokenTypeStr(token.kind));
    exit(2);
  }
}

UnaryOp GetOp(TokenKind type) {
  switch (type) {
    case tTilde:
      return COMPLEMENT;
    case tMinus:
      return NEGATE;
    case tLogicalNot:
      return LOGICAL_NOT;
    case tIncrement:
      return PRE_INCREMENT;
    case tDecrement:
      return PRE_DECREMENT;
    default:
      fprintf(stderr, "encountered bad unary op\n");
      exit(1);
  }
}

PostFixOp ToPostFixOp(TokenKind t) {
  switch (t) {
    case tIncrement:
      return POST_INCREMENT;
    case tDecrement:
      return POST_DECREMENT;
    default:
      fprintf(stderr, "Invalid postfix op\n");
      exit(1);
  }
}

bool IsPostFixOp(TokenKind t) {
  switch (t) {
    case tIncrement:
    case tDecrement:
      return true;
    default:
      return false;
  }
}

bool IsLongSuffix(char* c) { return *c == 'l' || *c == 'L'; }

Constant ParseConstant(char* str_const) {
  Constant ret;
  errno = 0;
  unsigned long val = strtoul(str_const, NULL, 0);
  if (errno == ERANGE || val > (unsigned long)LONG_MAX) {
    fprintf(stderr, "Out of range long");
    exit(1);
  }
  // TODO: pass value better?
  char* c = str_const;
  while (isxdigit(*c)) {
    c++;
  }
  if (IsLongSuffix(c) || val > (unsigned long)INT_MAX) {
    ret.kind = CONST_LONG;
    ret.l_val = (long)val;
  } else {
    ret.kind = CONST_INT;
    ret.i_val = (int)val;
  }
  return ret;
}

Exp* ParseFactorInner(Arena* arena, TokenList* list) {
  Token token = DequeueToken(list);
  Exp* e;
  switch (token.kind) {
    case tTilde:
    case tMinus:
    case tLogicalNot:
    case tIncrement:
    case tDecrement:
      e = arena_alloc(arena, sizeof(Exp));
      e->kind = eUnaryExp;
      e->unary_exp.op_kind = GetOp(token.kind);
      e->unary_exp.exp = ParseFactor(arena, list);
      return e;
    case tOpenParen:
      if (IsTypeSpecifier(list->tokens[0].kind)) {
        TokenArenaList* type_specifiers =
            arena_alloc(arena, sizeof(TokenArenaList));
        while (IsTypeSpecifier(list->tokens[0].kind)) {
          LIST_APPEND(arena, type_specifiers, DequeueToken(list));
        }
        ExpectTokenType(DequeueToken(list), tCloseParen);
        e = arena_alloc(arena, sizeof(Exp));
        e->kind = eCast;
        e->cast.target = arena_alloc(arena, sizeof(Type));
        *e->cast.target = ParseTypes(arena, type_specifiers);
        e->cast.exp = ParseFactor(arena, list);
        break;
      }
      e = ParseExp(arena, list, 0);
      ExpectTokenType(DequeueToken(list), tCloseParen);
      break;
    case tConstant:
      // TODO: use more proper parsing here. Or store const ints as ints.
      e = arena_alloc(arena, sizeof(Exp));
      e->const_val = ParseConstant(token.value);
      break;
    case tIdentifier:
      e = arena_alloc(arena, sizeof(Exp));
      // assume function, treat with highest precedence.
      if (list->tokens[0].kind == tOpenParen) {
        DequeueToken(list);
        e->kind = eFunCall;
        e->fun_call.name = arena_alloc(arena, strlen(token.value) + 1);
        strcpy(e->fun_call.name, token.value);
        e->fun_call.args = arena_alloc(arena, sizeof(ArgList));
        int params = 0;
        bool has_more_params = list->tokens[0].kind != tCloseParen;
        while (has_more_params) {
          LIST_APPEND(arena, e->fun_call.args, ParseExp(arena, list, 0));
          if (list->tokens[0].kind != tComma) {
            has_more_params = false;
          } else {
            DequeueToken(list);
          }
        }
        ExpectTokenType(DequeueToken(list), tCloseParen);
        break;
      }
      e->kind = eVar;
      e->identifier = arena_alloc(arena, strlen(token.value) + 1);
      strcpy(e->identifier, token.value);
      break;
    default:
      fprintf(stderr, "Unexpected token encountered parsing a factor: %s\n",
          TokenTypeStr(token.kind));
      exit(2);
  }
  Token* next_token = &list->tokens[0];
  while (IsPostFixOp(next_token->kind)) {
    Exp* next = arena_alloc(arena, sizeof(Exp));
    next->kind = ePostFix;
    next->post_fix = (PostFix){.exp = e, .op = ToPostFixOp(next_token->kind)};
    e = next;
    DequeueToken(list);
    next_token = &list->tokens[0];
  }
  return e;
}

Exp* ParseFactor(Arena* arena, TokenList* list) {
  return ParseFactorInner(arena, list);
}

BinaryOp ParseBinop(Token token) {
  switch (token.kind) {
    case tPlus:
      return ADD;
    case tMinus:
      return SUBTRACT;
    case tAsterik:
      return MULTIPLY;
    case tForSlash:
      return DIVIDE;
    case tModulo:
      return REMAINDER;
    case tOr:
      return OR;
    case tAnd:
      return AND;
    case tXor:
      return XOR;
    case tRightShift:
      return RIGHT_SHIFT;
    case tLeftShift:
      return LEFT_SHIFT;
    case tLogicalAnd:
      return LOGICAL_AND;
    case tLogicalOr:
      return LOGICAL_OR;
    case tEqual:
      return EQUAL;
    case tNotEqual:
      return NOT_EQUAL;
    case tLessThan:
      return LESS_THAN;
    case tGreaterThan:
      return GREATER_THAN;
    case tLessOrEqual:
      return LESS_OR_EQUAL;
    case tGreaterOrEqual:
      return GREATER_OR_EQUAL;
    default:
      fprintf(stderr, "Expected binary op or got kind: %s\n",
          TokenTypeStr(token.kind));
      exit(2);
  }
}

// Works for now, probably could be done more efficiently.
bool IsBinaryOp(TokenKind t) {
  switch (t) {
    case tAssignment:
    case tPlusEquals:
    case tMinusEquals:
    case tMultiplyEquals:
    case tDividesEquals:
    case tModuloEquals:
    case tAndEquals:
    case tOrEquals:
    case tXorEquals:
    case tLShiftEquals:
    case tRShiftEquals:
    case tPlus:
    case tMinus:
    case tAsterik:
    case tForSlash:
    case tModulo:
    case tOr:
    case tAnd:
    case tXor:
    case tRightShift:
    case tLeftShift:
    case tLogicalAnd:
    case tLogicalOr:
    case tEqual:
    case tNotEqual:
    case tLessThan:
    case tGreaterThan:
    case tLessOrEqual:
    case tGreaterOrEqual:
    case tQuestion:
      return true;
    default:
      return false;
  }
}
int Precedence(TokenKind t) {
  switch (t) {
    case tForSlash:
    case tModulo:
    case tAsterik:
      return 50;
    case tPlus:
    case tMinus:
      return 45;
    case tRightShift:
    case tLeftShift:
      return 40;
    case tLessOrEqual:
    case tLessThan:
    case tGreaterThan:
    case tGreaterOrEqual:
      return 35;
    case tEqual:
    case tNotEqual:
      return 30;
    case tAnd:
      return 25;
    case tXor:
      return 20;
    case tOr:
      return 15;
    case tLogicalAnd:
      return 10;
    case tLogicalOr:
      return 5;
    case tQuestion:
      return 3;
    case tPlusEquals:
    case tMinusEquals:
    case tMultiplyEquals:
    case tDividesEquals:
    case tModuloEquals:
    case tAndEquals:
    case tOrEquals:
    case tXorEquals:
    case tLShiftEquals:
    case tRShiftEquals:
    case tAssignment:
      return 1;
    default:
      fprintf(
          stderr, "Expected +,-,/,%%,=, or * got kind: %s\n", TokenTypeStr(t));
      exit(2);
  }
}

bool IsAssignmentToken(TokenKind t) {
  switch (t) {
    case tPlusEquals:
    case tMinusEquals:
    case tMultiplyEquals:
    case tDividesEquals:
    case tModuloEquals:
    case tAndEquals:
    case tOrEquals:
    case tXorEquals:
    case tLShiftEquals:
    case tRShiftEquals:
    case tAssignment:
      return true;
    default:
      return false;
  }
}

AssignmentKind ToAssignmentType(TokenKind t) {
  switch (t) {
    case tPlusEquals:
      return A_PLUS_EQUALS;
    case tMinusEquals:
      return A_MINUS_EQUALS;
    case tMultiplyEquals:
      return A_MULTIPLY_EQUALS;
    case tDividesEquals:
      return A_DIVIDE_EQUALS;
    case tModuloEquals:
      return A_MODULO_EQUALS;
    case tAndEquals:
      return A_AND_EQUALS;
    case tOrEquals:
      return A_OR_EQUALS;
    case tXorEquals:
      return A_XOR_EQUALS;
    case tLShiftEquals:
      return A_L_SHIFT_EQUALS;
    case tRShiftEquals:
      return A_R_SHIFT_EQUALS;
    case tAssignment:
      return A_EQUALS;
    default:
      fprintf(stderr, "Unexpected assignment kind\n");
      exit(1);
  }
}

Exp* ParseConditionalMiddle(Arena* a, TokenList* list) {
  ExpectTokenType(DequeueToken(list), tQuestion);
  Exp* e = ParseExp(a, list, 0);
  ExpectTokenType(DequeueToken(list), tColon);
  return e;
}

Exp* ParseExp(Arena* arena, TokenList* list, int min_precedence) {
  Exp* left = ParseFactor(arena, list);
  Token* next_token = &list->tokens[0];
  while (IsBinaryOp(next_token->kind) &&
         Precedence(next_token->kind) >= min_precedence) {
    if (IsAssignmentToken(next_token->kind)) {
      DequeueToken(list);
      Exp* right = ParseExp(arena, list, Precedence(next_token->kind));
      Exp* a = arena_alloc(arena, sizeof(Exp));
      *a = (Exp){.kind = eAssignment,
          .assignment = (Assignment){.left = left,
              .right = right,
              .kind = ToAssignmentType(next_token->kind)}};
      left = a;
    } else if (next_token->kind == tQuestion) {
      Exp* middle = ParseConditionalMiddle(arena, list);
      // Since it is right associative, we set the precedence to next_token,
      // rather than adding 1 like we do elsewhere.
      Exp* right = ParseExp(arena, list, Precedence(next_token->kind));
      Exp* new_left = arena_alloc(arena, sizeof(Exp));
      *new_left = (Exp){
          .kind = eConditional,
          .conditional_exp =
              (ConditionalExp){.cond = left, .left = middle, .right = right},
      };
      left = new_left;
    } else {
      BinaryOp op = ParseBinop(DequeueToken(list));
      Exp* right = ParseExp(arena, list, Precedence(next_token->kind) + 1);
      Exp* binexp = arena_alloc(arena, sizeof(Exp));
      *binexp = (Exp){.kind = eBinaryExp,
          .binary_exp = (BinaryExp){
              .op = op,
              .left = left,
              .right = right,
          }};
      left = binexp;
    }
    next_token = &list->tokens[0];
  }
  return left;
}

Exp* ParseMaybeExp(Arena* arena, TokenList* list, TokenKind end) {
  if (list->tokens[0].kind == end) {
    DequeueToken(list);
    return NULL;
  }
  Exp* exp = ParseExp(arena, list, 0);
  ExpectTokenType(DequeueToken(list), end);
  return exp;
}

ForInit* ParseForInit(Arena* arena, TokenList* list) {
  ForInit* init = arena_alloc(arena, sizeof(ForInit));
  if (IsSpecifier(list->tokens[0].kind)) {
    init->kind = FI_DECLARATION;
    init->dec = ParseDeclaration(arena, list);
    if (init->dec->kind == D_FUNCTION_DECL) {
      fprintf(stderr, "Cannot declare a function in a for initializer");
      exit(1);
    }
    return init;
  }
  init->kind = FI_EXP;
  init->exp = ParseMaybeExp(arena, list, tSemicolin);
  return init;
}

Statement* ParseStatement(Arena* arena, TokenList* list) {
  Statement* s = arena_alloc(arena, sizeof(Statement));
  Token token = DequeueToken(list);
  switch (token.kind) {
    case tBreak:
      s->kind = S_BREAK;
      ExpectTokenType(DequeueToken(list), tSemicolin);
      return s;
    case tContinue:
      s->kind = S_CONTINUE;
      ExpectTokenType(DequeueToken(list), tSemicolin);
      return s;
    case tWhile:
      s->kind = S_WHILE;
      ExpectTokenType(DequeueToken(list), tOpenParen);
      s->s_while = arena_alloc(arena, sizeof(While));
      s->s_while->cond = ParseExp(arena, list, 0);
      ExpectTokenType(DequeueToken(list), tCloseParen);
      s->s_while->body = ParseStatement(arena, list);
      return s;
    case tDo:
      s->kind = S_DO_WHILE;
      s->s_while = arena_alloc(arena, sizeof(While));
      s->s_while->body = ParseStatement(arena, list);
      ExpectTokenType(DequeueToken(list), tWhile);
      ExpectTokenType(DequeueToken(list), tOpenParen);
      s->s_while->cond = ParseExp(arena, list, 0);
      ExpectTokenType(DequeueToken(list), tCloseParen);
      ExpectTokenType(DequeueToken(list), tSemicolin);
      return s;
    case tFor:
      s->kind = S_FOR;
      ExpectTokenType(DequeueToken(list), tOpenParen);
      s->s_for = arena_alloc(arena, sizeof(For));
      s->s_for->for_init = ParseForInit(arena, list);
      s->s_for->cond = ParseMaybeExp(arena, list, tSemicolin);
      s->s_for->post = ParseMaybeExp(arena, list, tCloseParen);
      s->s_for->body = ParseStatement(arena, list);
      return s;
    case tSwitch:
      s->kind = S_SWITCH;
      ExpectTokenType(DequeueToken(list), tOpenParen);
      s->s_switch = arena_alloc(arena, sizeof(SwitchStatement));
      s->s_switch->cond = ParseExp(arena, list, 0);
      ExpectTokenType(DequeueToken(list), tCloseParen);
      s->s_switch->body = ParseStatement(arena, list);
      return s;
    case tReturn:
      s->kind = S_RETURN;
      s->exp = ParseExp(arena, list, /*min_precedence=*/0);
      ExpectTokenType(DequeueToken(list), tSemicolin);
      return s;
    case tSemicolin:
      s->kind = S_NULL;
      return s;
    case tGoto: {
      s->kind = S_GOTO;
      Token t = DequeueToken(list);
      ExpectTokenType(t, tIdentifier);
      s->label_identifier = arena_alloc(arena, strlen(t.value) + 1);
      strcpy(s->label_identifier, t.value);
      ExpectTokenType(DequeueToken(list), tSemicolin);
      return s;
    }
    case tCase:
      s->kind = S_CASE;
      s->s_case = arena_alloc(arena, sizeof(CaseStatement));
      s->s_case->cond = ParseExp(arena, list, 0);
      ExpectTokenType(DequeueToken(list), tColon);
      s->s_case->statement = ParseStatement(arena, list);
      return s;
    case tDefault:
      s->kind = S_DEFAULT;
      s->s_default = arena_alloc(arena, sizeof(DefaultStatement));
      ExpectTokenType(DequeueToken(list), tColon);
      s->s_default->statement = ParseStatement(arena, list);
      return s;
    case tIdentifier: {
      if (DequeueToken(list).kind != tColon) {
        list->tokens--;
        goto handle_default;
      }
      s->kind = S_GOTO_LABEL;
      s->goto_label = arena_alloc(arena, sizeof(GotoLabel));
      s->goto_label->identifier = arena_alloc(arena, strlen(token.value) + 1);
      strcpy(s->goto_label->identifier, token.value);
      s->goto_label->statement = ParseStatement(arena, list);
      return s;
    }
    case tIf:
      s->kind = S_IF;
      ExpectTokenType(DequeueToken(list), tOpenParen);
      s->if_statement = arena_alloc(arena, sizeof(IfStatement));
      s->if_statement->cond = ParseExp(arena, list, /*min_precedence=*/0);
      ExpectTokenType(DequeueToken(list), tCloseParen);
      s->if_statement->statement = ParseStatement(arena, list);
      if (DequeueToken(list).kind == tElse) {
        s->if_statement->has_else = true;
        s->if_statement->else_statement = ParseStatement(arena, list);
      } else {
        list->tokens--;
      }
      return s;
    case tOpenBrace:
      s->kind = S_BLOCK;
      s->block = ParseBlock(arena, list);
      return s;
    default:
    handle_default:
      s->kind = S_EXP;
      list->tokens--;
      s->exp = ParseExp(arena, list, /*min_precedence=*/0);
      ExpectTokenType(DequeueToken(list), tSemicolin);
      return s;
  }
}

Function* ParseFunDecl(
    Arena* a, TokenList* list, /* updates type */ Type* type) {
  Function* f = (Function*)arena_alloc(a, sizeof(Function));
  type->fun.params = arena_alloc(a, sizeof(TypeList));
  ExpectTokenType(DequeueToken(list), tOpenParen);
  if (list->tokens[0].kind == tVoid) {
    f->params = arena_alloc(a, sizeof(ParamList));
    DequeueToken(list);
  } else {
    int params = 0;
    bool has_more_params = true;
    f->params = arena_alloc(a, sizeof(ParamList));
    while (has_more_params) {
      Token t = DequeueToken(list);
      Type* var_type = arena_alloc(a, sizeof(Type));
      void* arena_save_ptr = arena_save(a);
      TokenArenaList* type_specifiers = arena_alloc(a, sizeof(TokenArenaList));
      while (t.kind == tInt || t.kind == tLong) {
        LIST_APPEND(a, type_specifiers, t);
        t = DequeueToken(list);
      }
      *var_type = ParseTypes(a, type_specifiers);
      arena_restore(a, arena_save_ptr);

      LIST_APPEND(a, type->fun.params, var_type);
      ExpectTokenType(t, tIdentifier);
      char* param = arena_alloc(a, strlen(t.value) + 1);
      strcpy(param, t.value);
      LIST_APPEND(a, f->params, param);
      if (list->tokens[0].kind != tComma) {
        has_more_params = false;
      } else {
        DequeueToken(list);
      }
    }
  }
  ExpectTokenType(DequeueToken(list), tCloseParen);
  if (list->tokens[0].kind == tOpenBrace) {
    DequeueToken(list);
    f->body = ParseBlock(a, list);
    return f;
  }
  ExpectTokenType(DequeueToken(list), tSemicolin);
  return f;
}

bool IsSpecifier(TokenKind t) {
  switch (t) {
    case tInt:
    case tLong:
    case tStatic:
    case tExtern:
      return true;
    default:
      return false;
  }
}

bool IsTypeSpecifier(TokenKind t) { return t == tInt || t == tLong; };

Type ParseTypes(Arena* arena, TokenArenaList* tokens) {
  Type ret;
  if (tokens->length == 0) {
    fprintf(stderr, "No kind declared for var\n");
    exit(1);
  }
  if (tokens->length == 1) {
    switch (tokens->items->kind) {
      case tInt:
        ret.s_type = S_INT;
        break;
      case tLong:
        ret.s_type = S_LONG;
        break;
      default:
        fprintf(stderr, "invalid type\n");
        exit(1);
    }
    return ret;
  }
  if (tokens->length == 2) {
    if ((tokens->items[0].kind == tInt && tokens->items[1].kind == tLong) ||
        (tokens->items[0].kind == tLong && tokens->items[1].kind == tInt)) {
      ret.s_type = S_LONG;
      return ret;
    }
  }
  fprintf(stderr, "Invalid type specifier\n");
  exit(1);
}

void ParseTypeAndStorageClass(
    Arena* a, TokenList* list, /* out */ Declaration* dec) {
  TokenArenaList* types = arena_alloc(a, sizeof(TokenArenaList));
  while (IsSpecifier(list->tokens[0].kind)) {
    Token token = DequeueToken(list);
    if (token.kind == tInt || token.kind == tLong) {
      LIST_APPEND(a, types, token);
      continue;
    }
    if (dec->storage_class != STORAGE_CLASS_UNDEFINED) {
      fprintf(stderr, "Invalid storage class\n");
      exit(1);
    }
    switch (token.kind) {
      case tExtern:
        dec->storage_class = EXTERN;
        break;
      case tStatic:
        dec->storage_class = STATIC;
        break;
      default:
        fprintf(stderr, "Unknown storage specifier\n");
        exit(1);
    }
  }
  dec->type = arena_alloc(a, sizeof(Type));
  *dec->type = ParseTypes(a, types);
}

Declaration* ParseDeclaration(Arena* arena, TokenList* list) {
  Declaration* dec = arena_alloc(arena, sizeof(Declaration));
  ParseTypeAndStorageClass(arena, list, dec);
  Token token = DequeueToken(list);
  ExpectTokenType(token, tIdentifier);
  dec->identifier = arena_alloc(arena, strlen(token.value) + 1);
  strcpy(dec->identifier, token.value);
  token = DequeueToken(list);
  // No initialization
  if (token.kind == tSemicolin) {
    dec->kind = D_VARIABLE_DECL;
    return dec;
  }
  if (token.kind == tAssignment) {
    dec->kind = D_VARIABLE_DECL;
    dec->init = ParseExp(arena, list, 0);
    ExpectTokenType(DequeueToken(list), tSemicolin);
    return dec;
  }
  dec->kind = D_FUNCTION_DECL;
  UndoDequeue(list);
  dec->fun = ParseFunDecl(arena, list, dec->type);
  // TODO: this is unnecessarily duplicated.
  dec->fun->name = dec->identifier;
  return dec;
}

BlockItem* ParseBlockItem(Arena* arena, TokenList* list) {
  BlockItem* item = arena_alloc(arena, sizeof(BlockItem));
  if (IsSpecifier(list->tokens[0].kind)) {
    item->kind = B_DECLARATION;
    item->declaration = ParseDeclaration(arena, list);
    return item;
  }
  item->kind = B_STATEMENT;
  item->statement = ParseStatement(arena, list);
  return item;
}

Block* ParseBlock(Arena* arena, TokenList* list) {
  Block* block = arena_alloc(arena, sizeof(Block));
  block->list = arena_alloc(arena, sizeof(BlockItemList));
  // TODO: update to use a more proper allocation strategy...
  // arenas seeming a not great strategy... perhaps I can make it work though.
  // could even be lazy and just malloc and skip free.
  while (list->tokens[0].kind != tCloseBrace) {
    LIST_APPEND(arena, block->list, ParseBlockItem(arena, list));
  }
  ExpectTokenType(DequeueToken(list), tCloseBrace);
  return block;
}

Program* ParseTokens(Arena* arena, TokenList list) {
  Program* pgrm = arena_alloc(arena, sizeof(Program));
  int i;
  pgrm->declarations = arena_alloc(arena, sizeof(DeclList));
  for (i = 0; list.tokens[0].kind != tEof; ++i) {
    LIST_APPEND(arena, pgrm->declarations, ParseDeclaration(arena, &list));
  }
  ExpectTokenType(DequeueToken(&list), tEof);
  return pgrm;
}
