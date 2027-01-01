// clang-format off
/*
 * Parses a list of tokens using recursive descent.
 *
 * Initially scoped down to a small grammar, which is as follows
 * <program> ::= { <declaration> }
 * <declaration> ::= <variable_declaration> | <function_declaration>
 * <function_declaration> ::= { <specifier> }+ <identifier> "(" <param_list> ")" ( <block> | ";" )
 * <function> ::= "int" <identifier> "(" "void" ")" "{" { <block_item> } "}"
 * <param_list> ::= "void"
 *                | { <type_specifier> }+ <identifier> { "," { <type_specifier> }+ <identifier> }
 * <block_item> ::= <statement> | <declaration>
* <type_specifier> ::= int | long
 * <specifier> ::= <type_specifier> | "static" | "extern"
 * <block> ::= "{" { <block_item> } "}"
 * <variable_declaration> ::= { <specifier> }+ <identifier> [ "=" <exp> ] ";"
 * <for_init> ::= <declaration> | [ <exp> ] ";"
 * <statement> ::= "return" <exp> ";"
 *      | <exp> ";"
 *      | <block>
 *      | "if" "(" <exp> ")" <statement> [ "else" <statement> ]
 *      | "goto" <identifier> ":"
 *      | <identifier> ":" <statement>
 *      | "break" ";"
 *      | "continue" ";"
 *      | "do" <statement> "while" "(" <exp> ")" ";"
 *      | "while" "(" <exp> ")" <statement>
 *      | "for" "(" <for_init> [ <exp> ] ";" [ <exp> ] ")" <statement>
 *      | "switch" "(" <exp> ")" <statement>
 *      | ";"
 * <exp> ::= <factor> | <exp> <binop> <exp> | <exp> "?" <exp> ":" <exp>
 * <factor> ::= <const> | <identifier> | <unop> <factor> | "(" <exp> ")"
 *              | <identifier> "(" <argument_list> ")"
 *              | "(" { <type_specifier> }+ ")" + factor
 * <argument_list> ::= <exp> { "," <exp> }
 * <unop> ::= "-" | "~" | "!" | "++" | "--"
 * <postfix> ::= "++" | "--"
 * <binop> ::= "-" | "-" | "*" | "/" | "%" | "&&" | "||"
 *      | "==" | "!=" | "<" | "<=" | ">" | ">=" | "|" | "&" | "<<"
 *      | ">>" | "^"
 * <identifier> ::= ? identifier ?
 * <const> ::= <int> | <long>
 * <int> ::= ? an int token ?
 * <long> ::= ? an int or long token ?
 *
 * With the Abstract Syntax Tree Defined as
 * program = Program(declaration*)
 * block_item = S(statement) | D(declaration)
 * declaration = FunDeclaration(function_declaration) | VarDecl(variable_declaration)
 * variable_declaration = (identifier name, exp? init, kind var_type, storage_class)
 * function_definition = (identifier name, identifier* params, block? body,
 *                        kind fun_type, storage_class)
 * kind = Int | Long | FunType(kind* params, kind ret)
 * storage_class = Static | Extern
 * block = Block(block_item*)
 * for_init = InitDecl(variable_declaration) | InitExp(exp?)
 * statement = Return(exp)
 *    | Expression(exp)
 *    | If(exp condition, statement then, statement? else)
 *    | Goto(identifier label)
 *    | GotoLabel(identifier label, statement next)
 *    | CaseLabel(cond exp, statement next)
 *    | DefaultLabel(statement next)
 *    | Compound(block)
 *    | Break(identifier label)
 *    | Continue(identifier label)
 *    | While(exp condition, statement body, identifier label)
 *    | DoWhile(statement body, exp condition, identifier label)
 *    | For(for_init init, exp? condition, exp? post, statement body, identifier label)
 *    | Switch(exp condition, statement body)
 *    | null
 * exp = Constant(const)
 *    | Var(identifier)
 *    | Cast(kind target_type, exp)
 *    | Unary(unary_operator, exp)
 *    | PostFix(exp, postfix_operator)
 *    | Binary(binary_operator, exp, exp)
 *    | Assignment(exp, exp)
 *    | Conditional(exp condition, exp, exp)
 *    | FunctionCall(identifier, exp* args)
 * unary_operator = Complement | Negate | Logical Not | PreIncrement | PreDecrement
 * postfix_operator = PostIncrement | PostDecrement
 * binary_operator = Subtract | Add | Multiply | Divide | Remainder | Logical And
 *    | Logical Or | Not Equals | Equals | Less Than | Greater Than | Greater
 *    Equals | Lesser Equals | Or | And | XOr | Left Shift | Right Shift
 * const = ConstInt(int) | ConstLong(long)
 */
// clang-format on

#ifndef BCC_SRC_PARSER_H
#define BCC_SRC_PARSER_H

#include <stdbool.h>

#include "arena.h"
#include "lexer.h"
#include "types.h"

typedef struct Block Block;
typedef struct Exp Exp;
typedef struct ConditionalExp ConditionalExp;
typedef struct Statement Statement;
typedef struct IfStatement IfStatement;
typedef struct While While;
typedef struct DoWhile DoWhile;
typedef struct For For;
typedef struct ForInit ForInit;
typedef struct GotoLabel GotoLabel;
typedef struct Case Case;
typedef struct CaseList CaseList;
typedef struct SwitchStatement SwitchStatement;
typedef struct CaseStatement CaseStatement;
typedef struct DefaultStatement DefaultStatement;
typedef struct Declaration Declaration;
typedef struct Assignment Assignment;
typedef struct BlockItem BlockItem;
typedef struct PostFix PostFix;
typedef struct Function Function;
typedef struct FunCall FunCall;

