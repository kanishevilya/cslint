#include "frontend/lexer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Lexer {
    Arena *arena;
    const SourceFile *file;
    DiagEngine *diags;
    const char *pos;          /* current character */
    const char *end;
    int line;
    const char *line_start;   /* used to compute columns */
    bool at_line_start;       /* only whitespace seen on this line so far */
    bool failed;
} Lexer;

/* ------------------------------------------------------------------------ */
/* Character helpers                                                        */
/* ------------------------------------------------------------------------ */

static char peek(const Lexer *lx, size_t ahead)
{
    return lx->pos + ahead < lx->end ? lx->pos[ahead] : '\0';
}

static SrcLoc current_loc(const Lexer *lx)
{
    SrcLoc loc;
    loc.line = lx->line;
    loc.col = (int)(lx->pos - lx->line_start) + 1;
    return loc;
}

static void advance(Lexer *lx)
{
    if (lx->pos >= lx->end)
        return;
    if (*lx->pos == '\n') {
        lx->line++;
        lx->line_start = lx->pos + 1;
        lx->at_line_start = true;
    }
    lx->pos++;
}

static void error_at(Lexer *lx, SrcLoc loc, const char *message)
{
    diag_emit(lx->diags, lx->file, SEV_ERROR, loc, NULL, "%s", message);
    lx->failed = true;
}

static bool is_ident_start(char c)
{
    return isalpha((unsigned char)c) || c == '_';
}

static bool is_ident_char(char c)
{
    return isalnum((unsigned char)c) || c == '_';
}

/* ------------------------------------------------------------------------ */
/* Whitespace, comments and preprocessor lines                              */
/* ------------------------------------------------------------------------ */

/* Skips a preprocessor line, honouring backslash-newline continuations. */
static void skip_directive(Lexer *lx)
{
    while (lx->pos < lx->end && *lx->pos != '\n') {
        if (*lx->pos == '\\' && peek(lx, 1) == '\n')
            advance(lx);          /* the newline is consumed below */
        advance(lx);
    }
}

/* Returns false if an unterminated block comment was found. */
static bool skip_trivia(Lexer *lx)
{
    for (;;) {
        char c = peek(lx, 0);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v' || c == '\n') {
            advance(lx);
        } else if (c == '#' && lx->at_line_start) {
            skip_directive(lx);
        } else if (c == '/' && peek(lx, 1) == '/') {
            while (lx->pos < lx->end && *lx->pos != '\n')
                advance(lx);
        } else if (c == '/' && peek(lx, 1) == '*') {
            SrcLoc start = current_loc(lx);
            advance(lx);
            advance(lx);
            while (lx->pos < lx->end && !(peek(lx, 0) == '*' && peek(lx, 1) == '/'))
                advance(lx);
            if (lx->pos >= lx->end) {
                error_at(lx, start, "unterminated comment");
                return false;
            }
            advance(lx);
            advance(lx);
        } else {
            return true;
        }
    }
}

/* ------------------------------------------------------------------------ */
/* Literals                                                                 */
/* ------------------------------------------------------------------------ */

static void lex_number(Lexer *lx, Token *tok)
{
    const char *start = lx->pos;
    bool is_float = false;

    if (peek(lx, 0) == '0' && (peek(lx, 1) == 'x' || peek(lx, 1) == 'X')) {
        advance(lx);
        advance(lx);
        while (isxdigit((unsigned char)peek(lx, 0)))
            advance(lx);
    } else {
        while (isdigit((unsigned char)peek(lx, 0)))
            advance(lx);
        if (peek(lx, 0) == '.') {
            is_float = true;
            advance(lx);
            while (isdigit((unsigned char)peek(lx, 0)))
                advance(lx);
        }
        if (peek(lx, 0) == 'e' || peek(lx, 0) == 'E') {
            is_float = true;
            advance(lx);
            if (peek(lx, 0) == '+' || peek(lx, 0) == '-')
                advance(lx);
            while (isdigit((unsigned char)peek(lx, 0)))
                advance(lx);
        }
    }
    const char *digits_end = lx->pos;

    /* Suffixes: u, l, ll (integers); f, l (floats). */
    while (strchr("uUlLfF", peek(lx, 0)) != NULL && peek(lx, 0) != '\0') {
        if (peek(lx, 0) == 'f' || peek(lx, 0) == 'F')
            is_float = true;
        advance(lx);
    }

    char *digits = arena_strndup(lx->arena, start, (size_t)(digits_end - start));
    if (is_float) {
        tok->kind = TOK_FLOAT_LIT;
        tok->float_value = strtod(digits, NULL);
    } else {
        tok->kind = TOK_INT_LIT;
        tok->int_value = strtoull(digits, NULL, 0);   /* base 0: dec, hex, octal */
    }
}

/* Decodes one (possibly escaped) character inside a char/string literal. */
static unsigned long long lex_escape(Lexer *lx)
{
    char c = peek(lx, 0);
    advance(lx);
    if (c != '\\')
        return (unsigned char)c;

    char e = peek(lx, 0);
    advance(lx);
    switch (e) {
    case 'n': return '\n';
    case 't': return '\t';
    case 'r': return '\r';
    case 'a': return '\a';
    case 'b': return '\b';
    case 'f': return '\f';
    case 'v': return '\v';
    case 'x': {
        unsigned long long value = 0;
        while (isxdigit((unsigned char)peek(lx, 0))) {
            char h = peek(lx, 0);
            value = value * 16 + (unsigned)(isdigit((unsigned char)h) ? h - '0'
                                                                    : tolower((unsigned char)h) - 'a' + 10);
            advance(lx);
        }
        return value;
    }
    default:
        if (e >= '0' && e <= '7') {           /* octal: \0, \12, \177 */
            unsigned long long value = (unsigned)(e - '0');
            for (int i = 0; i < 2 && peek(lx, 0) >= '0' && peek(lx, 0) <= '7'; i++) {
                value = value * 8 + (unsigned)(peek(lx, 0) - '0');
                advance(lx);
            }
            return value;
        }
        return (unsigned char)e;              /* \\, \', \", \? */
    }
}

