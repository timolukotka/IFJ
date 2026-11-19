/* Project IFJ26, Author: Matus Heldi (xheldim00) */

#include "semantics.h"
#include "symtable.h"
#include <stdio.h>
#include <string.h>

//Symbol table instance managed by semantic analyzer
static sym_table_t symtable;
static bool symtable_initialized = false;

#define MAX_PENDING_CALLS 256

typedef struct {
  char name[128];
  int arg_count;
} pending_call_t;

static pending_call_t pending_calls[MAX_PENDING_CALLS];
static int pending_call_count = 0;

#define MAX_PARAMS 64

typedef struct {
  char name[128];
  TokenType type;
} param_info_t;

static param_info_t pending_params[MAX_PARAMS];
static int pending_param_count = 0;

sym_data_type_t sem_token_to_sym_type(TokenType type) {
  switch (type) {
    case TOKEN_TYPE_INT:        return TYPE_INT;
    case TOKEN_TYPE_DOUBLE:     return TYPE_DOUBLE;
    case TOKEN_TYPE_STRING:     return TYPE_STRING;
    case TOKEN_TYPE_UNIT:       return TYPE_UNIT;
    default:                    return TYPE_INT;
    }
}

/*
 *Defines a variable (val or var) in the current local scope.
 *Returns ERR_SEM_REDEF (4) if a variable with this name already exists in the same block.
 */
int sem_define_var(const char *name, bool is_val, sym_data_type_t type) {
  if (name == NULL) {
    return ERR_INTERNAL;
  }

  //Semantic error 4: redefinition in the same scope
  if (symtable_search_local (&symtable, name) != NULL) {
      return ERR_SEM_REDEF;
    }

  sym_data_t data;
  data.kind = is_val ? SYMBOL_VAL : SYMBOL_VAR;
  data.data_type = type;
  data.initialized = true;
  data.param_cnt = 0;

  if (!symtable_insert_symbol (&symtable, name, data)) {
    return ERR_INTERNAL;
  }

  return ERR_OK;
}

/*
 *Checks whether the @main function signature conforms to IFj26:
 * - Must have 0 parameters (returns ERR_SEM_PARAM / 5 if not)
 * - Must return Unit (returns ERR_SEM_TYPE / 6 if not)
 */
int sem_check_main(int param_count, TokenType return_type) {
  if (param_count != 0) {
      return ERR_SEM_PARAM; //Error 5
    }

  if (return_type != TOKEN_TYPE_UNIT) {
    return ERR_SEM_TYPE;
  }

  return ERR_OK;
}

static int register_builtin(const char *name, int param_count, sym_data_type_t ret_type) {
  sym_data_t data;
  data.kind = SYMBOL_FUNC;
  data.data_type = ret_type;
  data.initialized = true;
  data.param_cnt = param_count;

  if (!symtable_insert_symbol(&symtable, name, data)) {
    return ERR_INTERNAL;
  }
  return ERR_OK;
}

/*
 *Initializes semantic analyzer and symbol table
 */
int sem_init(void) {
  if (!init_symtable (&symtable)) {
      return ERR_INTERNAL;
  }
  symtable_initialized = true;

  //Register built-in functions into global scope
  if (register_builtin("print", 1, TYPE_UNIT) != 0 ||
      register_builtin("write", 1, TYPE_UNIT) != 0 ||
      register_builtin("readLine", 0, TYPE_STRING) != 0 ||
      register_builtin("readInt", 0, TYPE_INT) != 0 ||
      register_builtin("readDouble", 0, TYPE_DOUBLE) != 0 ||
      register_builtin("toStr", 1, TYPE_STRING) != 0 ||
      register_builtin("toInt", 1, TYPE_INT) != 0 ||
      register_builtin("strLength", 1, TYPE_INT) != 0 ||
      register_builtin("subStr", 3, TYPE_STRING) != 0 ||
      register_builtin("ord", 2, TYPE_INT) != 0 ||
      register_builtin("chr", 1, TYPE_STRING) != 0) {
        return ERR_INTERNAL;
      }

  return ERR_OK;
}

/*
 *Cleans up semantic analyzer and frees symbol table
 */
void sem_cleanup(void) {
  if (symtable_initialized) {
      symtable_delete_table(&symtable);
      symtable_initialized = false;
  }
  pending_call_count = 0;
}

/*
 *Enters a new scope (entering function body, if branch, while loop)
 */
int sem_enter_scope(void) {
  if (!symtable_enter_scope (&symtable)) {
      return ERR_INTERNAL; //Error 99
  }
  return ERR_OK;

}

/*
 *Leaves the current scope
 */
void sem_exit_scope(void) {
  symtable_exit_scope (&symtable);
}

/*
 *Validates assignment to variable
 */
