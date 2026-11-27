/**
 * @file semantics.c
 * @brief Semantic analyzer, scope management and function table
 * implementation. Project: IFJ26 Compiler
 * @author Matus Heldi <xheldim00>
 */

#include "semantics.h"
#include "codegen.h"
#include "symtable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Symbol table instance managed by the semantic analyzer. */
static sym_table_t symtable;
static bool symtable_initialized = false;

/**
 * @brief Queued function call for single-pass fallback validation.
 */
typedef struct
{
  char *name;
  int arg_count;
} pending_call_t;

static pending_call_t *pending_calls = NULL;
static int pending_call_count = 0;
static int pending_call_capacity = 0;

/**
 * @brief Pending formal parameter collected while parsing a function header.
 */
typedef struct
{
  char *name;
  TokenType type;
} param_info_t;

static param_info_t *pending_params = NULL;
static int pending_param_count = 0;
static int pending_param_capacity = 0;

/**
 * @brief Function metadata storing parameter types, built-in flags and
 * inference state.
 */
typedef struct
{
  char *name;
  bool is_builtin;
  bool is_main;
  bool is_any_param;
  bool has_explicit_ret;
  sym_data_type_t ret_type;
  InferState infer_state;
  int param_cnt;
  sym_data_type_t *param_types;
} func_meta_t;

static func_meta_t *func_table = NULL;
static int func_count = 0;
static int func_capacity = 0;

/**
 * @brief Looks up function metadata by name in func_table.
 *
 * @param name Function identifier.
 * @return Pointer to func_meta_t, or NULL if not found.
 */
static func_meta_t *
find_func_meta (const char *name)
{
  if (name == NULL)
    {
      return NULL;
    }
  for (int i = 0; i < func_count; i++)
    {
      if (strcmp (func_table[i].name, name) == 0)
        {
          return &func_table[i];
        }
    }
  return NULL;
}

/*
 * AI prompt: In C how do I grow a dynamic array of structs with realloc and
 * copy strings safely so I don't leak memory if malloc fails?
 */

/**
 * @brief Appends a function metadata record to func_table.
 *
 * @return ERR_OK on success, or ERR_INTERNAL (99) on allocation failure.
 */
static int
add_func_meta (const char *name, bool is_builtin, bool is_main,
               bool is_any_param, bool has_explicit_ret,
               sym_data_type_t ret_type, int param_cnt,
               const sym_data_type_t *param_types)
{
  if (func_count >= func_capacity)
    {
      int new_cap = func_capacity == 0 ? 16 : func_capacity * 2;
      func_meta_t *new_arr
          = realloc (func_table, sizeof (func_meta_t) * new_cap);
      if (new_arr == NULL)
        {
          return ERR_INTERNAL;
        }
      func_table = new_arr;
      func_capacity = new_cap;
    }

  func_meta_t *meta = &func_table[func_count];
  meta->name = strdup (name);
  if (meta->name == NULL)
    {
      return ERR_INTERNAL;
    }

  meta->param_types = NULL;
  if (param_cnt > 0)
    {
      meta->param_types = malloc (sizeof (sym_data_type_t) * param_cnt);
      if (meta->param_types == NULL)
        {
          free (meta->name);
          return ERR_INTERNAL;
        }
      for (int i = 0; i < param_cnt; i++)
        {
          meta->param_types[i] = param_types[i];
        }
    }

  meta->is_builtin = is_builtin;
  meta->is_main = is_main;
  meta->is_any_param = is_any_param;
  meta->has_explicit_ret = has_explicit_ret;
  meta->ret_type = ret_type;
  meta->infer_state = has_explicit_ret ? INF_RESOLVED : INF_UNVISITED;
  meta->param_cnt = param_cnt;

  func_count++;
  return ERR_OK;
}

/**
 * @brief Converts a scanner type token to sym_data_type_t.
 */
sym_data_type_t
sem_token_to_sym_type (TokenType type)
{
  switch (type)
    {
    case TOKEN_TYPE_INT:
      return TYPE_INT;
    case TOKEN_TYPE_DOUBLE:
      return TYPE_DOUBLE;
    case TOKEN_TYPE_STRING:
      return TYPE_STRING;
    case TOKEN_TYPE_UNIT:
      return TYPE_UNIT;
    default:
      return TYPE_UNIT;
    }
}

/**
 * @brief Defines a new val or var in the current local scope.
 */
