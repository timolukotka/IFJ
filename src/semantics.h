/**
 * @file semantics.h
 * @brief Semantic analysis, scopes and function metadata for IFJ26.
 * Project: IFJ26 Compiler
 * @author Matus Heldi <xheldim00>
 */

#ifndef IFJ_SEMANTICS_H
#define IFJ_SEMANTICS_H

/*
 * AI prompt: Can you check my semantics.h for any bugs and help me write
 * short Doxygen comments for the functions?
 */

#include "scanner.h"
#include "stdbool.h"
#include "symtable.h"
#include <stddef.h>

/**
 * @brief Official compiler exit codes for IFJ26.
 */
typedef enum
{
  ERR_OK = 0,        /**< Success. */
  ERR_LEX = 1,       /**< Lexical error. */
  ERR_SYNTAX = 2,    /**< Syntax or indentation error. */
  ERR_SEM_UNDEF = 3, /**< Undefined function, variable or missing @main. */
  ERR_SEM_REDEF
  = 4, /**< Redefinition of variable/function or duplicate @main. */
  ERR_SEM_PARAM = 5, /**< Wrong argument count/type or @main with params. */
  ERR_SEM_TYPE = 6,  /**< Type mismatch or failed type inference. */
  ERR_SEM_IMMUTABLE = 7, /**< Write to immutable val or parameter. */
  ERR_SEM_OTHER
  = 10, /**< Other semantic error (e.g. bare return in non-Unit). */
  ERR_INTERNAL = 99 /**< Internal compiler error (e.g. malloc failure). */
} ErrorCode;

/**
 * @brief Return-type inference state for Pass 2.
 */
typedef enum
{
  INF_UNVISITED = 0, /**< Return type not checked yet. */
  INF_VISITING,      /**< Currently inferring this function (cycle guard). */
  INF_RESOLVED       /**< Return type is known. */
} InferState;

/*
 * AI prompt: How should I check the @main function rules no parameters
 * returns Unit and return the right IFJ26 error codes?
 */

/**
 * @brief Checks @main signature (0 parameters and Unit return if annotated).
 *
 * @param param_count Number of formal parameters.
 * @param return_type Return type token or TOKEN_NONE.
 * @return ERR_OK, ERR_SEM_PARAM (5), or ERR_SEM_TYPE (6).
 */
int sem_check_main (int param_count, TokenType return_type);

/**
 * @brief Initializes the semantic analyzer, symbol table and built-in
 * functions.
 *
 * @return ERR_OK on success, or ERR_INTERNAL (99) on failure.
 */
int sem_init (void);

/**
 * @brief Frees all semantic analyzer structures and clears the symbol table.
 */
void sem_cleanup (void);

/*
 * AI prompt: How do I make local scopes, check that val cannot be changed,
 * and give variables unique names like x$3?
 */

/**
 * @brief Enters a new local scope.
 *
 * @return ERR_OK on success, or ERR_INTERNAL (99) on allocation failure.
 */
int sem_enter_scope (void);

/**
 * @brief Leaves the current local scope.
 */
void sem_exit_scope (void);

/**
 * @brief Returns the ID of the currently active scope.
 *
 * @return Active scope ID, or 0 if no scope is active.
 */
int sem_current_scope_id (void);

/**
 * @brief Defines a new variable (val or var) in the current local scope.
 *
 * @param name Variable identifier.
 * @param is_val True for val (immutable), false for var (mutable).
 * @param type Variable data type (TYPE_BOOL is rejected).
 * @return ERR_OK, ERR_SEM_REDEF (4), ERR_SEM_TYPE (6), or ERR_INTERNAL (99).
 */
int sem_define_var (const char *name, bool is_val, sym_data_type_t type);

/**
 * @brief Builds the mangled codegen variable name (e.g. "x$3") into out_buf.
 *
 * @param name Source variable identifier.
 * @param out_buf Destination buffer.
 * @param buf_size Size of destination buffer in bytes.
 * @return ERR_OK, ERR_SEM_UNDEF (3), ERR_SEM_TYPE (6), or ERR_INTERNAL (99).
 */
int sem_get_var_cg_name (const char *name, char *out_buf, size_t buf_size);

/**
 * @brief Checks whether assignment to a variable is allowed.
 *
 * @param name Target variable identifier.
 * @return ERR_OK, ERR_SEM_UNDEF (3), ERR_SEM_IMMUTABLE (7), or ERR_INTERNAL
 * (99).
 */
int sem_check_assignment (const char *name);

/**
 * @brief Checks whether an identifier can be used as a variable.
 *
 * @param name Variable identifier.
 * @return ERR_OK, ERR_SEM_UNDEF (3), ERR_SEM_TYPE (6), or ERR_INTERNAL (99).
 */
int sem_check_var_use (const char *name);

/*
 * AI prompt: Where do I keep function parameters before entering the function
 * scope and how do I check calls to functions written lower in the file?
 */

/**
 * @brief Registers a function using previously collected pending parameters.
 *
 * @param name Function identifier.
 * @param param_count Unused (pending parameter count is used instead).
 * @param ret_type Explicit return type token or TOKEN_NONE.
 * @return ERR_OK, ERR_SEM_REDEF (4), or ERR_INTERNAL (99).
 */
int sem_define_func (const char *name, int param_count, TokenType ret_type);

