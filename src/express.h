/**
 * @file express.h
 * @brief Operator-precedence expression parser interface for IFJ26 compiler
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#ifndef EXPRESS_H
#define EXPRESS_H

#include <stdbool.h>

#include "scanner.h"
#include "symtable.h"

/**
 * @brief Result metadata produced by parsing an expression
 */
typedef struct {
    sym_data_type_t type;  // Resulting expression type (Int, Double, String, Unit, Bool)
    bool is_constant;      // True if the expression consists only of compile-time literals
} ExprResult;

/**
 * @brief Parses an expression using bottom-up operator-precedence parsing.
 *
 * Expects @p lookahead to already contain the first token of the expression.
 * On return, @p lookahead holds the first token immediately after the expression
 * (e.g., TOKEN_NEWLINE, TOKEN_SEMICOLON, TOKEN_KW_THEN, TOKEN_KW_DO,
 * TOKEN_COMMA, unmatched TOKEN_RPAREN, or TOKEN_EOF).
 *
 * @param lookahead Pointer to the parser's current lookahead token (in/out).
 * @param symtable  Pointer to the active symbol table for variable lookups.
 * @param result    Pointer to ExprResult populated with the inferred expression type.
 * @return 0 on success, 1 (lexical error), 2 (syntax error), 3 (undefined variable),
 *         6 (semantic type compatibility error), or 99 (internal error).
 */
int parse_expression(Token *lookahead, sym_table_t *symtable, ExprResult *result);

/**
 * @brief Emits DEFVAR instructions for global temporary variables used
 * during expression code generation (string concatenation and implicit Int -> Double).
 */
void express_emit_temp_defs(void);

#endif // EXPRESS_H

