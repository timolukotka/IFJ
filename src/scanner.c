/**
 * @file scanner.c
 * @brief Lexical analyzer implementation for IFJ26 compiler
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#include "scanner.h"

#include <stdlib.h>

#define MAX_INDENT_STACK 256

/**
 * @brief Internal scanner state tracking line, column, parentheses depth, and indentation
 */
static struct {
    int indent_stack[MAX_INDENT_STACK];
    int indent_top;
    int dedents_pending;
    int paren_depth;
    int line;
    int column;
    bool at_line_start;
    bool eof_reached;
} scanner_state;

void scanner_init(void)
{
    scanner_state.indent_stack[0] = 0;
    scanner_state.indent_top = 0;
    scanner_state.dedents_pending = 0;
    scanner_state.paren_depth = 0;
    scanner_state.line = 1;
    scanner_state.column = 1;
    scanner_state.at_line_start = true;
    scanner_state.eof_reached = false;
}

int get_next_token(Token *token)
{
    if (token == NULL) {
        return 99;
    }

    token->type = TOKEN_EOF;
    token->value.int_val = 0;
    token->line = scanner_state.line;
    token->column = scanner_state.column;

    return 0;
}

void token_free(Token *token)
{
    if (token == NULL) {
        return;
    }

    if (token->type == TOKEN_IDENTIFIER || token->type == TOKEN_LIT_STRING) {
        free(token->value.str_val);
        token->value.str_val = NULL;
    }

    token->type = TOKEN_NONE;
    token->value.int_val = 0;
    token->line = 0;
    token->column = 0;
}

const char *token_type_to_string(TokenType type)
{
    switch (type) {
        case TOKEN_NONE:            return "TOKEN_NONE";
        case TOKEN_EOF:             return "TOKEN_EOF";
        case TOKEN_NEWLINE:         return "TOKEN_NEWLINE";
        case TOKEN_INDENT:          return "TOKEN_INDENT";
        case TOKEN_DEDENT:          return "TOKEN_DEDENT";
        case TOKEN_MAIN_ANNOTATION: return "TOKEN_MAIN_ANNOTATION";

        case TOKEN_KW_DEF:          return "TOKEN_KW_DEF";
        case TOKEN_KW_IF:           return "TOKEN_KW_IF";
        case TOKEN_KW_THEN:         return "TOKEN_KW_THEN";
        case TOKEN_KW_ELSE:         return "TOKEN_KW_ELSE";
        case TOKEN_KW_WHILE:        return "TOKEN_KW_WHILE";
        case TOKEN_KW_VAL:          return "TOKEN_KW_VAL";
        case TOKEN_KW_VAR:          return "TOKEN_KW_VAR";
        case TOKEN_KW_RETURN:       return "TOKEN_KW_RETURN";
        case TOKEN_KW_IMPORT:       return "TOKEN_KW_IMPORT";

        case TOKEN_TYPE_INT:        return "TOKEN_TYPE_INT";
        case TOKEN_TYPE_DOUBLE:     return "TOKEN_TYPE_DOUBLE";
        case TOKEN_TYPE_STRING:     return "TOKEN_TYPE_STRING";
        case TOKEN_TYPE_UNIT:       return "TOKEN_TYPE_UNIT";

        case TOKEN_IDENTIFIER:      return "TOKEN_IDENTIFIER";
        case TOKEN_LIT_INT:         return "TOKEN_LIT_INT";
        case TOKEN_LIT_DOUBLE:      return "TOKEN_LIT_DOUBLE";
        case TOKEN_LIT_STRING:      return "TOKEN_LIT_STRING";

        case TOKEN_ASSIGN:          return "TOKEN_ASSIGN";
        case TOKEN_PLUS:            return "TOKEN_PLUS";
        case TOKEN_MINUS:           return "TOKEN_MINUS";
        case TOKEN_MUL:             return "TOKEN_MUL";
        case TOKEN_DIV:             return "TOKEN_DIV";

        case TOKEN_EQ:              return "TOKEN_EQ";
        case TOKEN_NEQ:             return "TOKEN_NEQ";
        case TOKEN_LT:              return "TOKEN_LT";
        case TOKEN_LTE:             return "TOKEN_LTE";
        case TOKEN_GT:              return "TOKEN_GT";
        case TOKEN_GTE:             return "TOKEN_GTE";

        case TOKEN_LPAREN:          return "TOKEN_LPAREN";
        case TOKEN_RPAREN:          return "TOKEN_RPAREN";
        case TOKEN_COLON:           return "TOKEN_COLON";
        case TOKEN_COMMA:           return "TOKEN_COMMA";
        case TOKEN_DOT:             return "TOKEN_DOT";

        default:                    return "TOKEN_UNKNOWN";
    }
}