int sem_check_assignment(const char *name) {
  if (name == NULL) {
    return ERR_INTERNAL;
    }

  sym_data_t *sym = symtable_search (&symtable, name);
  if (sym == NULL) {
      return ERR_SEM_UNDEF; //Error 3: undefined variable
    }

  if (sym->kind == SYMBOL_VAL) {
    return ERR_SEM_IMMUTABLE; //Error 7: write to val
    }

  return ERR_OK;
}

/*
 *Validates variable usage in expressions or returns
 */
int sem_check_var_use(const char *name) {
  if (name == NULL) {
    return ERR_INTERNAL;
    }

  sym_data_t *sym = symtable_search(&symtable, name);
  if (sym == NULL) {
    return ERR_SEM_UNDEF; //Error 3: undefined variable
    }

  return ERR_OK;
}

void sem_clear_params(void) {
  pending_param_count = 0;
}

int sem_add_param(const char *name, TokenType type) {
  if (name == NULL) {
    return ERR_INTERNAL;
  }

  //Check duplicate parameter names: Error 4
  for (int i = 0; i < pending_param_count; i++) {
    if (strcmp(pending_params[i].name, name) == 0) {
      return ERR_SEM_REDEF;
    }
  }

  if (pending_param_count >= MAX_PARAMS) {
    return ERR_INTERNAL;
  }

  strncpy(pending_params[pending_param_count].name, name, sizeof(pending_params[0].name) - 1);
  pending_params[pending_param_count].name[sizeof(pending_params[0].name) - 1] = '\0';
  pending_params[pending_param_count].type = type;
  pending_param_count++;

  return ERR_OK;
}

int sem_push_params_to_scope(void) {
  for (int i = 0; i < pending_param_count; i++) {
    sym_data_t data;
    data.kind = SYMBOL_VAL; //Formal parameters are immutable
    data.data_type = sem_token_to_sym_type(pending_params[i].type);
    data.initialized = true;
    data.param_cnt = 0;

    if (!symtable_insert_symbol (&symtable, pending_params[i].name, data)) {
      return ERR_INTERNAL;
    }
  }
  pending_param_count = 0;
  return ERR_OK;
}

int sem_define_func(const char *name, int param_count, TokenType ret_type) {
  if (name == NULL) {
    return ERR_INTERNAL;
  }

  //Semantic error 4: redefinition of function
  if (symtable_search_local(&symtable, name) != NULL) {
    return ERR_SEM_REDEF;
  }

  sym_data_t data;
  data.kind = SYMBOL_FUNC;
  data.data_type = sem_token_to_sym_type(ret_type);
  data.initialized = true;
  data.param_cnt = param_count;

  if (!symtable_insert_symbol (&symtable, name, data)) {
    return ERR_INTERNAL;
  }

  return ERR_OK;
}

int sem_check_func_call(const char *name, int arg_count) {
  if (name == NULL) {
    return ERR_INTERNAL;
  }

  sym_data_t *sym = symtable_search(&symtable, name);
  if (sym != NULL) {
    //Function exists in symtable (built-in or previously defined)
    if (sym->kind != SYMBOL_FUNC) {
      return ERR_SEM_UNDEF; //Identifier is a variable, not a function
    }
    if (sym->param_cnt != arg_count) {
      return ERR_SEM_PARAM; //Error 5: wrong argument count
    }
    return ERR_OK;
  }

  //Not found yet - queue for later validation (call-before-definition)
  if (pending_call_count >= MAX_PENDING_CALLS) {
    return ERR_INTERNAL;
  }

  strncpy(pending_calls[pending_call_count].name, name, sizeof(pending_calls[0].name) - 1);
  pending_calls[pending_call_count].name[sizeof(pending_calls[0].name) - 1] = '\0';
  pending_calls[pending_call_count].arg_count = arg_count;
  pending_call_count++;

  return ERR_OK;
}

int sem_validate_pending_calls(void) {
  for (int i = 0; i < pending_call_count; i++) {
    sym_data_t *sym = symtable_search(&symtable, pending_calls[i].name);
    if (sym == NULL || sym->kind != SYMBOL_FUNC) {
      return ERR_SEM_UNDEF; //Error 3: undefined function
    }
    if (sym->param_cnt != pending_calls[i].arg_count) {
      return ERR_SEM_PARAM; //Error 5: wrong argument count
    }
  }
  return ERR_OK;
}

sym_table_t *sem_get_symtable(void) {
  return &symtable;
}
int sem_check_type_compatibility(sym_data_type_t target, sym_data_type_t expr_type) {
  if (target == expr_type) {
    return ERR_OK;
  }
  // Implicit conversion: Int -> Double is allowed in IFJ26
  if (target == TYPE_DOUBLE && expr_type == TYPE_INT) {
    return ERR_OK;
  }
  return ERR_SEM_TYPE; // Error 6: incompatible types
}
