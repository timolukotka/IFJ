/**
 * @file express.h
 * @brief Operator-precedence expression parser interface for IFJ26 compiler
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#ifndef EXPRESS_H
#define EXPRESS_H

#include <stdbool.h>
#include <stddef.h>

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
 * @brief Parses an expression from a pre-tokenized buffer.
 *
 * Reads expression tokens starting at @c *pos in @p tokens without mutating or
 * freeing elements of @p tokens. On return, @c *pos points to the first token
 * immediately after the expression (or equals @p token_count if consumed to end).
 *
 * Supports three execution modes:
 * - Pass 1 (syntax only): @p symtable == NULL && !@p emit_code
 * - Pass 2 (dry-run semantic type check): @p symtable != NULL && !@p emit_code
 * - Pass 3 (semantic check + IFJcode26 emission): @p symtable != NULL && @p emit_code
 *
 * Passing @p symtable == NULL with @p emit_code == true is invalid and returns 99.
 *
 * @param tokens      Array of buffered tokens owned by the caller.
 * @param token_count Number of tokens in @p tokens.
 * @param pos         In/out index into @p tokens for the current lookahead token.
 * @param symtable    Active symbol table (may be NULL when @p emit_code is false).
 * @param emit_code   Whether to emit IFJcode26 instructions during reduction.
 * @param result      Pointer to ExprResult populated with the expression metadata.
 * @return 0 on success, 2 (syntax error), 3 (undefined variable),
 *         6 (semantic type compatibility error), or 99 (internal error).
 */
int parse_expression_tokens(const Token *tokens,
                            size_t token_count,
                            size_t *pos,
                            sym_table_t *symtable,
                            bool emit_code,
                            ExprResult *result);

#endif // EXPRESS_H