int
sem_define_var (const char *name, bool is_val, sym_data_type_t type)
{
  if (name == NULL)
    {
      return ERR_INTERNAL;
    }

  if (type == TYPE_BOOL)
    {
      return ERR_SEM_TYPE;
    }

  // Semantic error 4: redefinition in the same scope
  if (symtable_search_local (&symtable, name) != NULL)
    {
      return ERR_SEM_REDEF;
    }

  sym_data_t data = { 0 };
  data.kind = is_val ? SYMBOL_VAL : SYMBOL_VAR;
  data.data_type = type;
  data.initialized = true;
  data.param_cnt = 0;

  if (!symtable_insert_symbol (&symtable, name, data))
    {
      return ERR_INTERNAL;
    }

  return ERR_OK;
}

/**
 * @brief Writes the mangled codegen name (e.g. "x$3") for a visible variable.
 */
int
sem_get_var_cg_name (const char *name, char *out_buf, size_t buf_size)
{
  if (name == NULL || out_buf == NULL || buf_size == 0)
    {
      return ERR_INTERNAL;
    }

  sym_data_t *sym = symtable_search (&symtable, name);
  if (sym == NULL)
    {
      return ERR_SEM_UNDEF;
    }
  if (sym->kind == SYMBOL_FUNC)
    {
      return ERR_SEM_TYPE;
    }

  codegen_var_name (out_buf, buf_size, name, sym->scope_id);
  return ERR_OK;
}

/**
 * @brief Validates the signature of @main (0 parameters and Unit return type).
 */
int
sem_check_main (int param_count, TokenType return_type)
{
  if (param_count != 0)
    {
      return ERR_SEM_PARAM; // Error 5: @main has parameters
    }

  if (return_type != TOKEN_TYPE_UNIT && return_type != TOKEN_NONE)
    {
      return ERR_SEM_TYPE; // Error 6: @main must return Unit
    }

  return ERR_OK;
}

/*
 * AI prompt: How should I add all 10 built-in functions to my symtable at
 * startup especially print and tostr which accept any type?
 */

/**
 * @brief Inserts one built-in function into the symbol table and metadata
 * table.
 *
 * @return ERR_OK on success, or ERR_INTERNAL (99) on failure.
 */
static int
register_builtin (const char *name, int param_count,
                  const sym_data_type_t *param_types, bool is_any_param,
                  sym_data_type_t ret_type)
{
  sym_data_t data = { 0 };
  data.kind = SYMBOL_FUNC;
  data.data_type = ret_type;
  data.initialized = true;
  data.param_cnt = param_count;

  if (!symtable_insert_symbol (&symtable, name, data))
    {
      return ERR_INTERNAL;
    }

  return add_func_meta (name, true, false, is_any_param, true, ret_type,
                        param_count, param_types);
}

/**
 * @brief Initializes the symbol table and registers all 10 built-in IFJ26
 * functions.
 */
int
sem_init (void)
{
  if (!init_symtable (&symtable))
    {
      return ERR_INTERNAL;
    }
  symtable_initialized = true;

  sym_data_type_t any_p[1] = { TYPE_UNIT };
  sym_data_type_t dbl_p[1] = { TYPE_DOUBLE };
  sym_data_type_t str_p[1] = { TYPE_STRING };
  sym_data_type_t int_p[1] = { TYPE_INT };
  sym_data_type_t ord_p[2] = { TYPE_STRING, TYPE_INT };
  sym_data_type_t sub_p[3] = { TYPE_STRING, TYPE_INT, TYPE_INT };

  // Register official 10 built-in functions into global scope
  if (register_builtin ("print", 1, any_p, true, TYPE_UNIT) != 0
      || register_builtin ("readLine", 0, NULL, false, TYPE_STRING) != 0
      || register_builtin ("readInt", 0, NULL, false, TYPE_INT) != 0
      || register_builtin ("readDouble", 0, NULL, false, TYPE_DOUBLE) != 0
      || register_builtin ("toStr", 1, any_p, true, TYPE_STRING) != 0
      || register_builtin ("toInt", 1, dbl_p, false, TYPE_INT) != 0
      || register_builtin ("strLength", 1, str_p, false, TYPE_INT) != 0
      || register_builtin ("subStr", 3, sub_p, false, TYPE_STRING) != 0
      || register_builtin ("ord", 2, ord_p, false, TYPE_INT) != 0
      || register_builtin ("chr", 1, int_p, false, TYPE_STRING) != 0)
    {
      return ERR_INTERNAL;
    }

  return ERR_OK;
}

/**
 * @brief Frees all temporary pending formal parameters.
 */
void
sem_clear_params (void)
{
  for (int i = 0; i < pending_param_count; i++)
    {
      free (pending_params[i].name);
    }
  free (pending_params);
  pending_params = NULL;
  pending_param_count = 0;
  pending_param_capacity = 0;
}

