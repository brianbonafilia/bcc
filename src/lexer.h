#ifndef BCC_SRC_LEXER_H
#define BCC_SRC_LEXER_H

#include <stdio.h>

#include "arena.h"

#define BRK "{}();~-+*/%|^&<>=:,?"

static const char *TypeStr[] = {
    "tAssignment",
    "tInvalidToken",
    "tIdentifier",
    "tConstant",
    "tInt",
    "tLong",
    "tVoid",
    "tReturn",
    "tOpenParen",
    "tCloseParen",
    "tOpenBrace",
    "tCloseBrace",
    "tSemicolin",
    "tMinus",
    "tPlus",
    "tAsterik",
    "tForSlash",
    "tModulo",
    "tIncrement",
    "tDecrement",
    "tAnd",
    "tOr",
    "tXor",
    "tLeftShift",
    "tRightShift",
    "tTilde",
    "tLogicalNot",
    "tLogicalAnd",
    "tLogicalOr",
    "tEqual",
    "tNotEqual",
    "tLessThan",
    "tGreaterThan",
    "tLessOrEqual",
    "tGreaterOrEqual",
    "tPlusEquals",
    "tMinusEquals",
    "tMultiplyEquals",
    "tDividesEquals",
    "tModuloEquals",
    "tAndEquals",
    "tOrEquals",
    "tXorEquals",
    "tLShiftEquals",
    "tIf",
    "tElse",
    "tQuestion",
    "tColon",
    "tRShiftEquals",
    "tLabel",
    "tGoto",
    "tBreak",
    "tContinue",
    "tDo",
    "tWhile",
    "tFor",
    "tSwitch",
    "tCase",
    "tDefault",
    "tComma",
    "tExtern",
    "tStatic",
    "tEof"
};

typedef enum {
  tAssignment,
  tInvalidToken,
  tIdentifier,
  tConstant,
  tInt,
  tLong,
  tVoid,
  tReturn,
  tOpenParen,
  tCloseParen,
  tOpenBrace,
  tCloseBrace,
  tSemicolin,
  tMinus,
  tPlus,
  tAsterik,
  tForSlash,
  tModulo,
  tIncrement,
  tDecrement,
  tAnd,
  tOr,
  tXor,
  tLeftShift,
  tRightShift,
  tTilde,
  tLogicalNot,
  tLogicalAnd,
  tLogicalOr,
  tEqual,
  tNotEqual,
  tLessThan,
  tGreaterThan,
  tLessOrEqual,
  tGreaterOrEqual,
  tPlusEquals,
  tMinusEquals,
  tMultiplyEquals,
  tDividesEquals,
  tModuloEquals,
  tAndEquals,
  tOrEquals,
  tXorEquals,
  tLShiftEquals,
  tRShiftEquals,
  tIf,
  tElse,
  tQuestion,
  tColon,
  tLabel,
  tGoto,
  tBreak,
  tContinue,
  tDo,
  tWhile,
  tFor,
  tSwitch,
  tCase,
  tDefault,
  tComma,
  tExtern,
  tStatic,
  tEof
} TokenKind;

typedef struct {
  TokenKind kind;
  // to be used for identifiers and constants
  // might need to rethink for digits.
  char value[120];
} Token;

typedef struct {
  Token *tokens;
  int length;
} TokenList;

DECL_LIST(TokenArenaList, Token);

Token NextToken(FILE *fp);
TokenList Lex(FILE *fp);

Token DequeueToken(TokenList *token_list);
void UndoDequeue(TokenList* list);

const char *TokenTypeStr(TokenKind type);
#endif //BCC_SRC_LEXER_H
