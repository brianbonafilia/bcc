#include "lexer.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TOKENS 1000

bool IsBreak(char c) {
  if (isspace(c)) {
    return true;
  }
  if (c == EOF) {
    return true;
  }
  char *brk = BRK;
  while (*brk != '\0') {
    if (c == *brk) {
      return true;
    }
    brk++;
  }
  return false;
}

bool IsIdentifierChar(char c) { return isalpha(c) || c == '_' || isnumber(c); }

Token GetAlphaToken(FILE *fp) {
  Token result;
  int index = 0;
  char c = fgetc(fp);
  while (IsIdentifierChar(c)) {
    result.value[index++] = c;
    c = fgetc(fp);
  }

  ungetc(c, fp);
  result.value[index] = '\0';
  if (IsBreak(c)) {
    if (strcmp(result.value, "int") == 0) {
      result.kind = tInt;
      return result;
    }
    if (strcmp(result.value, "long") == 0) {
      result.kind = tLong;
      return result;
    }
    if (strcmp(result.value, "return") == 0) {
      result.kind = tReturn;
      return result;
    }
    if (strcmp(result.value, "void") == 0) {
      result.kind = tVoid;
      return result;
    }
    if (strcmp(result.value, "if") == 0) {
      result.kind = tIf;
      return result;
    }
    if (strcmp(result.value, "else") == 0) {
      result.kind = tElse;
      return result;
    }
    if (strcmp(result.value, "goto") == 0) {
      result.kind = tGoto;
      return result;
    }
    if (strcmp(result.value, "break") == 0) {
      result.kind = tBreak;
      return result;
    }
    if (strcmp(result.value, "continue") == 0) {
      result.kind = tContinue;
      return result;
    }
    if (strcmp(result.value, "do") == 0) {
      result.kind = tDo;
      return result;
    }
    if (strcmp(result.value, "while") == 0) {
      result.kind = tWhile;
      return result;
    }
    if (strcmp(result.value, "for") == 0) {
      result.kind = tFor;
      return result;
    }
    if (strcmp(result.value, "switch") == 0) {
      result.kind = tSwitch;
      return result;
    }
    if (strcmp(result.value, "case") == 0) {
      result.kind = tCase;
      return result;
    }
    if (strcmp(result.value, "default") == 0) {
      result.kind = tDefault;
      return result;
    }
    if (strcmp(result.value, "extern") == 0) {
      result.kind = tExtern;
      return result;
    }
    if (strcmp(result.value, "static") == 0) {
      result.kind = tStatic;
      return result;
    }
    result.kind = tIdentifier;
    return result;
  }
  result.kind = tInvalidToken;
  return result;
}

Token GetConstantToken(FILE *fp) {
  Token result;
  int index = 0;
  char c = fgetc(fp);
  result.value[index++] = c;
  c = fgetc(fp);
  if (c == 'x' || c == 'X') {
    result.value[index++] = c;
    c = fgetc(fp);
  }
  while (isxdigit(c)) {
    result.value[index++] = c;
    c = fgetc(fp);
  }
  // for kind identifier suffixes we can read them and move forward.
  if (c == 'l' || c == 'L') {
    c = fgetc(fp);
  }
  ungetc(c, fp);
  result.value[index] = '\0';
  if (IsBreak(c)) {
    result.kind = tConstant;
    return result;
  }
  result.kind = tInvalidToken;
  return result;
}