/*
 * AI prompt: Check my sem cleanup function did I miss freeing any strings
 * or dynamic arrays from func_table and pending lists?
 */

/**
 * @brief Cleans up the symbol table, pending calls, function table and
 * parameters.
 */
void
sem_cleanup (void)
{
  if (symtable_initialized)
    {
      symtable_delete_table (&symtable);
      symtable_initialized = false;
    }

  for (int i = 0; i < pending_call_count; i++)
    {
      free (pending_calls[i].name);
    }
  free (pending_calls);
  pending_calls = NULL;
  pending_call_count = 0;
  pending_call_capacity = 0;

  for (int i = 0; i < func_count; i++)
    {
      free (func_table[i].name);
      free (func_table[i].param_types);
    }
  free (func_table);
  func_table = NULL;
  func_count = 0;
  func_capacity = 0;

  sem_clear_params ();
}

/**
 * @brief Pushes a new local scope onto the symbol table.
 */
int
sem_enter_scope (void)
{
  if (!symtable_enter_scope (&symtable))
    {
      return ERR_INTERNAL;
    }
  return ERR_OK;
}

/**
 * @brief Pops the current local scope from the symbol table.
 */
void
sem_exit_scope (void)
{
  symtable_exit_scope (&symtable);
}

/**
 * @brief Returns the scope ID of the current top scope.
 */
int
sem_current_scope_id (void)
{
  if (!symtable_initialized || symtable.current_levels == NULL
      || symtable.current_levels->top == NULL)
    {
      return 0;
    }
  return symtable.current_levels->top->scope_id;
}

/*
 * AI prompt: When checking an assignment like x = 5 in what order should I
 * check if x is undefined is a function name or is a read-only val?
 */

/**
 * @brief Checks that target variable exists and is mutable (var).
 */
int
sem_check_assignment (const char *name)
{
  if (name == NULL)
    {
      return ERR_INTERNAL;
    }

  sym_data_t *sym = symtable_search (&symtable, name);
  if (sym == NULL)
    {
      return ERR_SEM_UNDEF; // Error 3: undefined variable
    }

  if (sym->kind == SYMBOL_FUNC)
    {
      return ERR_SEM_UNDEF; // Cannot assign to a function
    }

  if (sym->kind == SYMBOL_VAL)
    {
      return ERR_SEM_IMMUTABLE; // Error 7: write to immutable val
    }

  return ERR_OK;
}

/**
 * @brief Checks that identifier is a defined variable and not a function.
 */
int
sem_check_var_use (const char *name)
{
  if (name == NULL)
    {
      return ERR_INTERNAL;
    }

  sym_data_t *sym = symtable_search (&symtable, name);
  if (sym == NULL)
    {
      return ERR_SEM_UNDEF; // Error 3: undefined variable
    }

  if (sym->kind == SYMBOL_FUNC)
    {
      return ERR_SEM_TYPE; // Identifier is a function, not a variable
    }

  return ERR_OK;
}

/*
 * AI prompt: How do I save function parameters in a temp list check for same
 * names and then add them to the function as val?
 */

/**
 * @brief Adds a formal parameter to the pending list and rejects duplicates.
 */
int
sem_add_param (const char *name, TokenType type)
{
  if (name == NULL)
    {
      return ERR_INTERNAL;
    }

  // Check duplicate parameter names: Error 4
  for (int i = 0; i < pending_param_count; i++)
    {
      if (strcmp (pending_params[i].name, name) == 0)
        {
          return ERR_SEM_REDEF;
        }
    }

  if (pending_param_count >= pending_param_capacity)
    {
      int new_cap
          = pending_param_capacity == 0 ? 8 : pending_param_capacity * 2;
      param_info_t *new_arr
          = realloc (pending_params, sizeof (param_info_t) * new_cap);
      if (new_arr == NULL)
        {
          return ERR_INTERNAL;
        }
      pending_params = new_arr;
      pending_param_capacity = new_cap;
    }

  pending_params[pending_param_count].name = strdup (name);
  if (pending_params[pending_param_count].name == NULL)
    {
      return ERR_INTERNAL;
    }
  pending_params[pending_param_count].type = type;
  pending_param_count++;

  return ERR_OK;
}

/**
 * @brief Returns the count of pending formal parameters.
 */
int
sem_get_pending_param_count (void)
{
  return pending_param_count;
}

/**
 * @brief Returns the pending formal parameter name at index.
 */
const char *
sem_get_pending_param_name (int index)
{
  if (index < 0 || index >= pending_param_count)
    {
      return NULL;
    }
  return pending_params[index].name;
}

