/*
 * Tokens of the supported C subset.
 *
 * The list of token kinds is written once as an X-macro; it expands into the
 * TokenKind enum and into the table of printable names, so the two can
 * never get out of sync.
 */
#ifndef CSLINT_FRONTEND_TOKEN_H
#define CSLINT_FRONTEND_TOKEN_H

#include <stddef.h>

#include "util/source.h"
#include "util/vec.h"

#define TOKEN_LIST(X)                                                          \
    /* special */                                                              \
    X(EOF, "end of file")                                                      \
    X(IDENT, "identifier")                                                     \
    X(INT_LIT, "integer literal")                                              \
    X(FLOAT_LIT, "floating literal")                                           \
    X(CHAR_LIT, "character literal")                                           \
    X(STRING_LIT, "string literal")                                            \
    /* keywords: must stay between KW_AUTO and KW_NORETURN */                  \
    X(KW_AUTO, "auto")                                                         \
    X(KW_BOOL, "_Bool")                                                        \
    X(KW_BREAK, "break")                                                       \
    X(KW_CASE, "case")                                                         \
    X(KW_CHAR, "char")                                                         \
    X(KW_CONST, "const")                                                       \
    X(KW_CONTINUE, "continue")                                                 \
    X(KW_DEFAULT, "default")                                                   \
    X(KW_DO, "do")                                                             \
    X(KW_DOUBLE, "double")                                                     \
    X(KW_ELSE, "else")                                                         \
    X(KW_ENUM, "enum")                                                         \
    X(KW_EXTERN, "extern")                                                     \
    X(KW_FLOAT, "float")                                                       \
    X(KW_FOR, "for")                                                           \
    X(KW_GOTO, "goto")                                                         \
    X(KW_IF, "if")                                                             \
    X(KW_INLINE, "inline")                                                     \
    X(KW_INT, "int")                                                           \
    X(KW_LONG, "long")                                                         \
    X(KW_REGISTER, "register")                                                 \
    X(KW_RESTRICT, "restrict")                                                 \
    X(KW_RETURN, "return")                                                     \
    X(KW_SHORT, "short")                                                       \
    X(KW_SIGNED, "signed")                                                     \
    X(KW_SIZEOF, "sizeof")                                                     \
    X(KW_STATIC, "static")                                                     \
    X(KW_STRUCT, "struct")                                                     \
    X(KW_SWITCH, "switch")                                                     \
    X(KW_TYPEDEF, "typedef")                                                   \
    X(KW_UNION, "union")                                                       \
    X(KW_UNSIGNED, "unsigned")                                                 \
    X(KW_VOID, "void")                                                         \
    X(KW_VOLATILE, "volatile")                                                 \
    X(KW_WHILE, "while")                                                       \
    X(KW_NORETURN, "_Noreturn")                                                \
    /* punctuators */                                                          \
    X(LPAREN, "(")                                                             \
    X(RPAREN, ")")                                                             \
    X(LBRACE, "{")                                                             \
    X(RBRACE, "}")                                                             \
    X(LBRACKET, "[")                                                           \
    X(RBRACKET, "]")                                                           \
    X(SEMI, ";")                                                               \
    X(COMMA, ",")                                                              \
    X(DOT, ".")                                                                \
    X(ARROW, "->")                                                             \
    X(ELLIPSIS, "...")                                                         \
    X(QUESTION, "?")                                                           \
    X(COLON, ":")                                                              \
    X(PLUS, "+")                                                               \
    X(MINUS, "-")                                                              \
    X(STAR, "*")                                                               \
    X(SLASH, "/")                                                              \
    X(PERCENT, "%")                                                            \
    X(AMP, "&")                                                                \
    X(PIPE, "|")                                                               \
    X(CARET, "^")                                                              \
    X(TILDE, "~")                                                              \
    X(BANG, "!")                                                               \
    X(LT, "<")                                                                 \
    X(GT, ">")                                                                 \
    X(LE, "<=")                                                                \
    X(GE, ">=")                                                                \
    X(EQ, "==")                                                                \
    X(NE, "!=")                                                                \
    X(AND_AND, "&&")                                                           \
    X(OR_OR, "||")                                                             \
    X(SHL, "<<")                                                               \
    X(SHR, ">>")                                                               \
    X(INC, "++")                                                               \
    X(DEC, "--")                                                               \
    X(ASSIGN, "=")                                                             \
    X(PLUS_ASSIGN, "+=")                                                       \
    X(MINUS_ASSIGN, "-=")                                                      \
    X(STAR_ASSIGN, "*=")                                                       \
    X(SLASH_ASSIGN, "/=")                                                      \
    X(PERCENT_ASSIGN, "%=")                                                    \
    X(AMP_ASSIGN, "&=")                                                        \
    X(PIPE_ASSIGN, "|=")                                                       \
    X(CARET_ASSIGN, "^=")                                                      \
    X(SHL_ASSIGN, "<<=")                                                       \
    X(SHR_ASSIGN, ">>=")

typedef enum TokenKind {
#define X(name, spelling) TOK_##name,
    TOKEN_LIST(X)
#undef X
    TOK_COUNT
} TokenKind;

#define TOK_FIRST_KEYWORD TOK_KW_AUTO
#define TOK_LAST_KEYWORD TOK_KW_NORETURN

typedef struct Token {
    TokenKind kind;
    const char *start;    /* points into the source text */
    size_t length;
    SrcLoc loc;
    /* Decoded value of numeric and character literals. */
    unsigned long long int_value;
    double float_value;
} Token;

typedef VEC(Token) TokenVec;

/* Human-readable spelling: "(" for TOK_LPAREN, "identifier" for TOK_IDENT. */
const char *token_kind_name(TokenKind kind);

/* Returns the keyword kind for an identifier-like word, or TOK_IDENT. */
TokenKind token_keyword_kind(const char *word, size_t length);

#endif