static void lex_quoted(Lexer *lx, Token *tok, char quote)
{
    SrcLoc start = tok->loc;
    advance(lx);                              /* opening quote */
    unsigned long long value = 0;
    while (lx->pos < lx->end && peek(lx, 0) != quote && peek(lx, 0) != '\n')
        value = lex_escape(lx);
    if (peek(lx, 0) != quote) {
        error_at(lx, start, quote == '"' ? "unterminated string literal"
                                         : "unterminated character literal");
        return;
    }
    advance(lx);                              /* closing quote */
    tok->kind = quote == '"' ? TOK_STRING_LIT : TOK_CHAR_LIT;
    tok->int_value = value;                   /* last char; meaningful for 'c' */
}

/* ------------------------------------------------------------------------ */
/* Punctuators                                                              */
/* ------------------------------------------------------------------------ */

/* Longest punctuators first so that "<<=" wins over "<<" and "<". */
static const struct {
    const char *text;
    TokenKind kind;
} punctuators[] = {
    {"<<=", TOK_SHL_ASSIGN}, {">>=", TOK_SHR_ASSIGN}, {"...", TOK_ELLIPSIS},
    {"->", TOK_ARROW},       {"++", TOK_INC},         {"--", TOK_DEC},
    {"<=", TOK_LE},          {">=", TOK_GE},          {"==", TOK_EQ},
    {"!=", TOK_NE},          {"&&", TOK_AND_AND},     {"||", TOK_OR_OR},
    {"<<", TOK_SHL},         {">>", TOK_SHR},         {"+=", TOK_PLUS_ASSIGN},
    {"-=", TOK_MINUS_ASSIGN}, {"*=", TOK_STAR_ASSIGN}, {"/=", TOK_SLASH_ASSIGN},
    {"%=", TOK_PERCENT_ASSIGN}, {"&=", TOK_AMP_ASSIGN}, {"|=", TOK_PIPE_ASSIGN},
    {"^=", TOK_CARET_ASSIGN},
    {"(", TOK_LPAREN}, {")", TOK_RPAREN}, {"{", TOK_LBRACE},   {"}", TOK_RBRACE},
    {"[", TOK_LBRACKET}, {"]", TOK_RBRACKET}, {";", TOK_SEMI}, {",", TOK_COMMA},
    {".", TOK_DOT},    {"?", TOK_QUESTION}, {":", TOK_COLON},  {"+", TOK_PLUS},
    {"-", TOK_MINUS},  {"*", TOK_STAR},     {"/", TOK_SLASH},  {"%", TOK_PERCENT},
    {"&", TOK_AMP},    {"|", TOK_PIPE},     {"^", TOK_CARET},  {"~", TOK_TILDE},
    {"!", TOK_BANG},   {"<", TOK_LT},       {">", TOK_GT},     {"=", TOK_ASSIGN},
};

static bool lex_punctuator(Lexer *lx, Token *tok)
{
    size_t remaining = (size_t)(lx->end - lx->pos);
    for (size_t i = 0; i < ARRAY_LEN(punctuators); i++) {
        size_t len = strlen(punctuators[i].text);
        if (len <= remaining && memcmp(lx->pos, punctuators[i].text, len) == 0) {
            tok->kind = punctuators[i].kind;
            for (size_t k = 0; k < len; k++)
                advance(lx);
            return true;
        }
    }
    return false;
}

/* ------------------------------------------------------------------------ */
/* Driver                                                                   */
/* ------------------------------------------------------------------------ */

bool lex_file(Arena *arena, const SourceFile *file, DiagEngine *diags, TokenVec *out)
{
    Lexer lx = {0};
    lx.arena = arena;
    lx.file = file;
    lx.diags = diags;
    lx.pos = file->text;
    lx.end = file->text + file->length;
    lx.line = 1;
    lx.line_start = file->text;
    lx.at_line_start = true;

    for (;;) {
        if (!skip_trivia(&lx))
            return false;

        Token tok = {0};
        tok.start = lx.pos;
        tok.loc = current_loc(&lx);

        if (lx.pos >= lx.end) {
            tok.kind = TOK_EOF;
            vec_push(arena, out, tok);
            return !lx.failed;
        }

        lx.at_line_start = false;
        char c = peek(&lx, 0);

        if (is_ident_start(c)) {
            while (is_ident_char(peek(&lx, 0)))
                advance(&lx);
            tok.kind = token_keyword_kind(tok.start, (size_t)(lx.pos - tok.start));
        } else if (isdigit((unsigned char)c) || (c == '.' && isdigit((unsigned char)peek(&lx, 1)))) {
            lex_number(&lx, &tok);
        } else if (c == '"' || c == '\'') {
            lex_quoted(&lx, &tok, c);
            if (lx.failed)
                return false;
        } else if (!lex_punctuator(&lx, &tok)) {
            char message[64];
            snprintf(message, sizeof(message), "unexpected character '%c'", c);
            error_at(&lx, tok.loc, message);
            return false;
        }

        tok.length = (size_t)(lx.pos - tok.start);
        vec_push(arena, out, tok);
    }
}