/**
 * @brief Inserts pending formal parameters into the active scope as immutable
 * vals.
 */
int
sem_push_params_to_scope (void)
{
  for (int i = 0; i < pending_param_count; i++)
    {
      sym_data_t data = { 0 };
      data.kind = SYMBOL_VAL; // Formal parameters are immutable
      data.data_type = sem_token_to_sym_type (pending_params[i].type);
      data.initialized = true;
      data.param_cnt = 0;

      if (!symtable_insert_symbol (&symtable, pending_params[i].name, data))
        {
          return ERR_INTERNAL;
        }
    }
  sem_clear_params ();
  return ERR_OK;
}

/**
 * @brief Defines a function in global scope and stores its metadata.
 */
int
sem_define_func_full (const char *name, bool is_main, bool has_explicit_ret,
                      TokenType ret_type)
{
  if (name == NULL)
    {
      return ERR_INTERNAL;
    }

  // Semantic error 4: redefinition of function or collision with
  // built-in/@main
  if (symtable_search_local (&symtable, name) != NULL)
    {
      return ERR_SEM_REDEF;
    }

  sym_data_type_t resolved_ret
      = has_explicit_ret ? sem_token_to_sym_type (ret_type) : TYPE_UNIT;

  sym_data_t data = { 0 };
  data.kind = SYMBOL_FUNC;
  data.data_type = resolved_ret;
  data.initialized = true;
  data.param_cnt = pending_param_count;

  if (!symtable_insert_symbol (&symtable, name, data))
    {
      return ERR_INTERNAL;
    }

  sym_data_type_t *ptypes = NULL;
  if (pending_param_count > 0)
    {
      ptypes = malloc (sizeof (sym_data_type_t) * pending_param_count);
      if (ptypes == NULL)
        {
          return ERR_INTERNAL;
        }
      for (int i = 0; i < pending_param_count; i++)
        {
          ptypes[i] = sem_token_to_sym_type (pending_params[i].type);
        }
    }

  int res = add_func_meta (name, false, is_main, false, has_explicit_ret,
                           resolved_ret, pending_param_count, ptypes);
  free (ptypes);
  return res;
}

/**
 * @brief Legacy wrapper for defining a non-main function.
 */
int
sem_define_func (const char *name, int param_count, TokenType ret_type)
{
  (void)param_count;
  return sem_define_func_full (name, false, ret_type != TOKEN_NONE, ret_type);
}

/**
 * @brief Checks a call's argument count or queues it if called before
 * definition.
 */
int
sem_check_func_call (const char *name, int arg_count)
{
  if (name == NULL)
    {
      return ERR_INTERNAL;
    }

  sym_data_t *sym = symtable_search (&symtable, name);
  if (sym != NULL)
    {
      if (sym->kind != SYMBOL_FUNC)
        {
          return ERR_SEM_UNDEF; // Identifier is a variable, not a function
        }
      if (sym->param_cnt != arg_count)
        {
          return ERR_SEM_PARAM; // Error 5: wrong argument count
        }
      return ERR_OK;
    }

  // Not found yet - queue for later validation (call-before-definition)
  if (pending_call_count >= pending_call_capacity)
    {
      int new_cap
          = pending_call_capacity == 0 ? 16 : pending_call_capacity * 2;
      pending_call_t *new_arr
          = realloc (pending_calls, sizeof (pending_call_t) * new_cap);
      if (new_arr == NULL)
        {
          return ERR_INTERNAL;
        }
      pending_calls = new_arr;
      pending_call_capacity = new_cap;
    }

  pending_calls[pending_call_count].name = strdup (name);
  if (pending_calls[pending_call_count].name == NULL)
    {
      return ERR_INTERNAL;
    }
  pending_calls[pending_call_count].arg_count = arg_count;
  pending_call_count++;

  return ERR_OK;
}

/*
 * AI prompt: How do I check function call arguments when Int can be passed to
 * a Double parameter booleans are not allowed and print takes any type?
 */

/**
 * @brief Validates call existence, parameter count and argument type
 * compatibility.
 */
