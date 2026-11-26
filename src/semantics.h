/* Project IFJ26, Author: Matus Heldi (xheldim00) */

#ifndef IFJ_SEMANTICS_H
#define IFJ_SEMANTICS_H

#include "scanner.h"
#include "stdbool.h"
#include "symtable.h"
#include <stddef.h>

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

// Return-type inference state for Pass 2
typedef enum {
  INF_UNVISITED = 0,
  INF_VISITING,
  INF_RESOLVED
} InferState;

/*
 * Checks whether the @main function signature conforms to IFJ26:
 * - Must have 0 parameters (returns ERR_SEM_PARAM / 5 if not)
 * - Must return Unit (returns ERR_SEM_TYPE / 6 if not)
 */
int sem_check_main(int param_count, TokenType return_type);

/*
 * Initializes semantic analyzer and symbol table
 */
int sem_init(void);

/*
 * Cleans up semantic analyzer and frees symbol table + metadata
 */
void sem_cleanup(void);

/*
 * Enters a new scope (entering function body, if branch, while loop)
 */
int sem_enter_scope(void);

/*
 * Leaves the current scope
 */
void sem_exit_scope(void);

/*
 * Defines a variable (val or var) in the current local scope
 * - Checks for illegal redefinition in the same scope (returns ERR_SEM_REDEF / 4)
 * - Stores symbol in the symbol table
 */
int sem_define_var(const char *name, bool is_val, sym_data_type_t type);

/*
 * Validates assignment to variable:
 * - Returns ERR_SEM_UNDEF (3) if variable is not defined
 * - Returns ERR_SEM_IMMUTABLE (7) if variable is immutable (val)
 */
int sem_check_assignment(const char *name);

/*
 * Validates usage of variable:
 * - Returns ERR_SEM_UNDEF (3) if variable is not defined
 */
int sem_check_var_use(const char *name);

/*
 * Defines a function in the global scope (uses pending_params for parameter types)
 */
int sem_define_func(const char *name, int param_count, TokenType ret_type);
int sem_define_func_full(const char *name, bool is_main, bool has_explicit_ret, TokenType ret_type);

/*
 * Manages formal parameters of a function
 */
void sem_clear_params(void);
int sem_add_param(const char *name, TokenType type);
int sem_push_params_to_scope(void);
int sem_get_pending_param_count(void);
const char *sem_get_pending_param_name(int index);

/*
 * Function metadata & call validation
 */
int sem_check_func_call(const char *name, int arg_count);
int sem_check_call_args(const char *name, const sym_data_type_t *arg_types, int arg_count);
int sem_validate_pending_calls(void);

bool sem_func_exists(const char *name);
bool sem_func_is_builtin(const char *name);
bool sem_func_has_explicit_ret(const char *name);
sym_data_type_t sem_get_func_ret_type(const char *name);
sym_data_type_t sem_get_func_param_type(const char *name, int index);
InferState sem_get_func_infer_state(const char *name);
void sem_set_func_infer_state(const char *name, InferState state, sym_data_type_t resolved_ret);

/*
 * Returns pointer to active symbol table
 */
sym_table_t *sem_get_symtable(void);

/*
 * Converts scanner TokenType to symbol table sym_data_type_t
 */
sym_data_type_t sem_token_to_sym_type(TokenType type);

/*
 * Checks type compatibility (allows Int -> Double promotion)
 */
int sem_check_type_compatibility(sym_data_type_t target, sym_data_type_t expr_type);

#endif // IFJ_SEMANTICS_H
