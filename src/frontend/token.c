#include "frontend/token.h"

#include <string.h>

static const char *const token_names[TOK_COUNT] = {
#define X(name, spelling) [TOK_##name] = spelling,
    TOKEN_LIST(X)
#undef X
};

const char *token_kind_name(TokenKind kind)
{
    if ((int)kind < 0 || kind >= TOK_COUNT)
        return "<invalid token>";
    return token_names[kind];
}

TokenKind token_keyword_kind(const char *word, size_t length)
{
    for (int k = TOK_FIRST_KEYWORD; k <= TOK_LAST_KEYWORD; k++) {
        const char *spelling = token_names[k];
        if (strlen(spelling) == length && memcmp(spelling, word, length) == 0)
            return (TokenKind)k;
    }
    return TOK_IDENT;
}