int
sem_check_call_args (const char *name, const sym_data_type_t *arg_types,
                     int arg_count)
{
  if (name == NULL)
    {
      return ERR_INTERNAL;
    }

  sym_data_t *sym = symtable_search (&symtable, name);
  if (sym == NULL || sym->kind != SYMBOL_FUNC)
    {
      return ERR_SEM_UNDEF; // Error 3: undefined function or variable called
                            // as function
    }

  func_meta_t *meta = find_func_meta (name);
  if (meta == NULL)
    {
      return ERR_INTERNAL;
    }

  if (meta->param_cnt != arg_count)
    {
      return ERR_SEM_PARAM; // Error 5: wrong argument count
    }

  for (int i = 0; i < arg_count; i++)
    {
      sym_data_type_t arg_t = arg_types[i];
      if (arg_t == TYPE_BOOL)
        {
          return ERR_SEM_TYPE; // TYPE_BOOL cannot be passed as argument in
                               // base IFJ26
        }

      if (meta->is_any_param)
        {
          continue; // print / toStr accept Int, Double, String, Unit
        }

      if (sem_check_type_compatibility (meta->param_types[i], arg_t) != ERR_OK)
        {
          return ERR_SEM_PARAM; // Error 5: incompatible argument type
        }
    }

  return ERR_OK;
}

/**
 * @brief Resolves all pending forward function calls queued in single-pass
 * mode.
 */
int
sem_validate_pending_calls (void)
{
  for (int i = 0; i < pending_call_count; i++)
    {
      sym_data_t *sym = symtable_search (&symtable, pending_calls[i].name);
      if (sym == NULL || sym->kind != SYMBOL_FUNC)
        {
          return ERR_SEM_UNDEF; // Error 3: undefined function
        }
      if (sym->param_cnt != pending_calls[i].arg_count)
        {
          return ERR_SEM_PARAM; // Error 5: wrong argument count
        }
    }
  return ERR_OK;
}

/**
 * @brief Returns true if a function exists in func_table.
 */
bool
sem_func_exists (const char *name)
{
  return find_func_meta (name) != NULL;
}

/**
 * @brief Returns true if name is a built-in function.
 */
bool
sem_func_is_builtin (const char *name)
{
  func_meta_t *meta = find_func_meta (name);
  return meta != NULL && meta->is_builtin;
}

/**
 * @brief Returns true if the function had an explicit return type annotation.
 */
bool
sem_func_has_explicit_ret (const char *name)
{
  func_meta_t *meta = find_func_meta (name);
  return meta != NULL && meta->has_explicit_ret;
}

/**
 * @brief Returns the declared or inferred return type of name.
 */
sym_data_type_t
sem_get_func_ret_type (const char *name)
{
  func_meta_t *meta = find_func_meta (name);
  return meta != NULL ? meta->ret_type : TYPE_UNIT;
}

/**
 * @brief Returns the parameter type at index for function name.
 */
sym_data_type_t
sem_get_func_param_type (const char *name, int index)
{
  func_meta_t *meta = find_func_meta (name);
  if (meta == NULL || meta->is_any_param || index < 0
      || index >= meta->param_cnt)
    {
      return TYPE_UNIT;
    }
  return meta->param_types[index];
}

/**
 * @brief Returns the Pass 2 inference state for function name.
 */
InferState
sem_get_func_infer_state (const char *name)
{
  func_meta_t *meta = find_func_meta (name);
  return meta != NULL ? meta->infer_state : INF_UNVISITED;
}

/*
 * AI prompt: Once I find a functions return type in pass 2 do I need to
 * update it in both func_table and symtable?
 */

/**
 * @brief Sets the Pass 2 inference state and updates return type when
 * resolved.
 */
void
sem_set_func_infer_state (const char *name, InferState state,
                          sym_data_type_t resolved_ret)
{
  func_meta_t *meta = find_func_meta (name);
  if (meta == NULL)
    {
      return;
    }
  meta->infer_state = state;
  if (state == INF_RESOLVED)
    {
      meta->ret_type = resolved_ret;
      sym_data_t *sym = symtable_search (&symtable, name);
      if (sym != NULL && sym->kind == SYMBOL_FUNC)
        {
          sym->data_type = resolved_ret;
        }
    }
}

/**
 * @brief Returns a pointer to the internal symbol table.
 */
sym_table_t *
sem_get_symtable (void)
{
  return &symtable;
}

/**
 * @brief Checks if expr_type can be used where target is expected (allows Int
 * -> Double).
 */
int
sem_check_type_compatibility (sym_data_type_t target,
                              sym_data_type_t expr_type)
{
  if (target == TYPE_BOOL || expr_type == TYPE_BOOL)
    {
      return ERR_SEM_TYPE; // Boolean cannot escape conditions
    }
  if (target == expr_type)
    {
      return ERR_OK;
    }
  // Implicit conversion: Int -> Double
  if (target == TYPE_DOUBLE && expr_type == TYPE_INT)
    {
      return ERR_OK;
    }
  return ERR_SEM_TYPE; // Error 6: incompatible types
}
