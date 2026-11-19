/* Project IFJ26, Author: Matúš Heldi (xheldim00) */

#ifndef IFJ_SEMANTICS_H
#define IFJ_SEMANTICS_H

#include "scanner.h"
#include "stdbool.h"
#include "symtable.h"

// Official compiler exit codes for IFJ26
typedef enum {
  ERR_OK = 0,
  ERR_LEX = 1,
  ERR_SYNTAX = 2,
  ERR_SEM_UNDEF = 3,      // Undefined function, variable or type; missing @main
  ERR_SEM_REDEF = 4,      // Redefinition of function, variable; duplicate @main
  ERR_SEM_PARAM = 5,      // Wrong arg count/type; @main has params
  ERR_SEM_TYPE = 6,       // Type incompatibility; @main wrong return type
  ERR_SEM_IMMUTABLE = 7,  // Write to immutable variable (val) or parameter
  ERR_SEM_OTHER = 10,     // Other semantic error
  ERR_INTERNAL = 99       // Internal compiler error (malloc failure)
} ErrorCode;

/*
 *Checks whether the @main function signature comforts to IFJ26:
 * - Must have 0 parameters (returns ERR_SEM_PARAM / 5 if not)
 * - Must return Unit (returns ERR_SEM_TYPE / 6 if not)
 */
int sem_check_main(int param_count, TokenType return_type);

/*
 *Initializes semantic analyzer and symbol table
 */
int sem_init(void);

/*
 *Cleans up semantic analyzer and frees symbol table
 */
void sem_cleanup(void);

/*
 *Enters a new scope (entering function body, if branch, while loop)
 */
int sem_enter_scope(void);

/*
 *Leaves the current scope
 */
void sem_exit_scope(void);

/*
 *Defines a variable (val or var) in the current local scope
 * - Checks for illegal redefinition in the same scope (returns ERR_SEM_REDEF / 4)
 * - Stores symbol in the symbol table
 */
int sem_define_var(const char *name, bool is_val, sym_data_type_t type);

/*
 *Validates assignment to variable:
 * - Returns ERR_SEM_UNDEF (3) if variable is not defined
 * - Returns ERR_SEM_IMMUTABLE (7) if variable is immutable (val)
 */
int sem_check_assignment(const char *name);

/*
 *Validates usage of variable:
 * - Returns ERR_SEM_UNDEF (3) if variable is not defined
 */
int sem_check_var_use(const char *name);

/*
 *Defines a function in the global:
 * - Returns ERR_SEM_REDEF (4) if function already exists
 */
int sem_define_func(const char *name, int param_count, TokenType ret_type);

/*
 *Manages formal parameters of a function:
 */
void sem_clear_params(void);
int sem_add_param(const char *name, TokenType type);
int sem_push_params_to_scope(void);

/*
 *Checks function call semantics:
 * - If function is already defined: validates argument count (ERR_SEM_PARAM / 5)
 * - If not yet defined: queues it as a pending call (supports call-before-definition)
 */
int sem_check_func_call(const char *name, int arg_count);

/*
 *Validates all pending function calls at the end of parsing:
 * - Returns ERR_SEM_UNDEF (3) if called function was never defined
 * - Returns ERR_SEM_PARAM (5) if argument count does not match
 */
int sem_validate_pending_calls(void);

/*
 *Returns pointer to active symbol table (needed by express parser)
 */
sym_table_t *sem_get_symtable(void);

/*
 * Checks type compatibility for variable assignment/initialization:
 * - Returns ERR_OK (0) if types match or implicit Int -> Double
 * - Returns ERR_SEM_TYPE (6) on type mismatch
 */
int sem_check_type_compatibility(sym_data_type_t target, sym_data_type_t expr_type);

/*
 * Helper to convert TokenType (e.g. TOKEN_TYPE_INT) to sym_data_type_t
 */
sym_data_type_t sem_token_to_sym_type(TokenType type);

#endif // IFJ_SEMANTICS_H