typedef enum {
  eConst,
  eCast,
  eUnaryExp,
  eBinaryExp,
  eVar,
  ePostFix,
  eAssignment,
  eConditional,
  eFunCall
} ExpKind;

typedef enum { B_STATEMENT, B_DECLARATION } BlockItemKind;

typedef enum {
  COMPLEMENT,
  NEGATE,
  LOGICAL_NOT,
  PRE_INCREMENT,
  PRE_DECREMENT
} UnaryOp;

typedef enum { POST_INCREMENT, POST_DECREMENT } PostFixOp;

typedef enum {
  ADD,
  SUBTRACT,
  MULTIPLY,
  DIVIDE,
  REMAINDER,
  OR,
  XOR,
  AND,
  RIGHT_SHIFT,
  LEFT_SHIFT,
  LOGICAL_AND,
  LOGICAL_OR,
  EQUAL,
  NOT_EQUAL,
  GREATER_THAN,
  GREATER_OR_EQUAL,
  LESS_THAN,
  LESS_OR_EQUAL,
} BinaryOp;

typedef enum { I_JMP_ELSE, I_JMP_END } IfJumpKind;

typedef enum {
  S_RETURN,
  S_EXP,
  S_IF,
  S_NULL,
  S_GOTO,
  S_GOTO_LABEL,
  S_BLOCK,
  S_BREAK,
  S_CONTINUE,
  S_FOR,
  S_WHILE,
  S_DO_WHILE,
  S_SWITCH,
  S_CASE,
  S_DEFAULT
  // TODO: labeled statements generalized.
} StatementKind;

typedef enum { STORAGE_CLASS_UNDEFINED, STATIC, EXTERN } StorageClass;

typedef enum { D_VARIABLE_DECL, D_FUNCTION_DECL } DeclarationKind;

DECL_LIST(DeclList, Declaration*);
DECL_LIST(ParamList, char*);
DECL_LIST(ArgList, Exp*);

struct FunCall {
  char* name;
  ArgList* args;
};

typedef struct {
  UnaryOp op_kind;
  Exp* exp;
} UnaryExp;

typedef struct {
  BinaryOp op;
  Exp* left;
  Exp* right;
} BinaryExp;

typedef enum {
  A_EQUALS,
  A_PLUS_EQUALS,
  A_MINUS_EQUALS,
  A_MULTIPLY_EQUALS,
  A_DIVIDE_EQUALS,
  A_MODULO_EQUALS,
  A_AND_EQUALS,
  A_OR_EQUALS,
  A_XOR_EQUALS,
  A_L_SHIFT_EQUALS,
  A_R_SHIFT_EQUALS,
} AssignmentKind;

struct Assignment {
  Exp* left;
  Exp* right;
  AssignmentKind kind;
};

struct PostFix {
  Exp* exp;
  PostFixOp op;
};

struct ConditionalExp {
  Exp* cond;
  Exp* left;
  Exp* right;
};

typedef enum {
  CONST_INT,
  CONST_LONG
} ConstKind;

typedef struct {
  ConstKind kind;
  union {
    int i_val;
    long l_val;
  };
} Constant;

typedef struct {
  Type* target;
  Exp* exp;
} Cast;

struct Exp {
  ExpKind kind;
  union {
    Constant const_val;
    Cast cast;
    char* identifier;
    Assignment assignment;
    UnaryExp unary_exp;
    BinaryExp binary_exp;
    PostFix post_fix;
    ConditionalExp conditional_exp;
    FunCall fun_call;
  };
};

struct IfStatement {
  Exp* cond;
  Statement* statement;
  bool has_else;
  Statement* else_statement;
};

struct Case {
  int val;
  bool is_default;
  char* label;
};

struct CaseList {
  int size;
  int capacity;
  bool has_default;
  char* default_label;
  Case* list;
};

struct SwitchStatement {
  Exp* cond;
  Statement* body;
  char* identifier;
  CaseList* cases;
  // TODO: we need to track cases, for building eventual jump table or
  // conditionals.
};

struct CaseStatement {
  Exp* cond;
  Statement* statement;
  char* identifier;
};

struct DefaultStatement {
  Statement* statement;
  char* identifier;
};

struct GotoLabel {
  char* identifier;
  Statement* statement;
};

struct While {
  Exp* cond;
  Statement* body;
  char* identifier;
};

typedef enum {
  FI_DECLARATION,
  FI_EXP,
} ForInitKind;

struct ForInit {
  ForInitKind kind;
  union {
    Declaration* dec;
    Exp* exp;
  };
};

struct For {
  ForInit* for_init;
  Exp* cond;
  Exp* post;
  Statement* body;
  char* identifier;
};

struct Statement {
  StatementKind kind;
  union {
    Block* block;
    Exp* exp;
    IfStatement* if_statement;
    While* s_while;
    For* s_for;
    char* label_identifier;
    GotoLabel* goto_label;
    SwitchStatement* s_switch;
    CaseStatement* s_case;
    DefaultStatement* s_default;
  };
};

struct Declaration {
  DeclarationKind kind;
  char* identifier;
  StorageClass storage_class;
  Type* type;
  union {
    Exp* init;
    Function* fun;
  };
};

typedef struct {
  BlockItem** items;
  int length;
  int capacity;
} BlockItemList;

struct Function {
  char* name;
  ParamList* params;
  Block* body;
};

struct BlockItem {
  BlockItemKind kind;
  union {
    Statement* statement;
    Declaration* declaration;
  };
};

struct Block {
  BlockItemList* list;
};

typedef struct {
  DeclList* declarations;
} Program;

bool IsUnaryAssignment(UnaryOp op);
Program* ParseTokens(Arena* arena, TokenList list);
#endif  // BCC_SRC_PARSER_H