/**
 * @brief Registers a function with explicit @main and return-type flags.
 *
 * @param name Function identifier.
 * @param is_main True if this function is @main.
 * @param has_explicit_ret True if a return type was explicitly given.
 * @param ret_type Explicit return type token or TOKEN_NONE.
 * @return ERR_OK, ERR_SEM_REDEF (4), or ERR_INTERNAL (99).
 */
int sem_define_func_full (const char *name, bool is_main,
                          bool has_explicit_ret, TokenType ret_type);

/**
 * @brief Clears the temporary list of formal parameters.
 */
void sem_clear_params (void);

/**
 * @brief Appends a formal parameter to the temporary parameter list.
 *
 * @param name Parameter name (must be unique within the function).
 * @param type Parameter type token.
 * @return ERR_OK, ERR_SEM_REDEF (4), or ERR_INTERNAL (99).
 */
int sem_add_param (const char *name, TokenType type);

/**
 * @brief Inserts all pending formal parameters into the current scope as
 * immutable vals.
 *
 * @return ERR_OK on success, or ERR_INTERNAL (99) on failure.
 */
int sem_push_params_to_scope (void);

/**
 * @brief Returns the number of currently stored pending parameters.
 *
 * @return Number of pending parameters.
 */
int sem_get_pending_param_count (void);

/**
 * @brief Returns the name of a pending parameter by index.
 *
 * @param index Zero-based parameter index.
 * @return Parameter name, or NULL if index is out of bounds.
 */
const char *sem_get_pending_param_name (int index);

/**
 * @brief Checks argument count of a call (queues forward calls if not yet
 * defined).
 *
 * @param name Called function identifier.
 * @param arg_count Number of passed arguments.
 * @return ERR_OK, ERR_SEM_UNDEF (3), ERR_SEM_PARAM (5), or ERR_INTERNAL (99).
 */
int sem_check_func_call (const char *name, int arg_count);

/**
 * @brief Validates a function call including existence, argument count and
 * argument types.
 *
 * @param name Called function identifier.
 * @param arg_types Array of passed argument types.
 * @param arg_count Number of passed arguments.
 * @return ERR_OK, ERR_SEM_UNDEF (3), ERR_SEM_PARAM (5), ERR_SEM_TYPE (6), or
 * ERR_INTERNAL (99).
 */
int sem_check_call_args (const char *name, const sym_data_type_t *arg_types,
                         int arg_count);

/**
 * @brief Validates all forward function calls queued during single-pass
 * parsing.
 *
 * @return ERR_OK, ERR_SEM_UNDEF (3), or ERR_SEM_PARAM (5).
 */
int sem_validate_pending_calls (void);

/*
 * AI prompt: What functions do I need in semantics.h to check if a function
 * exists is built-in and get its types?
 */

/**
 * @brief Checks if a function is registered in the semantic metadata table.
 *
 * @param name Function identifier.
 * @return True if found, false otherwise.
 */
bool sem_func_exists (const char *name);

/**
 * @brief Checks if a function is one of the built-in functions.
 *
 * @param name Function identifier.
 * @return True if built-in, false otherwise.
 */
bool sem_func_is_builtin (const char *name);

/**
 * @brief Checks if a function had an explicit return type annotation.
 *
 * @param name Function identifier.
 * @return True if return type was specified, false otherwise.
 */
bool sem_func_has_explicit_ret (const char *name);

/**
 * @brief Returns the resolved or declared return type of a function.
 *
 * @param name Function identifier.
 * @return Function return type, or TYPE_UNIT if unknown.
 */
sym_data_type_t sem_get_func_ret_type (const char *name);

/**
 * @brief Returns the expected type of a function parameter at index.
 *
 * @param name Function identifier.
 * @param index Zero-based parameter index.
 * @return Parameter type, or TYPE_UNIT if out of range or any-typed.
 */
sym_data_type_t sem_get_func_param_type (const char *name, int index);

/*
 * AI prompt: How do I track if a functions return type is already known or
 * still being checked so recursive functions don't loop forever
 */

/**
 * @brief Returns the current Pass 2 inference state of a function.
 *
 * @param name Function identifier.
 * @return Current InferState, or INF_UNVISITED if unknown.
 */
InferState sem_get_func_infer_state (const char *name);

/**
 * @brief Updates a function's Pass 2 inference state and resolved return type.
 *
 * @param name Function identifier.
 * @param state New inference state.
 * @param resolved_ret Inferred return type (used when state is INF_RESOLVED).
 */
void sem_set_func_infer_state (const char *name, InferState state,
                               sym_data_type_t resolved_ret);

/**
 * @brief Returns a pointer to the active symbol table.
 *
 * @return Pointer to sym_table_t.
 */
sym_table_t *sem_get_symtable (void);

/**
 * @brief Converts a scanner type token to sym_data_type_t.
 *
 * @param type Scanner token type.
 * @return Corresponding sym_data_type_t (defaults to TYPE_UNIT).
 */
sym_data_type_t sem_token_to_sym_type (TokenType type);

/*
 * AI prompt: How should I write one simple function to check if two types
 * match while also allowing Int to be used where Double is expected?
 */

/**
 * @brief Checks type compatibility (allows exact match or implicit Int ->
 * Double).
 *
 * @param target Expected type.
 * @param expr_type Actual expression type.
 * @return ERR_OK if compatible, or ERR_SEM_TYPE (6) otherwise.
 */
int sem_check_type_compatibility (sym_data_type_t target,
                                  sym_data_type_t expr_type);

#endif // IFJ_SEMANTICS_H
