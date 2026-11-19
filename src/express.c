/**
 * @file express.c
 * @brief Operator-precedence expression parser implementation for IFJ26 compiler
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#include "express.h"

#include <stddef.h>

#define EXPR_SUCCESS       0
#define EXPR_ERR_LEXICAL   1
#define EXPR_ERR_SYNTAX    2
#define EXPR_ERR_UNDEFINED 3
#define EXPR_ERR_TYPE      6
#define EXPR_ERR_INTERNAL  99

/**
 * @brief Terminal symbol categories used to index the precedence table
 */
typedef enum {
    PREC_UNARY_MINUS = 0, // Unary '-'
    PREC_MUL_DIV,         // '*', '/'
    PREC_ADD_SUB,         // '+', binary '-'
    PREC_REL,             // '<', '<=', '>', '>='
    PREC_EQ,              // '==', '!='
    PREC_LPAREN,          // '('
    PREC_RPAREN,          // ')'
    PREC_OPERAND,         // Identifier or literal (Int, Double, String)
    PREC_DOLLAR,          // Expression start/end delimiter '$'
    PREC_COUNT
} PrecSymbol;

/**
 * @brief Actions in the operator-precedence table
 */
typedef enum {
    ACT_SHIFT,  // '<' : shift incoming token onto the stack
    ACT_REDUCE, // '>' : reduce handle on top of the stack
    ACT_EQUAL,  // '=' : matching parentheses or operand pair
    ACT_DONE,   // '$' vs '$' : parsing complete
    ACT_ERR     // Syntax error in expression
} PrecAction;

/**
 * @brief Operator-precedence table indexed as prec_table[stack_top][input]
 *
 * Rows/columns match PrecSymbol order:
 *   u-, * /, + -, rel, eq, (, ), i, $
 */
static const PrecAction prec_table[PREC_COUNT][PREC_COUNT] = {
    /*               u-         * /         + -         rel         eq          (          )           i          $         */
    /* u-  */ { ACT_SHIFT, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* * / */ { ACT_SHIFT, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* + - */ { ACT_SHIFT, ACT_SHIFT,  ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* rel */ { ACT_SHIFT, ACT_SHIFT,  ACT_SHIFT,  ACT_ERR,    ACT_ERR,    ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* eq  */ { ACT_SHIFT, ACT_SHIFT,  ACT_SHIFT,  ACT_ERR,    ACT_ERR,    ACT_SHIFT, ACT_REDUCE, ACT_SHIFT, ACT_REDUCE },
    /* (   */ { ACT_SHIFT, ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT, ACT_EQUAL,  ACT_SHIFT, ACT_ERR    },
    /* )   */ { ACT_ERR,   ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_ERR,   ACT_REDUCE, ACT_ERR,   ACT_REDUCE },
    /* i   */ { ACT_ERR,   ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_REDUCE, ACT_ERR,   ACT_REDUCE, ACT_ERR,   ACT_REDUCE },
    /* $   */ { ACT_SHIFT, ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT,  ACT_SHIFT, ACT_ERR,    ACT_SHIFT, ACT_DONE   }
};

/**
 * @brief Maps a lexical TokenType to its precedence-table symbol category.
 *
 * @param type           Current lookahead TokenType.
 * @param expect_operand True at expression start, after '(', or after an operator.
 * @param open_parens    Number of currently unmatched '(' on the expression stack.
 */
static PrecSymbol token_to_prec_symbol(TokenType type, bool expect_operand, int open_parens)
{
    switch (type) {
        case TOKEN_MINUS:
            return expect_operand ? PREC_UNARY_MINUS : PREC_ADD_SUB;
        case TOKEN_PLUS:
            return PREC_ADD_SUB;
        case TOKEN_MUL:
        case TOKEN_DIV:
            return PREC_MUL_DIV;
        case TOKEN_LT:
        case TOKEN_LTE:
        case TOKEN_GT:
        case TOKEN_GTE:
            return PREC_REL;
        case TOKEN_EQ:
        case TOKEN_NEQ:
            return PREC_EQ;
        case TOKEN_LPAREN:
            return PREC_LPAREN;
        case TOKEN_RPAREN:
            return (open_parens > 0) ? PREC_RPAREN : PREC_DOLLAR;
        case TOKEN_IDENTIFIER:
        case TOKEN_LIT_INT:
        case TOKEN_LIT_DOUBLE:
        case TOKEN_LIT_STRING:
            return PREC_OPERAND;
        default:
            return PREC_DOLLAR;
    }
}

int parse_expression(Token *lookahead, sym_table_t *symtable, ExprResult *result)
{
    (void)symtable;
    if (lookahead == NULL || result == NULL) {
        return EXPR_ERR_INTERNAL;
    }

    PrecSymbol sym = token_to_prec_symbol(lookahead->type, true, 0);
    PrecAction act = prec_table[PREC_DOLLAR][sym];
    if (act == ACT_ERR || act == ACT_DONE) {
        return EXPR_ERR_SYNTAX;
    }

    result->type = TYPE_UNIT;
    result->is_constant = false;
    return EXPR_SUCCESS;
}