Token NextToken(FILE *fp) {
  Token result;
  char c = fgetc(fp);
  // trim whitespace before next token.
  while (isspace(c)) {
    c = fgetc(fp);
  }
  if (c == EOF) {
    result.kind = tEof;
    return result;
  }
  switch (c) {
    case '{':
      result.kind = tOpenBrace;
      return result;
    case '}':
      result.kind = tCloseBrace;
      return result;
    case '(':
      result.kind = tOpenParen;
      return result;
    case ')':
      result.kind = tCloseParen;
      return result;
    case ';':
      result.kind = tSemicolin;
      return result;
    case '~':
      result.kind = tTilde;
      return result;
    case '-':
      c = fgetc(fp);
      if (c == '-') {
        result.kind = tDecrement;
        return result;
      } else if (c == '=') {
        result.kind = tMinusEquals;
        return result;
      }
      ungetc(c, fp);
      result.kind = tMinus;
      return result;
    case '+':
      c = fgetc(fp);
      if (c == '+') {
        result.kind = tIncrement;
        return result;
      } else if (c == '=') {
        result.kind = tPlusEquals;
        return result;
      }
      ungetc(c, fp);
      result.kind = tPlus;
      return result;
    case '/':
      c = fgetc(fp);
      if (c == '/') {
        result.kind = tInvalidToken;
        strcpy(result.value, "//");
        return result;
      } else if (c == '=') {
        result.kind = tDividesEquals;
        return result;
      }
      ungetc(c, fp);
      result.kind = tForSlash;
      return result;
    case '*':
      c = fgetc(fp);
      if (c == '*') {
        result.kind = tInvalidToken;
        strcpy(result.value, "**");
        return result;
      } else if (c == '=') {
        result.kind = tMultiplyEquals;
        return result;
      }
      ungetc(c, fp);
      result.kind = tAsterik;
      return result;
    case '%':
      c = fgetc(fp);
      if (c == '=') {
        result.kind = tModuloEquals;
        return result;
      }
      ungetc(c, fp);
      result.kind = tModulo;
      return result;
    case '!':
      c = fgetc(fp);
      if (c == '=') {
        result.kind = tNotEqual;
        return result;
      }
      ungetc(c, fp);
      result.kind = tLogicalNot;
      return result;
    case '=':
      c = fgetc(fp);
      if (c == '=') {
        result.kind = tEqual;
        return result;
      }
      ungetc(c, fp);
      result.kind = tAssignment;
      return result;
    case '|': {
      c = fgetc(fp);
      if (c == '|') {
        result.kind = tLogicalOr;
        return result;
      } else if (c == '=') {
        result.kind = tOrEquals;
        return result;
      }
      ungetc(c, fp);
      result.kind = tOr;
      return result;
    }
    case '&': {
      c = fgetc(fp);
      if (c == '&') {
        result.kind = tLogicalAnd;
        return result;
      } else if (c == '=') {
        result.kind = tAndEquals;
        return result;
      }
      ungetc(c, fp);
      result.kind = tAnd;
      return result;
    }
    case '^':
      c = fgetc(fp);
      if (c == '=') {
        result.kind = tXorEquals;
        return result;
      }
      result.kind = tXor;
      return result;
    case '<': {
      c = fgetc(fp);
      if (c == '<') {
        c = fgetc(fp);
        if (c == '=') {
          result.kind = tLShiftEquals;
          return result;
        }
        ungetc(c, fp);
        result.kind = tLeftShift;
        return result;
      } else if (c == '=') {
        result.kind = tLessOrEqual;
        return result;
      }
      ungetc(c, fp);
      result.kind = tLessThan;
      return result;
    }
    case '>': {
      c = fgetc(fp);
      if (c == '>') {
        c = fgetc(fp);
        if (c == '=') {
          result.kind = tRShiftEquals;
          return result;
        }
        result.kind = tRightShift;
        return result;
      } else if (c == '=') {
        result.kind = tGreaterOrEqual;
        return result;
      }
      ungetc(c, fp);
      result.kind = tGreaterThan;
      return result;
    }
    case '?':
      result.kind = tQuestion;
      return result;
    case ':':
      result.kind = tColon;
      return result;
    case ',':
      result.kind = tComma;
      return result;
    case 'a' ... 'z':
    case 'A' ... 'Z':
    case '_':
      ungetc(c, fp);
      return GetAlphaToken(fp);
    case '0' ... '9':
      ungetc(c, fp);
      return GetConstantToken(fp);
    default:
      result.kind = tInvalidToken;
      result.value[0] = c;
      result.value[1] = '\0';
      return result;
  }
}

TokenList Lex(FILE *fp) {
  TokenList token_list;
  Token *tokens = malloc(sizeof(Token) * MAX_TOKENS);
  token_list.tokens = tokens;
  int index = 0;
  Token next_token = NextToken(fp);
  while (next_token.kind != tInvalidToken && next_token.kind != tEof) {
    tokens[index++] = next_token;
    next_token = NextToken(fp);
  }
  tokens[index++] = next_token;
  token_list.length = index;
  return token_list;
}

Token DequeueToken(TokenList *token_list) {
  token_list->length--;
  return *token_list->tokens++;
}

void UndoDequeue(TokenList * list) {
  list->length++;
  list->tokens--;
}

const char *TokenTypeStr(TokenKind type) { return TypeStr[type]; }
