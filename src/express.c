/**
 * @file express.c
 * @brief Operator-precedence expression parser implementation for IFJ26 compiler
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#include "express.h"

#include <stddef.h>

int parse_expression(Token *lookahead, sym_table_t *symtable, ExprResult *result)
{
    (void)symtable;
    if (lookahead == NULL || result == NULL) {
        return 99;
    }
    result->type = TYPE_UNIT;
    result->is_constant = false;
    return 0;
}
